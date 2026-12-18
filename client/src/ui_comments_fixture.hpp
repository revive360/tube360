// Bancada de PC (nunca entra no console): XT_COMMENTS_FIXTURE=arquivo monta os comentários sem rede nem conta, para provar cada estado da tela
// de comentários (carregando, erro, vazio, uma página só, nome enorme...) com o app offscreen. O arquivo é texto, uma linha por item:
//   account 0|1        count <texto>      state list|loading|error|empty      tail none|more|loading|error
//   rstate ...         rtail ...          ratefail 1          selected N
//   c|n|m|r|q <TAB> id author time likes replyCount pinned heart owner vote(0 1 2) text   (c = Principais, n = Mais recentes,
//   m = próxima página da lista, r = respostas, q = próxima página das respostas; campos separados por TAB)
// Só a rede do PlayerExtras é trocada; a tela, o estado e o mapa de botões são os do app.
#pragma once
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace commentsui::fixture {
using yt::extras::Comment;
using yt::extras::Vote;
using yt::extras::Sort;

struct Data {
  bool on = false, account = false, rateFail = false, applied = false;
  std::string count, state = "list", tail = "none", rstate = "list", rtail = "none";
  int selected = 0;
  std::vector<Comment> top, newest, more, replies, rmore;
};

inline Data& data() {
  static Data d = [] {
    Data out;
    const char* path = std::getenv("XT_COMMENTS_FIXTURE");
    if (!path || !*path) return out;
    std::ifstream file(path);
    if (!file) { LOG("comentarios: fixture %s nao abriu", path); return out; }
    out.on = true;
    std::string line;
    while (std::getline(file, line)) {
      if (line.empty() || line[0] == '#') continue;
      std::vector<std::string> f;
      std::stringstream ss(line);
      std::string cell;
      while (std::getline(ss, cell, '\t')) f.push_back(cell);
      if (line.back() == '\t') f.push_back("");  // texto vazio no fim da linha: o getline não devolve o campo vazio
      if (f.empty()) continue;
      const std::string& key = f[0];
      if (f.size() >= 11 && key.size() == 1 && std::string("cnmrq").find(key[0]) != std::string::npos) {
        Comment c;
        c.id = f[1]; c.author = f[2]; c.time = f[3]; c.likes = f[4]; c.replyCount = std::atoll(f[5].c_str());
        c.pinned = f[6] == "1"; c.creatorHeart = f[7] == "1"; c.byOwner = f[8] == "1";
        c.vote = f[9] == "1" ? Vote::LIKE : f[9] == "2" ? Vote::DISLIKE : Vote::NONE;
        c.text = f[10];
        if (c.replyCount > 0) c.repliesToken = "fixture";
        (key == "c" ? out.top : key == "n" ? out.newest : key == "m" ? out.more : key == "r" ? out.replies : out.rmore).push_back(std::move(c));
        continue;
      }
      const std::string value = f.size() > 1 ? f[1] : "";
      if (key == "account") out.account = value == "1";
      else if (key == "count") out.count = value;
      else if (key == "state") out.state = value;
      else if (key == "tail") out.tail = value;
      else if (key == "rstate") out.rstate = value;
      else if (key == "rtail") out.rtail = value;
      else if (key == "ratefail") out.rateFail = value == "1";
      else if (key == "selected") out.selected = std::atoi(value.c_str());
    }
    LOG("comentarios: fixture %s (%zu principais, %zu recentes, %zu respostas)", path, out.top.size(), out.newest.size(), out.replies.size());
    return out;
  }();
  return d;
}
inline bool on() { return data().on; }

// Lista, do zero: o estado do arquivo diz se carrega, falha, vem vazia ou traz comentários (e o que vem depois deles).
template <class Extras> void showList(Extras& e) {
  Data& d = data();
  e.page = {}; e.page.account = d.account; e.page.countText = d.count;
  e.loading = e.loaded = false;
  if (d.state == "loading") { e.loading = true; return; }
  e.loaded = true;
  if (d.state == "error") { e.page.error = "fixture"; return; }
  if (d.state == "list") e.page.items = e.sort == Sort::NEWEST && !d.newest.empty() ? d.newest : d.top;
  if (d.tail == "more") e.page.continuation = "more";
  else if (d.tail == "loading") e.loading = true;
  else if (d.tail == "error") e.page.error = "fixture";
}
template <class Extras> void fetch(Extras& e, bool more) {
  Data& d = data();
  if (!more) {
    if (d.applied && d.state == "error") d.state = "list";  // tentar de novo depois da falha dá certo
    d.applied = true;
    showList(e);
    e.selected = std::clamp(d.selected, 0, std::max(0, (int)e.page.items.size()));
    return;
  }
  if (d.tail != "more" && d.tail != "error") return;
  LOG("comentarios: fixture traz mais %zu", d.more.size());
  e.page.error.clear(); e.page.continuation.clear(); e.loading = false;
  for (const auto& c : d.more) e.page.items.push_back(c);
  d.tail = "none";
}
template <class Extras> void sort(Extras& e, Sort want) {
  e.sort = want; e.closeReplies(); e.page = {}; e.selected = 0;
  data().applied = true;
  showList(e);
}
template <class Extras> void openReplies(Extras& e, int index) {
  Data& d = data();
  if (index < 0 || index >= (int)e.page.items.size() || e.page.items[(size_t)index].replyCount <= 0) return;
  e.closeReplies(); e.repliesOf = index;  // sem e.openReplies: ele empurraria um pedido de rede de verdade e a resposta vazia apagaria a bancada
  e.replies = {}; e.replies.account = d.account; e.repliesLoading = e.repliesLoaded = false;
  if (d.rstate == "loading") { e.repliesLoading = true; return; }
  e.repliesLoaded = true;
  if (d.rstate == "error") { e.replies.error = "fixture"; return; }
  if (d.rstate == "list") e.replies.items = d.replies;
  if (d.rtail == "more") e.replies.continuation = "more";
  else if (d.rtail == "loading") e.repliesLoading = true;
  else if (d.rtail == "error") e.replies.error = "fixture";
}
template <class Extras> void moreReplies(Extras& e) {
  Data& d = data();
  if (d.rstate == "error") { d.rstate = "list"; openReplies(e, e.repliesOf); return; }
  if (d.rtail != "more" && d.rtail != "error") return;
  e.replies.error.clear(); e.replies.continuation.clear(); e.repliesLoading = false;
  for (const auto& c : d.rmore) e.replies.items.push_back(c);
  d.rtail = "none";
}
template <class Extras> void rate(Extras& e, bool reply, int index, Vote v) {
  if (data().rateFail) { e.actionFailed = true; return; }
  auto& list = reply ? e.replies : e.page;  // só a parte otimista do e.rate: o pedido de verdade falharia sem rede e viraria o toast de erro
  if (!list.account || index < 0 || index >= (int)list.items.size() || list.items[(size_t)index].vote == v) return;
  auto& c = list.items[(size_t)index];
  c.likes = Extras::likesAfter(c.likes, c.vote, v); c.vote = v;
}
}  // namespace commentsui::fixture
