#pragma once
#include "storage_notice.hpp"
#include <algorithm>
#include <cmath>
#include <cerrno>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <fcntl.h>
#include <unistd.h>
#include "picojson.h"

namespace local {
struct Entry {
  std::string id, title, channel;
  int duration = 0;
  double position = 0;
  uint64_t order = 0;
};
// Vídeo que este console assistiu até o fim (ou até a tela final): só o id, para a barra cheia sobreviver ao reinício, com ou sem conta.
struct Done { std::string id; uint64_t order = 0; };
struct Library {
  static constexpr size_t laterLimit = 200, historyLimit = 500, finishedLimit = 64, byteLimit = 1024*1024;
  std::vector<Entry> later, history;
  std::vector<Done> finished;  // o mais recente primeiro; chave `finished` do arquivo (a versão segue 1: build antiga ignora a chave)
  uint64_t revision = 1, sequence = 0;
  static bool validId(const std::string& id) {
    return id.size()==11 && id.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")==std::string::npos;
  }
  static std::string label(std::string s, size_t limit) {
    for (auto& c:s) if ((unsigned char)c<32) c=' ';
    if (s.size()>limit) { size_t n=limit; while(n && ((unsigned char)s[n]&0xc0)==0x80)--n; s.resize(n); }
    return s;
  }
  // A tela final do YouTube dura até 20 s: quem parou nela, ou a 95% do vídeo (o que vier primeiro), já viu; não há o que continuar.
  static constexpr double endScreen = 20;
  static bool resumable(double pos, double dur) {
    return std::isfinite(pos) && std::isfinite(dur) && dur>20 && pos>=10 && pos<dur-endScreen && pos/dur<0.95;
  }
  static void erase(std::vector<Entry>& list, const std::string& id) {
    list.erase(std::remove_if(list.begin(),list.end(),[&](const Entry& e){return e.id==id;}),list.end());
  }
  static const Entry* find(const std::vector<Entry>& list, const std::string& id) {
    auto it=std::find_if(list.begin(),list.end(),[&](const Entry& e){return e.id==id;}); return it==list.end()?nullptr:&*it;
  }
  Entry clean(Entry e) { e.title=label(e.title,384); e.channel=label(e.channel,192); e.duration=std::clamp(e.duration,0,604800); e.order=++sequence; return e; }
  // "Visto" é o que o `resumable` deixa de fora, por cima do fim natural: de 95% para a frente em qualquer vídeo, e nos últimos 20 s
  // em vídeo de 20 s ou mais (o de menos de 20 s só vale pelos 95%). Os 10 s do piso seguem valendo: quem abriu e fechou não viu.
  static bool seenToEnd(double pos, double dur, bool ended) {
    if (ended) return true;
    if (!std::isfinite(pos) || !std::isfinite(dur) || dur<=0) return false;
    return pos/dur>=0.95 || (dur>=endScreen && pos>=10 && pos>=dur-endScreen);
  }
  bool isFinished(const std::string& id) const {
    return std::any_of(finished.begin(),finished.end(),[&](const Done& d){return d.id==id;});
  }
  bool markFinished(const std::string& id) {
    if (!finished.empty() && finished.front().id==id) return false;
    unmarkFinished(id);
    finished.insert(finished.begin(),Done{id,++sequence});
    if (finished.size()>finishedLimit) finished.resize(finishedLimit);
    return true;
  }
  bool unmarkFinished(const std::string& id) {
    auto end=std::remove_if(finished.begin(),finished.end(),[&](const Done& d){return d.id==id;});
    bool had=end!=finished.end(); finished.erase(end,finished.end()); return had;
  }
  bool contains(const std::string& id) const { return find(later,id)!=nullptr; }
  double position(const std::string& id) const { auto e=find(history,id); return e ? e->position : 0; }
  bool toggle(Entry e) {
    if (!validId(e.id)) return false;
    bool remove=contains(e.id); erase(later,e.id);
    if (!remove) later.insert(later.begin(),clean(std::move(e)));
    if(later.size()>laterLimit)later.resize(laterLimit);
    ++revision; return true;
  }
  // trackSeen=false é o Short: o YouTube não mostra barra de "já vi" nele, então ele não entra no `finished` (nem gasta uma das 64 vagas).
  void record(Entry e, bool ended=false, bool trackSeen=true) {
    if (!validId(e.id) || !std::isfinite(e.position)) return;
    if (ended || !resumable(e.position,e.duration)) {
      bool changed=false;
      if (find(history,e.id)) { erase(history,e.id); changed=true; }
      if (trackSeen && seenToEnd(e.position,e.duration,ended)) changed|=markFinished(e.id);
      if (changed) ++revision;
      return;
    }
    bool restarted=unmarkFinished(e.id);  // voltou a assistir: o "visto" de antes não vale mais
    auto old=find(history,e.id);
    if (old && std::abs(old->position-e.position)<1 && old->duration==e.duration) { if (restarted) ++revision; return; }
    erase(history,e.id); history.insert(history.begin(),clean(std::move(e)));
    if(history.size()>historyLimit)history.resize(historyLimit);
    ++revision;
  }
  void clear(bool watched) { (watched?history:later).clear(); if (watched) finished.clear(); ++revision; }
  std::string encode() const {
    using J=picojson::value; using O=picojson::object; using A=picojson::array;
    auto entries=[](const std::vector<Entry>& list) { A a; for(const auto& e:list)a.emplace_back(O{{"id",J(e.id)},{"title",J(e.title)},{"channel",J(e.channel)},{"duration",J(double(e.duration))},{"position",J(e.position)},{"order",J(double(e.order))}}); return J(a); };
    O root{{"version",J(1.0)},{"later",entries(later)},{"history",entries(history)}};
    if (!finished.empty()) {  // só quando há algo: arquivo sem nada terminado fica byte a byte como a build antiga o escreveria
      A done; for (const auto& d:finished) done.emplace_back(O{{"id",J(d.id)},{"order",J(double(d.order))}});
      root.emplace("finished",J(done));
    }
    return J(root).serialize();
  }
  bool decode(const std::string& raw) {
    using J=picojson::value; using O=picojson::object; using A=picojson::array;
    // Impede profundidade arbitrária antes de entrar no parser recursivo.
    int depth=0; bool quoted=false,escaped=false;
    if(raw.size()>byteLimit)return false;
    for(char c:raw) { if(quoted){if(escaped)escaped=false;else if(c=='\\')escaped=true;else if(c=='"')quoted=false;}else if(c=='"')quoted=true;else if(c=='{'||c=='['){if(++depth>8)return false;}else if(c=='}'||c==']'){if(--depth<0)return false;} }
    J j; std::string error;
    auto end=picojson::parse(j,raw.begin(),raw.end(),&error);
    if(std::any_of(end,raw.end(),[](char c){return c!=' ' && c!='\r' && c!='\n' && c!='\t';}))return false;
    if(!error.empty() || !j.is<O>() || !j.get("version").is<double>() || j.get("version").get<double>()!=1)return false;
    Library next;
    // Entrada do histórico que parou nos últimos 20 s: a build antiga (corte de 10 s) a guardava como "continuar"; pela regra de hoje é
    // "visto", então entra no `finished` em vez de sumir (sumir apagava a barra de um vídeo que a pessoa viu).
    std::vector<Done> lastSeconds;
    auto read=[&](const char* key,std::vector<Entry>& list,size_t limit,bool watched) {
      const J& a=j.get(key); if(!a.is<A>() || a.get<A>().size()>limit)return false;
      for(const auto& v:a.get<A>()) {
        if(!v.is<O>())return false;
        for(auto k:{"id","title","channel"})if(!v.get(k).is<std::string>())return false;
        for(auto k:{"duration","position","order"})if(!v.get(k).is<double>() || !std::isfinite(v.get(k).get<double>()))return false;
        double d=v.get("duration").get<double>(),pos=v.get("position").get<double>(),o=v.get("order").get<double>();
        Entry e{v.get("id").get<std::string>(),label(v.get("title").get<std::string>(),384),label(v.get("channel").get<std::string>(),192)};
        if(!validId(e.id) || d<0 || d>604800 || std::floor(d)!=d || pos<0 || o<0 || o>9007199254740991.0 || std::floor(o)!=o || find(list,e.id))return false;
        e.duration=int(d); e.position=pos; e.order=uint64_t(o);
        next.sequence=std::max(next.sequence,e.order);
        if(!watched || resumable(pos,d))list.push_back(std::move(e));
        else if(seenToEnd(pos,d,false))lastSeconds.push_back({e.id,e.order});
      }
      std::stable_sort(list.begin(),list.end(),[](const Entry& a,const Entry& b){return a.order>b.order;}); return true;
    };
    if(!read("later",next.later,laterLimit,false) || !read("history",next.history,historyLimit,true))return false;
    // `finished` é só cache de "visto": chave de outro tipo é ignorada e item ruim é pulado, sem derrubar "ver depois" e o histórico (que a
    // base lia sem olhar para essa chave). Acima do teto ficam os 64 mais recentes (o corte vem depois da ordenação).
    const J& done=j.get("finished");  // ausente em arquivo de build antiga: lista vazia
    if(done.is<A>()) {
      for(const auto& v:done.get<A>()) {
        if(!v.is<O>() || !v.get("id").is<std::string>() || !v.get("order").is<double>())continue;
        double o=v.get("order").get<double>(); std::string i=v.get("id").get<std::string>();
        if(!validId(i) || !std::isfinite(o) || o<0 || o>9007199254740991.0 || std::floor(o)!=o || std::any_of(next.finished.begin(),next.finished.end(),[&](const Done& d){return d.id==i;}))continue;
        next.finished.push_back({i,uint64_t(o)}); next.sequence=std::max(next.sequence,uint64_t(o));
      }
    }
    for(auto& d:lastSeconds) if(!next.isFinished(d.id))next.finished.push_back(std::move(d));
    std::stable_sort(next.finished.begin(),next.finished.end(),[](const Done& a,const Done& b){return a.order>b.order;});
    if(next.finished.size()>finishedLimit)next.finished.resize(finishedLimit);
    next.revision=revision+1; *this=std::move(next); return true;
  }
  enum Load { Missing, Loaded, Corrupt };
  Load load(const std::string& path) {
    FILE* f=std::fopen(path.c_str(),"rb"); if(!f)return errno==ENOENT?Missing:Corrupt;
    std::string raw; char block[4096]; size_t n;
    while((n=std::fread(block,1,sizeof(block),f)) && raw.size()+n<=byteLimit)raw.append(block,n);
    bool ok=!std::ferror(f) && std::feof(f); std::fclose(f);
    return ok && decode(raw)?Loaded:Corrupt;
  }
  bool save(const std::string& path) const {
    const auto raw=encode(); if(raw.size()>byteLimit)return false;
    const auto tmp=path+".tmp";
    int flags=O_WRONLY|O_CREAT|O_TRUNC;
#ifdef O_NOFOLLOW
    flags|=O_NOFOLLOW;
#endif
    int fd=::open(tmp.c_str(),flags,0600);
    if(fd<0){storage::writeFailed(errno);return false;}
    int error=0; size_t at=0;
    while(at<raw.size()){
      auto n=::write(fd,raw.data()+at,raw.size()-at);
      if(n<0 && errno==EINTR)continue;
      if(n<=0){error=n<0?errno:EIO;break;}
      at+=size_t(n);
    }
#ifndef __XSDK__
    if(!error && ::fsync(fd))error=errno;
#endif
    if(::close(fd) && !error)error=errno;
    if(!error && std::rename(tmp.c_str(),path.c_str()))error=errno;
    if(error){storage::writeFailed(error);std::remove(tmp.c_str());}
    else storage::writeSucceeded();
    return !error;
  }
};

// "Já vi" da conta nos cartões (a barra vermelha): id -> percentual de 1 a 100 (100 = até o fim). Vive só na memória e tem teto fixo:
// 160 vindos do histórico da conta (as páginas chegam do mais novo para o mais antigo; o que passa do teto fica de fora) e outros 160 em
// preparo enquanto uma leitura nova da conta corre. (160 + 160) x 13 bytes = 4 KB no pior caso. O que ESTE console terminou não mora aqui:
// vai em `Library::finished`, que é gravado no `local-library.json`.
struct Marks {
  static constexpr size_t accountLimit = 160;
  struct Mark { char id[12]; uint8_t percent; };
  std::vector<Mark> account, staging;
  static Mark make(const std::string& id, int percent) { Mark m{}; std::memcpy(m.id,id.data(),11); m.percent=uint8_t(percent); return m; }
  static Mark* find(std::vector<Mark>& list, const std::string& id) {
    for (auto& m:list) if (id.size()==11 && !std::memcmp(m.id,id.data(),11)) return &m;
    return nullptr;
  }
  static void put(std::vector<Mark>& list, size_t limit, const std::string& id, int percent) {
    if (!Library::validId(id) || percent<1) return;
    percent=std::min(percent,100);
    if (auto* m=find(list,id)) { m->percent=uint8_t(percent); return; }
    if (list.size()<limit) list.push_back(make(id,percent));
  }
  // Leitura do histórico da conta: as páginas entram no `staging` e só viram o mapa no fim, sem a barra sumir e voltar enquanto a leitura corre;
  // o que sobra do mapa antigo (vídeo que saiu do histórico) cai junto. Uma leitura que falha no meio completa o mapa em vez de trocá-lo.
  void beginAccount() { staging.clear(); }
  void stage(const std::string& id, int percent) { put(staging,accountLimit,id,percent); }
  void commitAccount() { account.swap(staging); staging.clear(); }
  void abortAccount() { for (const auto& m:staging) put(account,accountLimit,std::string(m.id,11),m.percent); staging.clear(); }
  int percent(const std::string& id) const {
    if (id.size()!=11) return 0;
    for (const auto& m:account) if (!std::memcmp(m.id,id.data(),11)) return m.percent;
    return 0;
  }
  // Troca de conta ou saída: o que era da conta anterior não pode aparecer na seguinte.
  void clearAccount() { account.clear(); staging.clear(); }
};

// Andamento (0 a 1) do cartão de vídeo; 0 = sem barra. Quem manda, nesta ordem:
//   1. a posição do histórico local deste console (vale na hora ao voltar do player, com ou sem conta);
//   2. o que este console terminou (`Library::finished`, vale até reiniciando, com ou sem conta), depois o mapa do histórico da conta;
//   3. o andamento que o próprio item trouxe da API (pos/duration). Short nunca tem barra.
inline float progress(const Library* library, const Marks* marks, const std::string& id, double itemPosition, double itemDuration, bool shortForm=false) {
  if (shortForm) return 0.f;  // o YouTube não mostra barra em Short, com ou sem conta
  auto fraction = [](double pos, double dur) { return pos>0 && dur>0 ? float(std::clamp(pos/dur,0.0,1.0)) : 0.f; };
  if (library) if (const auto* saved=Library::find(library->history,id)) {
    float f=fraction(saved->position,saved->duration>0 ? saved->duration : itemDuration);
    if (f>0) return f;
  }
  if (library && library->isFinished(id)) return 1.f;
  if (marks) if (int percent=marks->percent(id)) return percent/100.f;
  return fraction(itemPosition,itemDuration);
}
}
