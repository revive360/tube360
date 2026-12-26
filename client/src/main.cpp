// Tube360: YouTube nativo no Xbox 360 (BadUpdate); protocolos em docs/PROTOCOL.md.
// Um código só: no Fedora (janela do SDL, teclado ou controle) e no 360 (vulkan4xenon + SDL-xenon).
// Interface de TV: menu lateral, categorias, grade e configurações, com a cor do vídeo em foco no ambiente.
#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <string>
#include <vector>

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#undef STB_TRUETYPE_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#include "stb_image.h"

#include "gfx.hpp"
#include "thumb_scale.hpp"
#include "startup.hpp"
#include "boot_log.h"
#include "connection_error.hpp"
#include "seek_hold.hpp"
#include "gfx_video_memory.hpp"
#include "net.hpp"
#include "player.hpp"
#include "music_player.hpp"
#include "music_rules.hpp"
#include "player_ui.hpp"
#include "player_watch.hpp"
#include "yt/app/player_extras.hpp"
#include "sponsorblock_worker.hpp"
#include "yt/app/dearrow.hpp"
#include "player_text.hpp"
#include "captions.hpp"
#include "settings.hpp"
#include "audio_track_label.hpp"
#include "account.hpp"
#include "local_library.hpp"
#include "aurora_art.hpp"
#include "yt/console_account.hpp"
#include "disk_cache.hpp"
#include "sleep.hpp"
#include "guide_watch.hpp"
#include "icons.hpp"
#include "cast/receiver.hpp"
#ifdef TUBE360_F33_BENCH
#include "../../bench/1080p/playback_probe.hpp"
#endif
#ifdef TUBE360_F40_BENCH
#include "../../bench/1080p-app/playback_probe.hpp"
#endif

#ifdef __XSDK__
#include "xsdk/net.h"
#include "xsdk/kernel.h"
#include "xsdk/xam.h"
extern "C" int tube360_display_kernel;
extern "C" void install_player_fault_handler();
// XAM começa com recepção de 16 KB por socket; 63 KB segura o fluxo de vídeo com folga (xsdk/net.h).
extern "C" const XsdkNetworkLimits xsdk_network_limits = {32, 8, 63, 16};
#endif

using gfx::Color;
using gfx::rgb;
using K = i18n::Key;

#include "smooth.hpp"
#include "ui_theme.hpp"

struct ItemGrid {
  struct GridRow { std::vector<int> items; bool shorts = false; std::string heading; bool carousel = false; int column = 0; float slide = 0; bool slid = false; ui::Glide slideGlide; };  // column: posição própria de cada prateleira rolável  // heading: título do grupo (Histórico por dia), só na 1ª fileira do grupo
  std::vector<GridRow> rows;
  std::vector<int> itemRows;
  int gridSize = -1, gridCols = 0, gridColumn = 0, shortColumn = 0;
  bool gridHide = false, gridOnlyShorts = false; int gridGrouped = 0;
  // grouped: 0 sem grupos; 1 grupos que quebram em fileiras (Histórico por dia); 2 uma fileira rolável por prateleira (Início da conta).
  template<class Item> void build(const std::vector<Item>& items, int& sel, int cols, bool hide, int grouped = 0, bool onlyShorts = false) {
    std::map<std::string,int> kept;
    if (gridSize != (int)items.size() || gridCols != cols || gridHide != hide || gridGrouped != grouped || gridOnlyShorts != onlyShorts) {
      gridSize = (int)items.size(); gridCols = cols; gridHide = hide; gridGrouped = grouped; gridOnlyShorts = onlyShorts;
      for (const auto& r : rows) if (r.carousel) kept[r.heading] = r.column;  // a posição de cada prateleira sobrevive à continuação
      rows.clear(); itemRows.assign(items.size(), -1);
      int shortRow = -1;
      std::string lastSection;
      // A fileira de Shorts nasce onde o 1º Short aparece no feed, mas só depois de a fileira de vídeos de cima fechar: com um Short
      // no 4º item a 1ª fileira ficava com 3 de 4 cartões. Os Shorts esperam aqui até a fileira encher (ou o grupo, ou a lista, acabar).
      std::vector<int> waiting;
      auto placeShorts = [&]() {
        if (waiting.empty()) return;
        shortRow = (int)rows.size(); rows.push_back({{},true});
        for (int s : waiting) { rows[shortRow].items.push_back(s); itemRows[s] = shortRow; }
        waiting.clear();
      };
      for (int i = 0; i < gridSize; ++i) {
        if (items[i].shortForm) {
          if (hide) continue;
          if (shortRow >= 0) { rows[shortRow].items.push_back(i); itemRows[i] = shortRow; }
          else if (!waiting.empty() || (!rows.empty() && !rows.back().shorts && !rows.back().carousel && (int)rows.back().items.size() < cols)) waiting.push_back(i);
          else { waiting.push_back(i); placeShorts(); }
        } else {
          if (onlyShorts) continue;  // chip "Shorts" da busca: só os Shorts
          bool newGroup = false;
          if constexpr (requires { items[i].section; }) {
            newGroup = grouped && !items[i].section.empty() && items[i].section != lastSection;
            lastSection = items[i].section;  // só vídeos comuns: um Short no meio não esconde o título do dia
          }
          if (newGroup) placeShorts();
          bool full = !rows.empty() && (int)rows.back().items.size() == cols;
          if (!rows.empty() && rows.back().carousel && !rows.back().shorts && !newGroup) full = false;
          if (rows.empty() || rows.back().shorts || full || newGroup) {
            rows.push_back({});
            if constexpr (requires { items[i].section; }) if (grouped && (newGroup || rows.size() == 1)) { rows.back().heading = items[i].section; rows.back().carousel = grouped == 2 && !items[i].section.empty(); }
          }
          rows.back().items.push_back(i); itemRows[i] = (int)rows.size()-1;
          if (!waiting.empty() && (int)rows.back().items.size() == cols) placeShorts();
        }
      }
      placeShorts();
    }
    for (auto& r : rows) if (r.carousel) { auto k = kept.find(r.heading); if (k != kept.end()) r.column = k->second; }
    if (rows.empty()) { sel = 0; return; }
    if (sel < 0 || sel >= gridSize || itemRows[sel] < 0) {
      int next = std::clamp(sel, 0, std::max(0, gridSize-1));
      while (next < gridSize && itemRows[next] < 0) ++next;
      if (next == gridSize) { next = gridSize-1; while (next >= 0 && itemRows[next] < 0) --next; }
      sel = next;
    }
  }
  int gridRow(int sel) const { return sel >= 0 && sel < (int)itemRows.size() ? itemRows[sel] : -1; }
  int gridPosition(int sel) const {
    int row = gridRow(sel); if (row < 0) return 0;
    const auto& indices = rows[row].items;
    return (int)(std::find(indices.begin(),indices.end(),sel)-indices.begin());
  }
  bool moveGrid(int& sel, int horizontal, int vertical) {
    int row = gridRow(sel); if (row < 0) return false;
    int col = gridPosition(sel);
    if (horizontal) {
      col = std::clamp(col+horizontal,0,(int)rows[row].items.size()-1);
      sel = rows[row].items[col];
      if (rows[row].shorts) shortColumn = col; else gridColumn = col;
      if (rows[row].carousel) rows[row].column = col;
    }
    if (vertical) {
      if (!rows[row].shorts) gridColumn = col;
      if (rows[row].carousel) rows[row].column = col;
      int next = row+vertical;
      if (next < 0 || next >= (int)rows.size()) return false;
      int column = rows[next].shorts ? shortColumn : rows[next].carousel ? rows[next].column : gridColumn;
      sel = rows[next].items[std::clamp(column,0,(int)rows[next].items.size()-1)];
    }
    return true;
  }
};

struct Video { std::string id, channel, views, title, date, section; int dur = -1; double pos = 0; yt::Membership members = yt::Membership::None; bool shortForm = false, live = false, shelfMore = false; };
struct Feed { std::string title; std::vector<Video> items; bool cached = false, loading = false; K error = K::None; std::string errorDetail; bool more = true, loadingMore = false, direct = false; size_t firstPage = 0; ItemGrid layout; std::string pendingShelf; bool advanceShelf = false; };  // firstPage: itens da 1ª página (0 = não sabido); a atualização por trás só vale com o foco dentro dela
struct Shelf { std::string title, query; Feed feed; int sel = 0; std::string kind = "search"; uint64_t stamp = 0; uint64_t tryAt = 0; bool failed = false; };  // tryAt: quando o último pedido da lista saiu (ms); failed: ele falhou


// ---------------------------------------------------------------- trabalho em segundo plano
// kind: 0 home, 1 busca do usuário, 2 miniatura, 3 categoria, 5 controle/conta, 6 listas e ações (nav), 7 histórico, 8 mapa "já vi" (/api/seen),
// 9 leva da fila de Shorts (query: Short de origem, token: continuação).
struct Job { int kind; std::string a; uint64_t stamp; bool fresh = false; int offset = 0; i18n::Lang lang = i18n::Lang::EN; std::string feedKind; int w = 320, h = 180; bool native = false; std::string query, token; uint64_t backend = 0, catalogBackend = 0; };
struct Result { int kind = -1; std::string key; Feed feed; std::vector<uint8_t> rgba; int w = 0, h = 0; uint64_t stamp = 0; int offset = 0; bool localAccount = false, accountRoute = false, catalog = false, catalogRoute = false; uint64_t backend = 0, catalogBackend = 0; };

static void parseFeed(const std::vector<uint8_t>& raw, Feed& feed) {
  std::string body(raw.begin(), raw.end());
  auto lines = net::split(body, '\n');
  auto head = lines.empty() ? std::vector<std::string>{} : net::split(lines[0], '\t');
  if (head.empty() || head[0] != "ok") { feed.error = K::BadResponse; return; }
  feed.title = head.size() > 2 ? head[2] : "";
  feed.more = head.size() > 3 && head[3] == "1";
  for (size_t i = 1; i < lines.size(); i++) {
    auto f = net::split(lines[i], '\t');
    if (f.size() < 5 || f[0].empty()) continue;
    Video v; v.id = f[0]; v.dur = std::atoi(f[1].c_str()); v.channel = f[2]; v.views = f[3]; v.title = f[4];
    v.live = v.dur == 0; if (v.dur <= 0) v.dur = v.live ? 0 : -1;  // fio: 0 = ao vivo, -1 = desconhecida, > 0 = segundos
    if (f.size() > 5) { double pos = std::atof(f[5].c_str()); if (std::isfinite(pos)) v.pos = std::max(0.0, pos); }
    if (f.size() > 6) v.members = yt::membershipWire(f[6]);
    if (f.size() > 7) v.shortForm = f[7] == "short";
    if (f.size() > 8) v.section = f[8];
    if (f.size() > 9) v.date = f[9];
    v.shelfMore = f.size() > 10 && f[10] == "1";
    feed.items.push_back(v);
  }
}

struct Worker {
  SDL_Mutex* decodeMu = SDL_CreateMutex();  // uma decodificação grande por vez: as 3 threads de miniatura dividem o mesmo núcleo, e assim o pico de memória é de uma imagem HD só
  std::shared_ptr<yt::ConsoleAccount> consoleAccount; SDL_Mutex* mu = SDL_CreateMutex(); SDL_Condition* cv = SDL_CreateCondition();
  std::deque<Job> jobs; std::deque<Result> results; bool quit = false, finishJobs = false; int hw = 5;
  // Só a fila de miniaturas: sem vídeo nem música tocando, as 3 threads espalham-se pelos núcleos 3, 4 e 5 (a decodificação de JPEG deixa de
  // serializar no 5); com algo tocando voltam ao 5, onde estavam. Cada thread confere antes de cada pedido.
  bool spreadIdle = false; std::atomic<bool> busy{false}; std::atomic<int> spreadSeats{0};
  std::string musicToken;
  std::atomic_uint64_t musicRevision{0};
  bool setMusicToken(const std::string& access) {
    if (access.size() > 8192 || access.find_first_of("\r\n\t ") != std::string::npos) return false;
    SDL_LockMutex(mu);
    if (musicToken != access) { musicToken = access; musicRevision.fetch_add(1); }
    SDL_UnlockMutex(mu); return true;
  }
  static int main(void* p) { ((Worker*)p)->loop(); return 0; }
  // Fila de baixa prioridade (revalidação de miniatura vencida): só roda quando não há pedido normal esperando, e no máximo uma por vez,
  // para nunca ocupar as threads que um cartão visível sem imagem está esperando. Limitada.
  std::deque<Job> lowJobs; int lowRunning = 0;
  void addLow(Job j) { if (consoleAccount) j.backend = consoleAccount->revision(); SDL_LockMutex(mu); if (lowJobs.size() < 64) { lowJobs.push_back(j); SDL_SignalCondition(cv); } SDL_UnlockMutex(mu); }
  void add(Job j, bool front = false) { if (consoleAccount) j.backend = consoleAccount->revision(); SDL_LockMutex(mu); j.catalogBackend = musicRevision.load(); if (front) jobs.push_front(j); else jobs.push_back(j); SDL_SignalCondition(cv); SDL_UnlockMutex(mu); }
  void loop() {
    player::moveToHardwareThread(hw);
    static const int idleSeats[3] = {3, 4, 5};
    const int seat = spreadIdle ? idleSeats[spreadSeats.fetch_add(1) % 3] : hw;
    int seatNow = hw;
    auto https = yt::catalog::transport();
    yt::Client youtube(*https);
    yt::catalog::Client catalog(*https);
    catalog.setLogger([](const std::string& message) { LOG("%s",message.c_str()); });
    for (;;) {
      SDL_LockMutex(mu);
      while (jobs.empty() && (lowJobs.empty() || lowRunning >= 1) && !quit) SDL_WaitCondition(cv, mu);
      if (quit && (!finishJobs || jobs.empty())) { SDL_UnlockMutex(mu); return; }
      const bool lowJob = jobs.empty();
      Job j = lowJob ? lowJobs.front() : jobs.front(); if (lowJob) { lowJobs.pop_front(); ++lowRunning; } else jobs.pop_front();
      struct LowGuard { Worker* w; bool on; ~LowGuard() { if (on) { SDL_LockMutex(w->mu); --w->lowRunning; SDL_SignalCondition(w->cv); SDL_UnlockMutex(w->mu); } } } lowGuard{this, lowJob};
      bool revalidateLater = false;  // miniatura vencida mostrada do disco: busca a nova por trás depois
      if (spreadIdle) { const int want = busy.load() ? hw : seat; if (want != seatNow) { player::moveToHardwareThread(want); seatNow = want; } }
      if (quit && j.kind == 9) { SDL_UnlockMutex(mu); continue; }  // saindo: a leva de Shorts não vale a espera da rede (o control termina os outros pedidos, como o histórico)
      if (j.a.rfind("/api/",0)==0) {
        if (j.a.find("lang=ar") != std::string::npos) j.lang=i18n::Lang::AR;
        else if (j.a.find("lang=es") != std::string::npos) j.lang=i18n::Lang::ES;
        else if (j.a.find("lang=pt") != std::string::npos) j.lang=i18n::Lang::PT;
      }
      youtube.setLanguage(i18n::code(j.lang));
      std::string access = musicToken;
      SDL_UnlockMutex(mu);
      Result r; r.kind = j.kind; r.key = j.a; r.stamp = j.stamp; r.offset = j.offset;
      // Avatar redondo: "^<lado>:<endereço>" pede a foto já recortada em círculo, com esse lado, em vez da miniatura 16:9 (a chave do cache fica inteira).
      int roundSide = 0;
      if (j.kind == 2 && j.a.size() > 4 && j.a[0] == '^') {
        const size_t colon = j.a.find(':');
        if (colon != std::string::npos && colon >= 2 && colon <= 5) { roundSide = std::atoi(j.a.substr(1, colon - 1).c_str()); j.a.erase(0, colon + 1); }
      }
      if (j.kind == 9) {  // leva da sequência de Shorts (pública, WEB anônimo: igual para quem tem conta e quem não tem)
        auto sequence = youtube.shortsSequence(j.query, j.token);
        if (sequence.error.empty()) {
          for (auto& id : sequence.ids) { Video v; v.id = std::move(id); v.shortForm = true; r.feed.items.push_back(std::move(v)); }
          r.feed.title = sequence.continuation;
        } else {
          r.feed.error = sequence.failure != yt::Failure::NONE ? connection::message(sequence.failure) : K::BadResponse;
          LOG("shorts: leva falhou (%s)", sequence.error.c_str());
        }
        SDL_LockMutex(mu); results.push_back(std::move(r)); SDL_UnlockMutex(mu);
        continue;
      }
      if (j.kind == 6 && yt::catalog::supported(j.a)) {
        if (j.catalogBackend != musicRevision.load() || (consoleAccount && j.backend != consoleAccount->revision())) continue;
        r.catalogRoute = true; r.catalogBackend = j.catalogBackend;
        r.backend = j.backend;
        catalog.setToken(access);
        r.feed.title = catalog.handle(j.a);
        if (r.feed.title.rfind("ok\t",0) == 0) r.catalog = true;
        auto route=yt::catalog::query(j.a);
        if (route["kind"]=="search") {
          if (!r.catalog) r.feed.title=std::string("error\t")+i18n::get(j.lang,K::BadResponse)+"\n";
          r.catalog=true;
        }
        bool accountFallback = !r.catalog && consoleAccount && consoleAccount->active() && yt::ConsoleAccount::supports(j.a);
        // "signed_out" (Biblioteca sem conta) chega ao cliente como pedido de login, não como falta de resposta
        if (!r.catalog && !accountFallback && r.feed.title != "error\tsigned_out\n") { r.feed.error = K::NoResponse; r.feed.title.clear(); }
        if (r.catalog || !accountFallback) {
          LOG("catalogo console: %s, %u bytes, music=%s%s%s",j.a.substr(0,j.a.find('?')).c_str(),(unsigned)r.feed.title.size(),catalog.musicSource.c_str(),
              catalog.authError.empty() ? "" : ", conta recusada: ",catalog.authError.c_str());
          SDL_LockMutex(mu); results.push_back(std::move(r)); SDL_UnlockMutex(mu); continue;
        }
        r.feed.title.clear();
      }
      std::string accountPath = j.a;
      bool feedJob = j.kind == 0 || j.kind == 1 || j.kind == 3;
      if (feedJob) accountPath = "/api/feed?kind=" + j.feedKind + "&offset=" + std::to_string(j.offset) +
          "&fresh=" + (j.fresh ? "1" : "0") + "&lang=" + i18n::code(j.lang);
      if (j.kind == 0 && !j.query.empty()) accountPath += "&shelf=" + j.query;
      bool accountRoute = consoleAccount && yt::ConsoleAccount::supports(accountPath);
      if (accountRoute && j.backend != consoleAccount->revision()) continue;
      r.accountRoute = accountRoute; r.backend = j.backend;
      auto nativeAccount = [&]() {
        auto path = accountPath;
        if (path.find("lang=") == std::string::npos) path += (path.find('?') == std::string::npos ? "?lang=" : "&lang=") + std::string(i18n::code(j.lang));
        auto reply = consoleAccount->request(path);
        r.localAccount = true; r.backend = consoleAccount->revision();
        if (reply.ok()) {
          if (feedJob) {
            std::vector<uint8_t> raw(reply.body.begin(), reply.body.end()); parseFeed(raw, r.feed);
          } else r.feed.title = std::move(reply.body);
        } else if (j.kind == 6) {
          // O kind 6 leva as listas (/api/nav, canal) E as ações da conta (Assistir mais tarde, inscrever, fila): só a lista "não carregou".
          const std::string route = j.a.substr(0, j.a.find('?'));
          const bool list = route == "/api/nav" || route == "/api/nav/channel";
          r.feed.title = std::string("erro\t") + i18n::get(j.lang,
              reply.error == "signed_out" ? K::AccountRequired : list ? K::ListLoadFailed : K::ActionFailed) + "\n";
        } else {
          // Por tipo (console_account.cpp), nunca por texto; o relógio errado é aviso próprio, com a hora do console, como na rota anônima.
          const std::string& code = reply.error;
          r.feed.error = code == "clock" ? K::ClockWrong : code == "tls" ? K::TLSFailed : code == "dns" ? K::DNSFailed : code == "offline" ? K::NetworkFailed
                       : (code == "unavailable" || code == "temporarily_unavailable") ? K::YouTubeRefused : K::BadResponse;
          if (code == "clock") r.feed.errorDetail = std::string(i18n::get(j.lang, K::ConsoleClock)) + connection::clock();
        }
        if (j.kind == 7 && !reply.ok()) LOG("histórico nativo: %s", reply.error.c_str());
      };
      if (accountRoute && !(j.native && feedJob && j.feedKind == "home")) {
        nativeAccount();
        if (j.kind == 7) continue;
        SDL_LockMutex(mu); results.push_back(std::move(r)); SDL_UnlockMutex(mu);
        continue;
      }
      if (j.native && j.kind != 2) {
        yt::Page page;
        if (j.kind == 5) page = youtube.next(j.a.substr(11,11));
        else if (j.feedKind == "home") page = youtube.home();
        else page = youtube.search(j.kind == 6 ? j.query : j.a);
        if (j.feedKind == "home" && page.error.empty() && page.cards.empty())
          page = youtube.search(i18n::get(j.lang, K::FootballQuery));
        if (page.error.empty() && (j.kind != 5 || !page.cards.empty())) {
          r.feed.direct = true;
          for (auto& card : page.cards) {
            Video v; v.id = std::move(card.id); v.title = std::move(card.title); v.members = card.members; v.shortForm = card.shortForm;
            v.channel = std::move(card.channel); v.views = std::move(card.views); v.date = std::move(card.date); v.dur = card.duration;
            v.live = v.dur == 0;  // Card: 0 = ao vivo (liveMark no collect), -1 = desconhecida
            r.feed.items.push_back(std::move(v));
          }
          r.feed.title = j.kind == 6 ? j.query : j.a;
        } else {
          r.feed.error = connection::message(page.failure);
          if(page.failure==yt::Failure::TLS_DATE)r.feed.errorDetail=std::string(i18n::get(j.lang,K::ConsoleClock))+connection::clock();
          LOG("catalogo: falha %s%s%s",yt::failureName(page.failure),r.feed.errorDetail.empty()?"":" ",r.feed.errorDetail.c_str());
        }
      }
      if (r.feed.direct || r.feed.error != K::None) {
        SDL_LockMutex(mu); results.push_back(std::move(r)); SDL_UnlockMutex(mu);
        continue;
      }
      // Só miniatura chega aqui com rota própria; os outros pedidos sem conta, catálogo nem busca nativa não têm de onde responder.
      if (j.kind != 2) {
        r.feed.error = K::NoResponse;
      } else {
        std::vector<uint8_t> image;
        bool native = false;
        if (consoleAccount && j.a.rfind("~yt", 0) == 0) {
          auto url = consoleAccount->pictureUrl(j.a);
          auto img = url.empty() ? yt::Response{} : https->request(url);
          native = img.status == 200 && img.error.empty();
          if (native) image.assign(img.body.begin(), img.body.end());
        }
        bool markedBanner = !j.a.empty() && j.a.front() == '!';
        bool banner = markedBanner || (j.w == 1184 && j.h == 160);
        std::string address = markedBanner ? j.a.substr(1) : j.a;
        bool artwork = !yt::catalog::imageUrl(address).empty(), jpegTried=false;
        // #15: fonte da miniatura. Cartão de até 640 px: sddefault.jpg (640x480, a faixa preta é cortada na decodificação); só acima
        // de 640 px o hq720.jpg (1280x720). Sem elas, a URL do feed e por último o JPEG de 320x180. Cada miniatura loga a fonte.
        const bool wide = j.w > 640;
        const char* source = "feed";
        // Cache em disco (disk_cache.hpp): o JPEG que já veio do YouTube uma vez; sem ele, a rede decide como sempre.
        const bool cacheable = !banner && diskcache::validId(j.a);
        bool fromDisk = false;
        // Vencida (> 7 dias) também sobe na hora: o que já está no disco nunca espera a rede (que pode levar dezenas de segundos para falhar).
        // Depois um pedido `fresh` busca a nova por trás e a troca na vaga; se a rede falhar, a velha continua na tela.
        bool stale = false;
        if (cacheable && !j.fresh && diskcache::readThumb(j.a, wide ? "hq720" : "sd", image, &stale)) { native = true; fromDisk = true; source = wide ? "hq720" : "sd"; revalidateLater = stale; }
        if (!native && artwork && !banner) {
          auto hd = wide ? yt::catalog::hdThumbnail(address) : yt::catalog::sdThumbnail(address);
          if (!hd.empty()) {
            auto img = https->request(hd);
            if (img.status == 200 && img.error.empty()) { native = true; source = wide ? "hq720" : "sd"; image.assign(img.body.begin(), img.body.end()); }
          }
        }
        if (artwork && !banner && !native) {
          auto art = yt::catalog::sizedArt(address, std::max(j.w, j.h));
          if (!art.empty()) {
            auto img = https->request(art);
            if (img.status == 200 && img.error.empty()) { native = true; source = "art"; image.assign(img.body.begin(), img.body.end()); }
          }
        }
        if (artwork && !native) {
          auto img = https->request(yt::catalog::imageUrl(address));
          native = img.status == 200 && img.error.empty();
          if (native) image.assign(img.body.begin(),img.body.end());
          else {
            auto fallback=yt::catalog::jpegThumbnail(address);
            if(!fallback.empty() && fallback!=yt::catalog::imageUrl(address)){
              jpegTried=true;auto jpg=https->request(fallback);native=jpg.status==200 && jpg.error.empty();
              if(native){source="fallback";image.assign(jpg.body.begin(),jpg.body.end());}
            }
          }
        }
        if (!native && j.a.size() == 11 && j.a.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") == std::string::npos) {
          // #15 (por id): sddefault.jpg até 640 px de largura, hq720.jpg acima disso; sem elas a de 320x180 de sempre.
          // A decodificação grande é serializada (decodeMu) e o slot da GPU segue com o tamanho do cartão.
          yt::Response img;
          img = https->request("https://i.ytimg.com/vi/" + j.a + (wide ? "/hq720.jpg" : "/sddefault.jpg")); source = wide ? "hq720" : "sd";
          if (!(img.status == 200 && img.error.empty())) { img = https->request("https://i.ytimg.com/vi/" + j.a + "/mqdefault.jpg"); source = "fallback"; }
          native = img.status == 200 && img.error.empty();
          if (native) image.assign(img.body.begin(), img.body.end());
        }
        if (native) {
          int w, h, n;
          // Não decodifica dimensões arbitrárias recebidas pela rede.
          if (!stbi_info_from_memory(image.data(), (int)image.size(), &w, &h, &n) || (artwork || (native && j.a.rfind("~yt",0) == 0) ? (w < 1 || h < 1 || w > 2048 || h > 2048 || int64_t(w)*h > 2097152) : native ? !((w == 320 && h == 180) || (w == 640 && h == 480) || (w == 1280 && h == 720)) : (w != j.w || h != j.h))) { w = h = 0; }
          if (!w && artwork && !jpegTried) {
            auto fallback=yt::catalog::jpegThumbnail(address);
            if(!fallback.empty() && fallback!=address){
              auto jpg=https->request(fallback);
              if(jpg.status==200 && jpg.error.empty()){
                image.assign(jpg.body.begin(),jpg.body.end());
                if(!stbi_info_from_memory(image.data(),int(image.size()),&w,&h,&n) || w<1 || h<1 || w>2048 || h>2048 || int64_t(w)*h>2097152)w=h=0;
                LOG("miniatura: JPEG fallback ok=%d",w>0);
                source = "fallback";
              }
            }
          }
          const bool bigImage = int64_t(w) * h > 400000;
          if (bigImage) SDL_LockMutex(decodeMu);
          const uint32_t decodeStart = SDL_GetTicks();
          unsigned char* px = w ? stbi_load_from_memory(image.data(), (int)image.size(), &w, &h, &n, 4) : nullptr;
          const uint32_t decodeMs = SDL_GetTicks() - decodeStart;
          const int decodedW = w, decodedH = h;
          int cropY = 0, cropH = h;  // sddefault (640x480): corta 60 px de cima e de baixo, ficando 640x360 (16:9 vem com faixa preta; vertical vem com fundo desfocado)
          if (px && !std::strcmp(source, "sd") && w == 640 && h == 480) { cropY = 60; cropH = 360; }
          if (px) {
            r.w = j.w; r.h = j.h;
            if (roundSide >= 16 && roundSide <= std::min(j.w, j.h) && roundSide % 2 == 0 && !banner) {
              r.rgba.assign((size_t)j.w*j.h*4,0);
              roundAvatar(px, w, h, roundSide, r.rgba.data(), j.w, j.h);
            } else if (artwork || (native && j.a.rfind("~yt",0) == 0)) {
              r.rgba.assign((size_t)j.w*j.h*4,0);
              double scale = std::min(double(j.w)/w,double(j.h)/cropH);
              int dw = std::max(1,int(w*scale)), dh = std::max(1,int(cropH*scale));
              if (banner) { dw = j.w; dh = j.h; }
              int dx = (j.w-dw)/2, dy = (j.h-dh)/2;
              if (w > dw || cropH > dh) boxScale(px, w, h, 0, cropY, w, cropH, r.rgba.data() + 4 * ((size_t)dy * j.w + dx), 4 * j.w, dw, dh);
              else for (int y = 0; y < dh; ++y) for (int x = 0; x < dw; ++x)
                std::memcpy(r.rgba.data()+4*((y+dy)*j.w+x+dx),px+4*(((cropY+y*cropH/dh))*w+x*w/dw),4);
            } else if (w == j.w && h == j.h) r.rgba.assign(px, px + (size_t)w*h*4);
            else {
              r.rgba.resize((size_t)j.w*j.h*4);
              if (w > j.w || cropH > j.h) boxScale(px, w, h, 0, cropY, w, cropH, r.rgba.data(), 4 * j.w, j.w, j.h);
              else for (int y=0; y<j.h; ++y) for (int x=0; x<j.w; ++x)
                std::memcpy(r.rgba.data() + 4*(y*j.w+x), px + 4*(((cropY+y*cropH/j.h))*w + x*w/j.w), 4);
            }
            stbi_image_free(px);
            if (cacheable && !fromDisk && (!std::strcmp(source, "sd") || !std::strcmp(source, "hq720"))) diskcache::putThumb(j.a, source, image);
            LOG("miniatura: fonte=%s%s %dx%d%s -> %dx%d decod=%ums", source, fromDisk ? " (disco)" : "", decodedW, decodedH, cropH != decodedH ? " (corte 640x360)" : "", j.w, j.h, (unsigned)decodeMs);
          }
          if (!px && fromDisk) { diskcache::drop(j.a, source); LOG("miniatura: arquivo do disco nao decodifica, apagado (%s)", j.a.c_str()); }
          if (bigImage) SDL_UnlockMutex(decodeMu);
        }
      }
      SDL_LockMutex(mu); results.push_back(std::move(r)); SDL_UnlockMutex(mu);
      if (revalidateLater) { Job again = j; again.fresh = true; addLow(again); }
    }
  }
  bool pop(Result& r) { SDL_LockMutex(mu); bool ok = !results.empty(); if (ok) { r = std::move(results.front()); results.pop_front(); } SDL_UnlockMutex(mu); return ok; }
};

// ---------------------------------------------------------------- miniaturas na GPU (vagas reaproveitadas) e cor média
struct Thumbs {
  struct Slot { gfx::Tex tex; std::string id; uint64_t used = 0; Color avg{0.2f, 0.2f, 0.25f, 1}; };
  std::map<std::string,uint64_t> retryAt;
  std::vector<Slot> slots; std::map<std::string, int> byId; std::map<std::string, Result> waiting;
  static constexpr size_t budgetBytes = 64u * 320 * 180 * 4;
  int maxSlots = 64, width = 320, height = 180; uint64_t generation = 1;
  static constexpr int bannerWidth = 1184, bannerHeight = 160;
  Slot bannerSlot;
  size_t bannerBytes = 0;
  static size_t allocation(gfx::Gfx& g, const gfx::Tex& tex) {
    VkMemoryRequirements req; vkGetImageMemoryRequirements(g.dev, tex.img, &req);
#ifdef __XSDK__
    return (req.size + 65535u) & ~size_t(65535u);
#else
    return req.size;
#endif
  }
  static void release(gfx::Gfx& g, Slot& s) {
    vkFreeDescriptorSets(g.dev, g.pool, 1, &s.tex.set);
    vkDestroyImageView(g.dev, s.tex.view, nullptr); vkDestroyImage(g.dev, s.tex.img, nullptr); vkFreeMemory(g.dev, s.tex.mem, nullptr);
  }
  size_t slotBytes = 0, peakPending = 0;
  void configure(gfx::Gfx& g, Worker& worker, int cols, bool cover = false, bool banner = false) {
    int w = cover ? 640 : cols == 3 ? 384 : 320, h = cover ? 360 : cols == 3 ? 216 : 180;
    if (w == width && h == height && banner == bool(bannerBytes)) return;
    gfx::quiesce(g,"thumbnail layout");
    for (auto& s : slots) release(g, s);
    if (bannerBytes) { release(g, bannerSlot); bannerSlot = {}; bannerBytes = 0; }
    if (banner) {
      bannerSlot.tex = gfx::makeImage(g, bannerWidth, bannerHeight, VK_FORMAT_R8G8B8A8_UNORM, true);
      bannerBytes = allocation(g, bannerSlot.tex);
    }
    slots.clear(); byId.clear(); waiting.clear(); retryAt.clear(); generation++;
    width = w; height = h; maxSlots = 64; slotBytes = peakPending = 0;
    SDL_LockMutex(worker.mu); worker.jobs.clear(); worker.lowJobs.clear(); worker.results.clear(); SDL_UnlockMutex(worker.mu);
  }
  const Slot* get(Worker& w, const std::string& id, uint64_t frame, bool direct = false, bool banner = false) {
    if (banner && bannerSlot.id == id) return &bannerSlot;
    auto it = byId.find(id);
    if (it != byId.end()) { Slot& s = slots[(size_t)it->second]; s.used = frame; return &s; }
    auto failed = retryAt.find(id);
    if (failed != retryAt.end()) {
      if (SDL_GetTicks() < failed->second) return nullptr;
      retryAt.erase(failed);
    }
    if (!waiting.count(id) && waiting.size() < 8) {
      Job j{2, id, generation}; j.native = direct; j.w = banner ? bannerWidth : width; j.h = banner ? bannerHeight : height; w.add(j); waiting[id] = Result{};
    }
    return nullptr;
  }
  void arrived(Result&& r) {
    if (r.stamp != generation) return;
    // Revalidação que falhou (sem rede) não pode apagar a miniatura vencida que ainda espera a vez de subir para a GPU.
    auto pending = waiting.find(r.key);
    if (pending != waiting.end() && !pending->second.rgba.empty() && r.rgba.empty()) return;
    waiting[r.key] = std::move(r);
    size_t bytes = 0; for (auto& it : waiting) bytes += it.second.rgba.size();
    peakPending = std::max(peakPending, bytes);
  }
  // Telemetria da carga (vai para o log de execução na "Home pronta"): lotes, miniaturas e tempo gasto no thread da UI.
  uint32_t batches = 0, uploaded = 0; double uploadMs = 0, uploadMaxMs = 0;
  void upload(gfx::Gfx& g, uint64_t frame, int budget) {
    // As cópias do quadro saem juntas (uma submissão, uma espera) em vez de duas esperas da fila por miniatura.
    std::vector<gfx::UploadItem> batch; std::vector<int> which; /* índice da vaga (-1: faixa); os ponteiros só se resolvem no fim, porque slots pode realocar */ std::vector<std::vector<uint8_t>> keep; keep.reserve((size_t)std::max(budget, 0));
    for (auto it = waiting.begin(); it != waiting.end() && budget > 0;) {
      Result& r = it->second;
      if (r.kind != 2) { ++it; continue; }
      if (!r.rgba.empty() && r.w == bannerWidth && r.h == bannerHeight && bannerBytes) {
        keep.push_back(std::move(r.rgba));
        batch.push_back({nullptr, keep.back().data(), keep.back().size(), false}); which.push_back(-1);
        bannerSlot.id = r.key; it = waiting.erase(it); budget--; continue;
      }
      if (r.rgba.empty() || r.w != width || r.h != height) {
        if (retryAt.size() >= 64) retryAt.erase(retryAt.begin());
        retryAt[r.key] = SDL_GetTicks() + 30000; it = waiting.erase(it); continue;
      }
      int idx; bool fresh = false;
      auto existing = byId.find(r.key);
      if (existing != byId.end()) idx = existing->second;  // a nova de uma miniatura já na tela (revalidação): mesma vaga, sem duplicar
      else if ((int)slots.size() < maxSlots) {
        slots.push_back({}); idx = (int)slots.size() - 1; fresh = true;
        slots[(size_t)idx].tex = gfx::makeImage(g, width, height, VK_FORMAT_R8G8B8A8_UNORM, true, false);
        if (!slotBytes) {
          slotBytes = allocation(g, slots[(size_t)idx].tex);
          maxSlots = std::min(64, (int)((budgetBytes - bannerBytes) / slotBytes));
          LOG("miniaturas %dx%d: RGBA %u, alocação %u bytes/vaga, limite %d vagas = %u bytes", width, height,
              (unsigned)(width * height * 4), (unsigned)slotBytes, maxSlots, (unsigned)(maxSlots * slotBytes));
        }
      }
      else {
        idx = 0; for (size_t i = 1; i < slots.size(); i++) if (slots[i].used < slots[(size_t)idx].used) idx = (int)i;
        if (slots[(size_t)idx].used + 2 >= frame) break;  // tudo em uso agora: espera
        byId.erase(slots[(size_t)idx].id);
        // Sem vkDeviceWaitIdle: a vaga só é escolhida se ficou 3 quadros sem uso, e a cópia (uploadMany) espera a fila esvaziar antes de escrever nela.
      }
      Slot& s = slots[(size_t)idx];
      // cor média (amostrada) para o ambiente: mais saturada e escura, para tingir o fundo sem brigar com o texto
      double ar = 0, ag = 0, ab = 0; int n = 0;
      for (size_t i = 0; i < r.rgba.size(); i += 4 * 37) { ar += r.rgba[i]; ag += r.rgba[i + 1]; ab += r.rgba[i + 2]; n++; }
      Color c{(float)(ar / n / 255), (float)(ag / n / 255), (float)(ab / n / 255), 1};
      float l = (c.r + c.g + c.b) / 3;
      c = {std::clamp(l + (c.r - l) * 1.8f, 0.f, 1.f), std::clamp(l + (c.g - l) * 1.8f, 0.f, 1.f), std::clamp(l + (c.b - l) * 1.8f, 0.f, 1.f), 1};
      s.avg = c; s.id = r.key; s.used = frame; byId[r.key] = idx;
      keep.push_back(std::move(r.rgba));
      batch.push_back({nullptr, keep.back().data(), keep.back().size(), fresh}); which.push_back(idx);
      it = waiting.erase(it); budget--;
    }
    if (batch.empty()) return;
    for (size_t i = 0; i < batch.size(); i++) batch[i].tex = which[i] < 0 ? &bannerSlot.tex : &slots[(size_t)which[i]].tex;
    const uint64_t t0 = SDL_GetPerformanceCounter();
    gfx::uploadMany(g, batch.data(), batch.size());
    const double ms = double(SDL_GetPerformanceCounter() - t0) * 1000.0 / double(SDL_GetPerformanceFrequency());
    batches++; uploaded += (uint32_t)batch.size(); uploadMs += ms; uploadMaxMs = std::max(uploadMaxMs, ms);
  }
};

// ---------------------------------------------------------------- entrada com repetição
struct Input {
  enum { UP, DOWN, LEFT, RIGHT, A, B, X, Y, START, BACK, LB, RB, LT, RT, L3, R3, N };
  bool held[N] = {}; uint64_t since[N] = {}, lastRep[N] = {}; bool fired[N] = {};
  void set(int b, bool down, uint64_t now) {
    if (down && !held[b]) { fired[b] = true; since[b] = now; lastRep[b] = now; }
    held[b] = down;
  }
  void tick(uint64_t now) {
    // Segurar CIMA/BAIXO acelera: 90 ms entre repetições, 60 ms depois de 1 s e 42 ms depois de 2 s (a rolagem acompanha por tempo); ESQUERDA/DIREITA (valores, volume) ficam em 90.
    for (int b : {UP, DOWN, LEFT, RIGHT}) {
      const uint64_t held_ms = now - since[b], gap = (b == UP || b == DOWN) ? (held_ms > 2000 ? 42 : held_ms > 1000 ? 60 : 90) : 90;
      if (held[b] && held_ms > 380 && now - lastRep[b] > gap) { fired[b] = true; lastRep[b] = now; }
    }
  }
  bool hit(int b) { bool f = fired[b]; fired[b] = false; return f; }
  void clear() { for (auto& f : fired) f = false; }
};

#include "music_navigation.hpp"
#include "ui_cards.hpp"
#include "local_library_ui.hpp"
#include "update/ui.hpp"
#include "nest_picker.hpp"
#include "sponsorblock_ui.hpp"
#include "search_ui.hpp"
#include "input_xam.hpp"  // fila de teclas do XAM autodiagnosticada (Frente X)
#include "player_c123.hpp"  // C1 C2 C3
#include "ui_context.hpp"
#include "ui_home.hpp"
#include "ui_settings.hpp"
#include "ui_shell.hpp"
#include "ui_search.hpp"
#include "ui_collection.hpp"
#include "ui_channel.hpp"
#include "ui_comments.hpp"
#include "ui_player.hpp"
#include "ui_player_c123.hpp"  // C1 C2 C3
#include "ui_shorts.hpp"
#include "ui_remote_panel.hpp"
#include "remote_page.hpp"
#include "ui_music.hpp"
#include "ui_miniplayer.hpp"
#ifndef __XSDK__
#include "yt/bench/search/frame_probe.hpp"
#endif

int run(int argc, char** argv) {
  (void)argc; (void)argv;
#ifdef __XSDK__
  boot_event("begin","environment.fault-handler","optional, opt-in only");
  install_player_fault_handler();
  boot_event("end","environment.fault-handler","probe returned");
  SDL_SetHint("SDL_AUDIO_XSDK_HARDWARE_THREAD","1");
  std::string assets = "";
#else
  std::string assets = std::getenv("XT_ASSETS") ? std::getenv("XT_ASSETS") : "assets/";
#endif
  if (!assets.empty() && assets.back() != '/') assets += '/';
  boot_event("begin","settings","reading interface configuration");
  startup::configure(assets);
  boot_event("end","settings","language=%s",i18n::code(startup::language));
  boot_event("begin","sdl.init","gamepad/audio; no Xbox Live requirement");
#ifdef __XSDK__
  bool initialized=SDL_Init(SDL_INIT_GAMEPAD|SDL_INIT_EVENTS|SDL_INIT_AUDIO);
#else
  bool initialized=SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD|SDL_INIT_AUDIO);
  const char* startupTest=std::getenv("XT_STARTUP_ERROR");
  if(startupTest && !std::strcmp(startupTest,"sdl"))initialized=false;
#endif
  boot_event(initialized?"end":"error","sdl.init","ok=%d error=%s",initialized,initialized?"none":SDL_GetError());
  if(!initialized)return startup::fail(K::StartupSDL,SDL_GetError());
#ifdef __XSDK__
  storage::Toast storageToast(ExLoadedImageName && storage::usbPath(ExLoadedImageName));
#else
  storage::Toast storageToast;
#endif
  auto* storageDir=new std::string(assets);
  if(auto* thread=yt::worker(startup::checkStorage,"storage",storageDir))SDL_DetachThread(thread);
  else delete storageDir;
  boot_event("begin","fonts.preflight","four bundled TTF headers");
  auto missingFonts=startup::missingFonts(assets);
  boot_event(missingFonts.empty()?"end":"error","fonts.preflight","missing=%s",missingFonts.empty()?"none":missingFonts.c_str());
  if(!missingFonts.empty())return startup::fail(K::StartupFonts,missingFonts,K::StartupCopy);
  Settings settings; settings.load(assets);
  ui::buttons360 = settings.buttonStyle == 1;
  yt::placeThread("presentation",0,2);
  auto tr = [&](K key) { return i18n::get(settings.lang, key); };
  if (FILE* f = std::fopen((assets + "marca.txt").c_str(), "r")) {
    char line[64] = {0};
    if (std::fgets(line, sizeof(line), f)) { brandName = line; while (!brandName.empty() && (brandName.back() == '\n' || brandName.back() == '\r')) brandName.pop_back(); }
    if (std::fgets(line, sizeof(line), f) && !std::strncmp(line, "retangulo", 9)) brandRect = true;
    if (brandName.empty()) brandName = "Tube360";
    std::fclose(f);
  }
  LOG("%s iniciando", brandName.c_str());
#if defined(TUBE360_F40_BENCH) || defined(TUBE360_F33_BENCH)
  if (FILE* f = std::fopen((assets + "mudo.txt").c_str(), "r")) { player::benchMute = true; std::fclose(f); LOG("bancada: mudo.txt, volume zero"); }
#endif
  static gfx::Gfx g{};
  g.aspectMode = settings.displayAspect;
  gfx::emergencyGraphics=&g;startup::releaseGraphics=gfx::closeForEmergency;
  gfx::failureScreen=[](const char* reason){startup::fail(K::StartupVideo,reason);};
  if (FILE* f = std::fopen((assets + "video-metrics.txt").c_str(),"r")) { std::fscanf(f,"%d",&g.videoMetrics); std::fclose(f); }
  const char* shotPath = std::getenv("XT_SHOT");
  g.readback = shotPath != nullptr;
  // Piso de 19 px no canvas de 720 (decisão de 2026-11-29): nada de texto de leitura abaixo disso. Só o selo de resolução do player
  // (F_BADGE) é menor, porque o valor aparece por extenso na dica do ícone em foco. F_HINT (decisão de 2026-12-14) é o rótulo das dicas
  // do Short em tela 4:3, onde a 19 px elas não cabem ao lado do Short sem cobri-lo; só se usa em `ui::narrow` e fica no tamanho do texto Grande mesmo com Maior.
  const std::vector<gfx::FontSpec> fontSpecs={{"inter-400.ttf", 19}, {"inter-400.ttf", 19}, {"inter-600.ttf", 20}, {"inter-600.ttf", 23},
                                  {"inter-700.ttf", 27}, {"inter-700.ttf", 34}, {"inter-600.ttf", 22}, {"inter-600.ttf", 19},
                                  {"inter-700.ttf", 42}, {"inter-600.ttf", 20}, {"inter-300.ttf", 27}, {"inter-700.ttf", 58},
                                  {"inter-600.ttf", 24.2f}, {"inter-400.ttf", 19}, {"inter-400.ttf", 19},
                                  {"inter-400.ttf", 19}, {"inter-700.ttf", 15}, {"inter-400.ttf", 14}};
  // O-boot: o tamanho do atlas depende da altura escolhida e da escala do texto.
  auto specsFor = [&](const display::Layout& layout) {
    auto specs = fontSpecs;
    if (layout.large) {
      for (size_t i=0;i<specs.size();++i) {
        if (i==ui::F_LOGO || i==ui::F_LOGOL || i==ui::F_CODE || i==ui::F_HERO || i==ui::F_BIG || i==ui::F_BADGE) continue;
        specs[i].px *= i==ui::F_HINT ? std::min(layout.fontScale,1.5f) : layout.fontScale;  // as dicas do Short em 4:3 não crescem com o texto Maior: o espaço ao lado do Short não cresce
      }
    }
    return specs;
  };
  struct BootFonts {
    const std::string& dir;
    std::vector<gfx::FontSpec> specs;
    gfx::FontAtlas atlas;
    SDL_Thread* thread = nullptr;
    float scale = 0, fontScale = 0;
    explicit BootFonts(const std::string& assets) : dir(assets) {}
    static int work(void* data) {
      auto& fonts = *static_cast<BootFonts*>(data);
      try {
        return gfx::packFonts(fonts.dir, fonts.specs, fonts.scale, fonts.atlas, true) ? 0 : -1;
      } catch (const std::exception& error) {
        boot_event("info","fonts.pack","state=failed; worker: %s",error.what());
      }
      return -1;
    }
    int join() {
      int result = -1;
      if (thread) { SDL_WaitThread(thread, &result); thread = nullptr; }
      return result;
    }
    ~BootFonts() { join(); }
  } bootFonts(assets);
  auto startFonts = [&](int height) {
    auto layout = display::layout(height * 16 / 9, height, settings.textSize);
    bootFonts.scale = layout.scale;
    bootFonts.fontScale = layout.fontScale;
    bootFonts.specs = specsFor(layout);
    bootFonts.thread = yt::worker(BootFonts::work, "fonts", &bootFonts);
    if (!bootFonts.thread) boot_event("info","fonts.prepare","worker=0; synchronous fallback");
  };
  boot_event("begin","gpu.init","requested_output=%dp",settings.outputHeight);
  if (!gfx::init(g, (settings.outputHeight==480 ? 640 : settings.outputHeight*16/9), settings.outputHeight, "Tube360", startFonts)) return startup::fail(K::StartupVideo,SDL_GetError()); // O-boot
#ifndef __XSDK__
  if(startupTest && !std::strcmp(startupTest,"video"))return startup::fail(K::StartupVideo,"GPU initialization (fixture)");
  if(startupTest && !std::strcmp(startupTest,"launch"))return startup::fail(K::StartupLaunch,"tube360.xex",K::StartupCopy);
  if(startupTest && !std::strcmp(startupTest,"timeout"))return startup::fail(K::StartupLaunch,tr(K::StartupTimeout));
#endif
  boot_event("end","gpu.init","swapchain=%ux%u",g.extent.width,g.extent.height);
  auto loadDisplay = [&]() {
    // Reconfigurar também pode travar: o diagnóstico precisa sobreviver fora do primeiro frame.
    boot_event("begin","display.fonts","extent=%ux%u large_text=%d",g.extent.width,g.extent.height,settings.textSize);  // large_text=0/1/2: o nome fica porque tests/hardware lê
    boot_event("begin","settings.layout","extent=%ux%u large=%d",g.extent.width,g.extent.height,settings.textSize);
    auto layout = display::layout(g.extent.width,g.extent.height,settings.textSize,gfx::outputAspect(g));
    ui::W = layout.width; ui::large = layout.large; ui::narrow = layout.narrow; ui::textScale = layout.fontScale;
    g.rtlText = i18n::rtl(settings.lang);
    g.scale = layout.scale; g.scaleX = layout.scaleX; g.insetX = layout.insetX; g.insetY = layout.insetY;
    LOG("layout: %.0fx720, %s, texto %s, margem %.0fx%.0f",ui::W,ui::narrow ? "4:3" : "wide",layout.textSize==2 ? "maior" : ui::large ? "grande" : "normal",g.insetX,g.insetY);
    LOG("formato: painel %.3f, escolha %s, efetivo %.3f, pixel %.3f:1",gfx::outputAspect(),settings.displayAspect==display::AspectMode::Wide ? "16:9" : settings.displayAspect==display::AspectMode::Standard ? "4:3" : "auto",gfx::outputAspect(g),g.pixelAspect);
    // O-boot: a extensão real prevalece se o swapchain mudou de altura durante a abertura.
    gfx::FontAtlas* prepared = nullptr;
    if (bootFonts.thread) {
      if (bootFonts.join() == 0 && bootFonts.scale == layout.scale && bootFonts.fontScale == layout.fontScale)
        prepared = &bootFonts.atlas;
      boot_event("info","fonts.prepare","worker=1 reused=%d",prepared != nullptr);
    }
    if (!prepared) bootFonts.atlas = {};
    bool loaded=gfx::loadFonts(g,assets,specsFor(layout),prepared);
    if (prepared) bootFonts.atlas = {};
    boot_event(loaded?"end":"error","settings.layout","font atlas loaded=%d",loaded);
    boot_event(loaded?"end":"error","display.fonts","extent=%ux%u large_text=%d loaded=%d",g.extent.width,g.extent.height,settings.textSize,loaded);
    return loaded;
  };
  // Rede e Home saem logo depois da GPU: o pedido do feed e a conta correm junto com as fontes, os ícones e o áudio (antes esperavam por eles).
  // Nada aqui lê `g` nem o tamanho da interface; a vaga das miniaturas só se configura depois do layout (ui::columns).
  boot_network();
  diskcache::start(assets, "home-cache.txt");  // a thread lê a última Home enquanto o boot segue; o primeiro quadro não espera por ela
  boot_event("begin","network.workers","HTTP/account/update workers");
  updates::Service updater(assets);
  updates::UI updateUI;
  auto accountNet = yt::accountTransport();
  auto consoleAccount = std::make_shared<yt::ConsoleAccount>(*accountNet, assets + "yt-console-account.json");
  consoleAccount->select(true);
  Worker worker; worker.consoleAccount = consoleAccount;
  SDL_Thread* wt = yt::worker(Worker::main, "trabalho", &worker);
  // Conta e pareamento não esperam as buscas do feed.
  Worker control; control.consoleAccount = consoleAccount; control.finishJobs = true; control.hw = 5;
  SDL_Thread* ct = yt::worker(Worker::main, "conta", &control);
  Worker navWorker; navWorker.consoleAccount = consoleAccount; navWorker.hw = 5;
  SDL_Thread* nt = yt::worker(Worker::main, "navegação", &navWorker);
  MusicNavigation nav;
  LocalLibraryUI localUI(assets); nav.local=&localUI.library; nav.marks=&localUI.marks;
  // miniaturas numa fila própria, com 3 threads: não esperam atrás das buscas das categorias
  Worker thumbsWorker; thumbsWorker.consoleAccount = consoleAccount; thumbsWorker.hw = 5; thumbsWorker.spreadIdle = true;
  SDL_Thread* tw[3];
  for (auto& th : tw) th = yt::worker(Worker::main, "miniaturas", &thumbsWorker);
  if(!wt || !ct || !nt || !tw[0] || !tw[1] || !tw[2])return startup::fail(K::StartupSDL,"worker: "+std::string(SDL_GetError()));
  boot_event("end","network.workers","threads created; failures remain local");
  boot_event("begin","phone.start","optional SSDP/lounge receiver");
  cast::Receiver phone(assets, brandName); phone.enable(true);
  boot_event("end","phone.start","enable returned; discovery failures do not block Home");
  cast::Status phoneStatus; uint64_t phoneStateAt = 0, phonePlaybackSerial = 0, playerPositionRevision = 0;
  float phoneGain = 1;
  bool endTimerPending = false;
  Thumbs thumbs;
  // "Home pronta": primeiro quadro em que a Home mostra um feed (da rede ou do disco) e a primeira fileira já tem miniatura. Carimbos em `info`.
  struct HomeReady { uint64_t startTicks = 0, fillUntil = 0; uint32_t feedAt = 0, thumbAt = 0; bool done = false, cache = false; } homeReady;
  std::vector<Shelf> cats;
  Shelf results; bool inResults = false; int cat = 0;
  Shelf instant;  // busca instantânea: a lista do pedido que corre enquanto se digita (descartada ao sair da busca)
  Account account; bool accountBusy = false, accountKnown = false, accountFailed = false;
  uint64_t accountAt = 0, stamp = 0, accountBackend = consoleAccount->revision();
  // Conta guardada neste console: o token mora em yt-console-account.json. `savedKey` identifica essa conta no cache da Home (hash do token,
  // nunca o token); com a conta de outra pessoa a chave muda e a Home guardada deixa de valer.
  auto savedAccountKey = [&]() -> std::string {
    std::string raw; if (!diskcache::readFile(assets + "yt-console-account.json", raw, 64 * 1024)) return "";
    auto at = raw.find("\"refresh_token\""); if (at == std::string::npos) return "";
    auto colon = raw.find(':', at); if (colon == std::string::npos) return "";
    auto open = raw.find('"', colon); if (open == std::string::npos) return "";
    auto close = raw.find('"', open + 1); if (close == std::string::npos || close == open + 1) return "";
    uint64_t h = 1469598103934665603ull; for (size_t i = open + 1; i < close; i++) { h ^= (unsigned char)raw[i]; h *= 1099511628211ull; }
    char out[24]; std::snprintf(out, sizeof(out), "u%016llx", (unsigned long long)h); return out;
  };
  const bool savedAccount = !savedAccountKey().empty();
  // Home guardada: uma linha de cabeçalho (chave da conta, idioma, quantidade) e um cartão por linha. Nunca guarda a busca, as outras abas nem as páginas seguintes.
  auto homeKey = [&]() { return account.signedIn() ? savedAccountKey() : std::string("anon"); };
  auto cleanField = [](std::string v) { for (char& c : v) if (c == '\t' || c == '\n' || c == '\r') c = ' '; return v; };
  auto serializeHome = [&](const Feed& feed) {
    const std::string key = homeKey(); if (key.empty()) return std::string();
    std::string out = "TUBE360-HOME\t1\t" + key + "\t" + i18n::code(settings.lang) + "\t" + std::to_string(feed.items.size()) + "\t" + (feed.more ? "1" : "0") + "\t" + cleanField(feed.title) + "\n";
    for (const auto& v : feed.items)
      out += v.id + "\t" + std::to_string(v.live ? 0 : v.dur) + "\t" + cleanField(v.channel) + "\t" + cleanField(v.views) + "\t" + cleanField(v.title) + "\t" + std::to_string(v.pos) + "\t" + yt::membershipWire(v.members) + "\t" + (v.shortForm ? "short" : "") + "\t" + cleanField(v.section) + "\t" + cleanField(v.date) + "\n";
    return out;
  };
  auto parseHome = [&](const std::string& raw, Feed& feed) {
    auto lines = net::split(raw, '\n');
    if (lines.empty()) return false;
    auto head = net::split(lines[0], '\t');
    if (head.size() < 7 || head[0] != "TUBE360-HOME" || head[1] != "1" || head[2] != homeKey() || head[3] != i18n::code(settings.lang)) return false;
    const size_t count = (size_t)std::strtoul(head[4].c_str(), nullptr, 10);
    for (size_t i = 1; i < lines.size(); i++) {
      auto f = net::split(lines[i], '\t');
      if (f.size() < 10 || f[0].empty()) continue;
      Video v; v.id = f[0]; v.dur = std::atoi(f[1].c_str()); v.channel = f[2]; v.views = f[3]; v.title = f[4];
      v.live = v.dur == 0; if (v.dur <= 0) v.dur = v.live ? 0 : -1;
      double pos = std::atof(f[5].c_str()); if (std::isfinite(pos)) v.pos = std::max(0.0, pos);
      v.members = yt::membershipWire(f[6]); v.shortForm = f[7] == "short"; v.section = f[8]; v.date = f[9];
      feed.items.push_back(v);
    }
    if (feed.items.empty() || feed.items.size() != count) { feed.items.clear(); return false; }
    feed.title = head[6]; feed.more = head[5] == "1"; feed.direct = true;
    return true;
  };
  std::string lastHomeRaw;
  bool homeCacheTried = false;
  // "Já vi" da conta (a barra dos cartões): o mapa id -> % do histórico da conta chega UMA página por pedido (/api/seen) na worker da conta,
  // depois de a Home aparecer e nunca durante o player. seenWant = leitura nova pedida; seenMore = há página seguinte nesta leitura.
  // seenEpoch: troca de conta ou de idioma (rebuildCats) começa outra leitura; a página que estava em voo da leitura velha é descartada.
  bool seenWant = false, seenBusy = false, seenMore = false; uint64_t seenSince = 0, seenReady = 0; unsigned seenEpoch = 0;
  auto requestFeed = [&](Shelf& shelf, int kind, bool fresh = false, int offset = 0, bool front = false) {
    if (!offset) { shelf.stamp = ++stamp; shelf.feed.loading = true; shelf.feed.loadingMore = false; shelf.feed.error = K::None; shelf.tryAt = SDL_GetTicks(); }
    if (shelf.kind == "live" && !account.signedIn()) { shelf.stamp = ++stamp; shelf.feed = {}; shelf.feed.more = false; return; }  // F71: nada a pedir sem conta
    if(shelf.kind=="local_later" || shelf.kind=="local_history") {
      shelf.stamp=++stamp;shelf.feed={};shelf.feed.direct=true;shelf.feed.more=false;
      for(const auto& e:shelf.kind=="local_later"?localUI.library.later:localUI.library.history){Video v;v.id=e.id;v.title=e.title;v.channel=e.channel;v.dur=e.duration;v.pos=localUI.library.position(e.id);shelf.feed.items.push_back(v);}return;
    }
    Job j{kind, shelf.query, shelf.stamp, fresh, offset}; j.lang = settings.lang; j.feedKind = shelf.kind;
    if (offset) j.query = shelf.feed.pendingShelf; else shelf.feed.pendingShelf.clear();
    j.native = !offset && (shelf.kind == "search" || (shelf.kind == "home" && !account.signedIn()));
    worker.add(j, front);
  };
  // Com a conta conectada, as listas "· Neste console" só aparecem quando têm algo (sem conta são a única lista e ficam sempre).
  auto localListShown = [&](const char* kind) {
    if (!account.signedIn()) return true;
    return !(std::string(kind) == "local_history" ? localUI.library.history : localUI.library.later).empty();
  };
  // Acompanha o conteúdo: a aba nasce quando a lista ganha o primeiro item e some quando esvazia. A aba em foco fica até a pessoa sair dela.
  auto syncLocalCats = [&]() {
    for (const char* kind : {"local_history", "local_later"}) {
      auto at = std::find_if(cats.begin(), cats.end(), [&](const Shelf& c) { return c.kind == kind; });
      const bool want = localListShown(kind), shown = at != cats.end();
      if (want && !shown) {
        // depois da última aba da conta e da lista local anterior, antes das de tema
        size_t pos = 0;
        for (size_t i = 0; i < cats.size(); ++i) if (cats[i].kind == "home" || cats[i].kind == "subs" || cats[i].kind == "live" || cats[i].kind == "history" || cats[i].kind == "later" ||
                                                  (std::string(kind) == "local_later" && cats[i].kind == "local_history")) pos = i + 1;
        const bool history = std::string(kind) == "local_history";
        Shelf shelf{tr(account.signedIn() ? (history ? K::LocalHistory : K::LocalLater) : (history ? K::ContinueWatching : K::WatchLater)), "", {}, 0, kind};
        cats.insert(cats.begin() + (long)pos, std::move(shelf));
        if (cat >= (int)pos) ++cat;
        LOG("inicio: lista local %s voltou (tem itens)", kind);
      } else if (!want && shown && (int)(at - cats.begin()) != cat) {
        const int index = (int)(at - cats.begin());
        cats.erase(at);
        if (cat > index) --cat;
        LOG("inicio: lista local %s sumiu (vazia, com conta)", kind);
      }
    }
  };
  auto rebuildCats = [&]() {
    SDL_LockMutex(worker.mu); worker.jobs.clear(); SDL_UnlockMutex(worker.mu);
    // o mapa da conta anterior não vale para a seguinte; a leitura nova sai assim que a Home voltar, sem esperar os 2 min da anterior
    localUI.marks.clearAccount(); seenWant = seenMore = false; seenReady = 0; ++seenEpoch;
    cats.clear(); cat = 0; homeReady.feedAt = 0;  // a Home trocou (conta): o carimbo espera o feed novo
    cats.push_back({tr(account.signedIn() ? K::ForYou : K::All), "", {}, 0, "home"});
    if (account.signedIn()) cats.push_back({tr(K::Subscriptions), "", {}, 0, "subs"});
    cats.push_back({tr(K::ChannelLive), "", {}, 0, "live"});  // F71 (#4): lives das inscrições (yt::liveMark); sem conta a aba só explica como ter
    if (account.signedIn()) {
      cats.push_back({tr(K::ContinueWatching), "", {}, 0, "history"});
      cats.push_back({tr(K::WatchLater), "", {}, 0, "later"});
    }
    if (localListShown("local_history")) cats.push_back({tr(account.signedIn()?K::LocalHistory:K::ContinueWatching), "", {}, 0, "local_history"});
    if (localListShown("local_later")) cats.push_back({tr(account.signedIn()?K::LocalLater:K::WatchLater), "", {}, 0, "local_later"});
    LOG("inicio: abas %zu (listas locais: %s)", cats.size() + 5, localListShown("local_history") && localListShown("local_later") ? "historico+depois" :
        localListShown("local_history") ? "historico" : localListShown("local_later") ? "depois" : "nenhuma");
    nav.signedIn=account.signedIn();nav.localRevision=0;
    const K titles[] = {K::Music, K::Football, K::Games, K::Podcasts, K::News};
    const K queries[] = {K::MusicQuery, K::FootballQuery, K::GamesQuery, K::PodcastsQuery, K::NewsQuery};
    for (int i = 0; i < 5; i++) cats.push_back({tr(titles[i]), tr(queries[i]), {}});
    requestFeed(cats[0], 0);
    if (inResults) requestFeed(results, 1, false, 0, true);
  };
  // Logado: a Home já pede o feed da CONTA (sem o feed anônimo antes) e a confirmação da conta corre junto com o resto do boot. Se o token não valer
  // mais, a resposta de /api/account desfaz isso pelo caminho de sempre (rebuildCats). accountKnown só vira verdadeiro com a resposta.
  if (savedAccount) account.state = Account::SIGNED_IN;
  rebuildCats();
  if (savedAccount) { Job j{5, "/api/account", 0}; j.lang = settings.lang; control.add(j); accountBusy = true; }
  boot_event("begin","fonts.atlas","load and upload Inter");
  if (!loadDisplay()) return startup::fail(K::StartupFonts,"inter-400.ttf, inter-600.ttf, inter-700.ttf, inter-300.ttf",K::StartupCopy);
  boot_event("end","fonts.atlas","ready");
  boot_event("begin","icons","embedded glyphs");
  loadIcons(g);
  boot_event("end","icons","ready");
  thumbs.configure(g, thumbsWorker, ui::columns(settings.cols));

  gfx::Video videoTex; g.video = &videoTex;
  boot_event("begin","video.memory","detect mapped R8 capability");
  gfx::DecodePool videoPool(g);
  boot_event("end","video.memory","mapped_capable=%d; allocation failure uses staging",videoPool.enabled);
  boot_event("begin","audio.init","PCM and controller workers");
  music::Player pl; pl.cacheBase = assets + "yt-base"; pl.init(); if(!pl.mu || !pl.cv || !pl.nmu || !pl.audio)return startup::fail(K::StartupSDL,SDL_GetError()); pl.videoMetrics = g.videoMetrics; pl.directSpeaker.init(assets);
  pl.memberAccount = consoleAccount;
  pl.videoBuffers = videoPool.enabled ? &videoPool : nullptr;
  pl.h264FullFilter=settings.h264FullFilter;
  if (FILE* f = std::fopen((assets + "decode-config.txt").c_str(),"r")) {
    int direct = 1, type = 1, threads = 4, loop = -1;
    if (std::fscanf(f,"%d %d %d %d",&direct,&threads,&type,&loop) == 4) {
      if (!direct) pl.videoBuffers = nullptr;
      pl.h264Threads = std::clamp(threads,1,6); pl.h264ThreadType = type == 2 ? FF_THREAD_SLICE : FF_THREAD_FRAME;
      pl.h264LoopFilter = std::clamp(loop,-1,1);
    }
    std::fclose(f);
  }
  boot_event("end","audio.init","ready; mapped_video_selected=%d; decode-config.txt can disable it",pl.videoBuffers!=nullptr);

  Screen screen = HOME;
  Screen navReturn = HOME, searchBack = HOME; bool searchMusic = false, navReturnRail = false;
  int zone = 0;  // 0 grade, 1 categorias
  float scroll = 0;
  bool railFocus = false; int railSel = 0; float railOpen = 0;
  PlayerExtras extras; extras.init(consoleAccount);
  sponsorblock::Worker sponsorWorker; sponsorWorker.init();
  sponsorblock::Playback sponsors; sponsorblock::UI sponsorUI;
  dearrow::Store dearrowStore;  // a thread só nasce no primeiro título pedido, e só com a opção ligada
  CommentsUI commentsUi;
  bool phonePanel = false;
  int settingsRow = 0; bool loginPanel = false, logoutPanel = false, quitPanel = false;
  K loginError = K::None;
  Color ambient{0.15f, 0.15f, 0.2f, 1}, ambientWant = ambient;
  std::string query; std::vector<std::string> recent;
  SearchUI searchUI; searchUI.worker.init(); searchUI.instant = &instant.feed.items;
  playback::SeekHold seekHold;
  PlayerUI playerUI; uint64_t& overlayUntil = playerUI.until;
  playback::QualityChoices offeredQualities(1),defaultQualities;
  bool qualityKnown=false;
  std::vector<std::string> qualityHelpLines,manualNoticeLines;
  uint64_t manualNoticeUntil=0,manualNoticeFont=0;
  i18n::Lang manualNoticeLang=settings.lang;
  float manualNoticeWidth=0;
  Screen backTo = HOME; std::string toast; uint64_t toastUntil = 0;
  cardpreview::Preview cardPreview;  // prévia animada do cartão em foco
  cardPreview.worker.cacheBase = assets + "yt-base";  // o cache do player (signatureTimestamp): a prévia não baixa a página nem o base.js
  ambientlight::Light ambientLight;  // luz ambiente: amostrada em pl.take() e desenhada por UiContext::ambientDraw
  bool mini = false; uint64_t miniSince = 0;  // miniplayer: o vídeo toca num quadro no canto e `screen` é a tela de navegação por baixo
  Video playing; bool playerFromRemote = false, localRecording=false;
  cc::Loader captionLoader; cc::Data captions;
  int captionIndex = -1; std::vector<std::string> captionLines; float captionWidth = 0;
  float captionLineWidths[2]{};
  int lastQuality = -1, lastSourceFps = -1, lastTargetFps=-1, lastOutput=-1; const char* lastMode = nullptr;
  std::string qualityLabel, resolutionLabel, seekLabel;
  int seekSecond=-1;
  std::vector<yt::AudioTrack> audioTracks;
  std::vector<std::string> trackLabels;
  std::string selectedAudio, selectedTrackLabel;
  i18n::Lang trackLang=settings.lang;
  PlayerText overlayTitle, overlayMeta, overlayChapter, tipLabel, tipValue;
  std::string metaChannel, metaDate, clockLabel;
  i18n::Lang metaLang = settings.lang;
  int clockSecond = -1, clockDuration = -1;
  float clockWidth = 0;
  std::string captionVideo, captionInterface;
  // like da conta e o "a seguir" do vídeo aberto (/api/video/<id>/next); nextAt: contagem do próximo automático
  std::string likeState; Video upNext; bool ratePanel = false; int rateSel = 0; uint64_t nextAt = 0; bool endedSent = false; uint64_t nextDeadline = 0; bool nextPending = false;
  uint64_t musicFailAt = 0; int musicFailStreak = 0;
  std::vector<Video> related, shortsQueue, playedBefore; shortsfeed::Feed shortsFeed; bool historyBack = false; NavPage shelfChannel; PlayerShelf shelf; std::string shortTitle; i18n::Lang shortLang = i18n::Lang::EN; std::vector<std::string> shortLines;  // F63: fileira "a seguir" do player (declarados aqui porque o startVideo os usa)
  bool livePaused = false;
  int& quality = settings.quality;
  quality=720;
  bool& nestOut = settings.nest; int& nestOffsetMs = settings.syncMs;
  auto saveSettings = [&]() {
    LOG("settings: gravando settings.txt");
    if (!settings.save(assets)) { toast = tr(K::SaveFailed); toastUntil = SDL_GetTicks() + 4000; }
  };
  std::string nestName = pl.directSpeaker.configured() ? pl.directSpeaker.settings().name : tr(K::Nest);
  bool nestAvailable = pl.directSpeaker.configured(), nestChecked = nestAvailable;
  SpeakerPicker speakerPicker;
  nest::Config speakerChoice = pl.directSpeaker.settings();
  bool nestSkip = false;  // o Nest falhou neste vídeo: segue com o som da TV até trocar de vídeo ou apertar X
  std::string castCode, castWho;  // castWho: quem está conectado pelo Transmitir 
  auto requestAccount = [&](const char* path) {
    Job j{5, path, 0}; j.lang = settings.lang;
    control.add(j); accountBusy = true;
  };
  auto beginLogin = [&]() {
    loginPanel = true; loginError = K::None;
    if (account.state != Account::PENDING && !accountBusy) requestAccount("/api/account/login");
    else if (account.state == Account::PENDING) accountAt = 0;
  };

  SleepState sleep;
  uint64_t shutdownAt = 0; int sleepChoice = 0;
  bool sleepPanel = false;
  const int sleepMinutes[] = {0, 15, 30, 45, 60, 90, 120};
  auto sleepLabel = [&](int choice) -> std::string {
    return choice == 0 ? tr(K::SleepOff) : choice == 7 ? tr(K::SleepEnd) : std::to_string(sleepMinutes[choice]) + " min";
  };
  // O timer é do próprio console: o prazo é contado aqui, no formato que SleepState::parse lê.
  auto requestSleep = [&](const std::string& path) {
    uint64_t at = SDL_GetTicks();
    bool active = sleep.active, end = sleep.end; double seconds = sleep.remaining(at);
    if (path.rfind("/api/sleep/cancel", 0) == 0) { active = false; end = false; seconds = 0; }
    else if (path.rfind("/api/sleep/add", 0) == 0) {
      size_t m = path.find("min="); double add = m == std::string::npos ? 15 : std::atof(path.c_str() + m + 4);
      active = true; end = false; seconds = std::max(0.0, seconds) + add * 60;
    } else if (path.rfind("/api/sleep/set", 0) == 0) {
      active = true; end = path.find("end=1") != std::string::npos;
      size_t m = path.find("min="); seconds = end ? -1 : (m == std::string::npos ? 0 : std::atof(path.c_str() + m + 4) * 60);
    }
    char text[96];
    std::snprintf(text, sizeof(text), "ok\t%s\t%.0f\txbox\t%s", active ? "on" : "off", seconds, end ? "fim_do_video" : "minutos");
    sleep.parse(text, at);
    LOG("timer: %s %.0f s %s (console)", sleep.active ? "on" : "off", sleep.seconds, sleep.end ? "fim_do_video" : "minutos");
  };
#ifndef __XSDK__
  if (const char* t = std::getenv("XT_SLEEP_PATH")) requestSleep(t);  // teste: ex. /api/sleep/set?what=xbox&min=0.05
#endif
  auto applySleep = [&]() {
    requestSleep(sleepChoice == 0 ? "/api/sleep/cancel" : std::string("/api/sleep/set?what=xbox") +
        (sleepChoice == 7 ? "&end=1" : "&min=" + std::to_string(sleepMinutes[sleepChoice])));
  };

  bool otherKeyboard=false;
  Input in; SDL_Gamepad* pad = nullptr;
  textinput::Queue typing;  // teclado físico do quadro: chatpad e teclado USB (fila do XAM) e teclado do PC (SDL); só a busca aplica
  xaminput::Selector xamKeys;  // no PC só a bancada (XT_XAM) o usa
  std::vector<xaminput::Event> xamEvents; xaminput::PadActivity xamPad;
  std::vector<xaminput::Event> remoteMedia; xaminput::Hold remoteHold; bool remoteHeld = false;  // Media Remote (#13): teclas de mídia do quadro; FF e Rew seguram LT/RT
  xamKeys.skip = xaminput::loadSkip(assets);
  xamKeys.before = [&assets](const xaminput::Variant& v) {  // ANTES da 1a chamada: se o console travar dentro dela, o log e o marcador no HD dizem qual foi
    LOG("input: tentando variante %s (XamInputGetKeystrokeEx user 0x%X flags 0x%X)", v.name, (unsigned)v.user, (unsigned)v.flags);
    xaminput::markBefore(assets, v.name);
  };
  xamKeys.after = [&assets](const xaminput::Variant&) { xaminput::markAfter(assets); };
  static_assert(xaminput::UP == Input::UP && xaminput::DOWN == Input::DOWN && xaminput::LEFT == Input::LEFT && xaminput::RIGHT == Input::RIGHT && xaminput::A == Input::A &&
                xaminput::B == Input::B && xaminput::X == Input::X && xaminput::Y == Input::Y && xaminput::START == Input::START && xaminput::BACK == Input::BACK, "mapa do remote");
  bool quit = false; uint64_t frame = 0, runStart = SDL_GetTicks(); int shotFrame = std::getenv("XT_SHOT_FRAME") ? std::atoi(std::getenv("XT_SHOT_FRAME")) : 90;
#ifndef __XSDK__
  if (const char* s = std::getenv("XT_SCREEN")) {
    if (!std::strcmp(s, "search")) { screen = SEARCH; query = "flamengo 0x3 palmeiras"; recent = {"palmeiras 4x1 corinthians", "reações dos corintianos", "flamengo 0x3 palmeiras"}; }
    if (!std::strcmp(s, "rail")) { railFocus = true; }
    if (!std::strcmp(s, "chips")) { zone = 1; }
    if (!std::strcmp(s, "settings")) { screen = SETTINGS; }
  }
  if (const char* text=std::getenv("XT_SEARCH_TEXT")) query=text;
  if (g.win) SDL_StartTextInput(g.win);
#endif
  uint64_t historyAt = 0; std::string historyVideo; bool historyStarted = false;
  auto recordLocal = [&]() {
    // Podcast guarda onde parou no histórico local só sem conta (com conta o YouTube guarda e a Biblioteca não enche de episódios); música não entra
    const bool podcast=musicrules::recordsPodcastLocally(nav.podcast,pl.playingAudio,account.signedIn(),pl.position());
    if(((localRecording && !pl.playingAudio && pl.shownFrames>0) || podcast) && !playing.id.empty() && !pl.live && pl.duration>0) {
      Video v=playing;if(v.title.empty())v.title=pl.title;if(v.channel.empty())v.channel=pl.media.channel;
      localUI.record(v,pl.position(),pl.duration,pl.state==player::ENDED);
    }
  };
  auto recordHistory = [&]() {
    recordLocal();
    if (!account.signedIn() || !consoleAccount->active() || historyVideo.empty() || !historyStarted) return;
    Job j{7, "/api/account/watched?id=" + historyVideo + "&pos=" + std::to_string(pl.position()) + "&progress=1", 0};
    control.add(j);
    seenWant = true; seenReady = SDL_GetTicks() + 5000;  // a conta soube agora: lê o histórico de novo, depois de o YouTube registrar
  };
  // Fila de vídeos comuns (Menu > "Adicionar à fila"): o primeiro da fila vira o "a seguir", à frente do que o YouTube sugere.
  std::string skippedFailed; bool playingFromQueue = false;
  musicrules::SpeedMemory speedMemory;  // a velocidade do vídeo comum que a Música não pode levar embora
  auto adoptQueuedNext = [&](const Video& current) {
    if (nav.videoQueue.empty() || nav.localQueue || nav.musicNow || current.shortForm) return;
    upNext = nav.videoQueue.front().video();
    LOG("fila: a seguir = %s (fila de %zu)", upNext.id.c_str(), nav.videoQueue.size());
  };
  auto startVideo = [&](const Video& v, double t, bool fromRemote, std::string track = {}) {
    const bool stayMini = mini && v.id == playing.id;  // seek do SponsorBlock, troca de qualidade ou de som com o quadro aberto: segue no quadro
    const bool onScreen = screen == PLAYER || stayMini;
    bool localOpening=v.id!=playing.id || !onScreen;
    // Episódio de podcast que já foi começado: continua de onde parou (só ao abrir o episódio, não na busca, no reinício nem em "anterior", que pede t < 0)
    { const double from = musicrules::podcastStart(nav.podcast,nav.musicSession,localOpening,t < 0,t,nav.podcast ? localUI.library.position(v.id) : 0);
      if (from > t && t >= 0) LOG("podcast: retomando %s em %.0f s",v.id.c_str(),from);
      t = from; }
    if (!onScreen) playedBefore.clear();
    if (!historyBack && !nav.localQueue && screen == PLAYER && !playing.id.empty() && v.id != playing.id && !nav.musicNow) {
      if (playedBefore.empty() || playedBefore.back().id != playing.id) playedBefore.push_back(playing);
      if (playedBefore.size() > 20) playedBefore.erase(playedBefore.begin());
    }
    if (v.shortForm && std::none_of(shortsQueue.begin(), shortsQueue.end(), [&](const Video& s) { return s.id == v.id; })) {
      // Fila do ↑ ↓ dos Shorts: os Shorts da lista de onde o Short foi aberto, na ordem dela.
      shortsQueue.clear();
      const Shelf* source = nullptr;
      for (const Shelf* s : {inResults ? &results : (const Shelf*)nullptr, cat >= 0 && cat < (int)cats.size() ? &cats[(size_t)cat] : (const Shelf*)nullptr})
        if (s && !source && std::any_of(s->feed.items.begin(), s->feed.items.end(), [&](const Video& i) { return i.id == v.id; })) source = s;
      if (source) for (const auto& i : source->feed.items) if (i.shortForm) shortsQueue.push_back(i);
      // Aberto de uma página de navegação (busca, aba Shorts do canal, coleções): os Shorts dela.
      if (!source && !nav.pages.empty() && std::any_of(nav.page().items.begin(), nav.page().items.end(), [&](const NavItem& i) { return i.id == v.id; }))
        for (const auto& i : nav.page().items) if (i.shortForm && i.type == "video") shortsQueue.push_back(i.video());
      if (shortsQueue.empty()) shortsQueue.push_back(v);
      LOG("shorts: fila %zu (%s)", shortsQueue.size(), source ? "inicio/busca" : shortsQueue.size() > 1 ? "pagina" : "so este");
      shortsFeed.reset(v.id);  // a fila nasceu aqui: a sequência do YouTube a continua, a partir deste Short
    }
    if(localOpening){recordLocal();localUI.checkpoint=SDL_GetTicks()+30000;}
    ++playerPositionRevision;
    offeredQualities.assign(1);
    qualityKnown=false;
    manualNoticeUntil=0;
    LOG("player: pedido %s inicio=%.3f anterior=%.3f modo=%d remoto=%d",v.id.c_str(),t,pl.position(),settings.videoMode,fromRemote);
    if (v.id != playing.id || !onScreen) {
      sponsors.reset(); sponsorWorker.select(settings.sponsorBlock==sponsorblock::OFF ? "" : v.id);
    }
    if (track.empty()) track=v.id==playing.id ? pl.audioSelection : settings.originalAudio ? "original" : std::string("lang:")+i18n::code(settings.lang);
    if (!fromRemote) phonePlaybackSerial = 0;
    if (historyVideo != v.id) { recordHistory(); historyVideo = v.id; historyStarted = false; historyAt = 0; }
    if (!fromRemote && nav.ownsQueue && !nav.localQueue) {
      nav.ownsQueue = nav.musicSession = nav.musicNow = false;
      navWorker.add({6, "/api/nav/transport?action=clear", ++nav.serial}, true);
    }
    if (v.id != playing.id || !onScreen) {
      extras.select(v.id,i18n::code(settings.lang)); commentsUi.reset();
    }
    if (v.id != playing.id) {
      nestSkip = false; likeState.clear(); upNext = Video{}; related.clear();
      const size_t queuedBefore = nav.videoQueue.size();
      nav.videoQueue.erase(std::remove_if(nav.videoQueue.begin(), nav.videoQueue.end(), [&](const NavItem& q) { return q.id == v.id; }), nav.videoQueue.end());
      playingFromQueue = nav.videoQueue.size() != queuedBefore;  // só o vídeo que veio da fila é pulado se não tocar
      adoptQueuedNext(v);
      if (!nav.localQueue) {
        Job next{5, "/api/video/" + v.id + "/next", 0}; next.lang=settings.lang;
        next.native = !fromRemote && !account.signedIn(); control.add(next, true); nextPending = true;
      } else {
        nextPending = false;
        if (account.signedIn()) {  // fila local: só o estado do joinha (a resposta atualiza `likeState`)
          Job rating{5, "/api/video/" + v.id + "/next", 0}; rating.lang=settings.lang; control.add(rating, true);
        }
      }
    }
    if (v.id != playing.id) ambientLight.reset();
    if (v.id != playing.id) { captions = {}; captionIndex = -1; captionLines.clear(); captionVideo.clear(); captionLoader.cancel(); }
    if (v.id != playing.id) { audioTracks.clear(); trackLabels.clear(); selectedTrackLabel.clear(); playerUI.tracks=false; }
    nextAt = nextDeadline = 0; endedSent = false; ratePanel = sleepPanel = false; livePaused = false;
    playing = v; playerFromRemote = fromRemote;
    if(localOpening)localRecording=!account.signedIn();
    videoTex.ready = false;
    loginPanel = logoutPanel = false; quitPanel = false;
    if (!(nav.musicNow && onScreen)) phonePanel = false;  // a troca automática de faixa da Música não fecha o painel do celular aberto sobre o Tocando agora
    pl.nestOffset = nestOffsetMs / 1000.0;
    if (!onScreen) nav.musicNow = nav.musicSession;
    pl.audioOnly = nav.musicSession && nav.musicNow && !nav.videoMode;
    // Música e podcast tocam na velocidade escolhida (0.4.5 M); o vídeo volta à velocidade que tinha antes da Música (e só aceita os oito degraus dele)
    pl.speed=speedMemory.at(pl.audioOnly,pl.speed.load(),settings.musicSpeed);
    if (pl.audioOnly) pl.loop=false;
    if (pl.requestLanguage != i18n::code(settings.lang)) { pl.halt(); pl.requestLanguage=i18n::code(settings.lang); }
    pl.liveLowLatency = false;  // atraso mínimo fora da 0.4 (engasga ao alcançar o ao vivo no console); a linha 19 volta às Configurações quando acertar
    pl.outputHeight = (int)g.extent.height;
    pl.shortForm = v.shortForm;
    pl.start(v.id, t, v.title, v.dur, quality, nestOut && nestAvailable && !nestSkip, false, settings.videoMode, track, v.members != yt::Membership::None);
    if (pl.speakerMissing) { toast = tr(K::NoSpeaker); toastUntil = SDL_GetTicks() + 3000; }  // a caixa sumiu da configuração: toca na TV e avisa
    if (!onScreen) { backTo = screen; nav.musicNow = nav.musicSession; }
    seekHold.cancel();
    if (!stayMini) { mini = false; screen = PLAYER; playerUI.reset(SDL_GetTicks()); }
  };
  // Miniplayer (clique do analógico esquerdo): o vídeo vai para o quadro do canto, a tela volta a ser a de onde ele abriu; outro clique amplia.
  auto miniMinimize = [&](uint64_t now) {
    mini = true; miniSince = now; playerUI.options = false; playerUI.panel = PlayerUI::NONE;
    seekHold.cancel();  // LT/RT segurado na tela cheia não pode ficar preso no quadro
    screen = backTo == PLAYER ? HOME : backTo;
    LOG("miniplayer: quadro aberto sobre a tela %d (%s, %.1f s)", (int)screen, playing.id.c_str(), pl.position());
  };
  auto miniExpand = [&]() {
    if (!mini) return;
    mini = false; backTo = screen == PLAYER ? HOME : screen; screen = PLAYER; playerUI.reset(SDL_GetTicks());
    LOG("miniplayer: ampliado (%s, %.1f s)", playing.id.c_str(), pl.position());
  };
  auto requestVideo = [&](const Video& v,double t=-1) {
    if (mini && v.id == playing.id && t <= 0) { miniExpand(); return; }  // o vídeo do quadro: amplia, não recomeça
    if(t<0)t=std::isfinite(v.pos) && v.pos>0 && (v.dur<=0 || v.pos<v.dur)?v.pos:0;
    bool localPage=(screen==NAV && !nav.pages.empty() && (nav.page().kind=="local_later" || nav.page().kind=="local_history")) ||
        (screen==HOME && !inResults && (cats[cat].kind=="local_later" || cats[cat].kind=="local_history"));
    double pos=(!account.signedIn() || localPage)?localUI.library.position(v.id):0;
    if(pos>0){localUI.pending=v;if(localUI.pending.title.empty())if(const auto* e=local::Library::find(localUI.library.history,v.id))localUI.pending.title=e->title;localUI.resumeAt=pos;localUI.selected=0;localUI.resume=true;}
    else startVideo(v,t,false);
  };
  if(localUI.corrupt){toast=tr(K::LocalCorrupt);toastUntil=SDL_GetTicks()+7000;LOG("local: unreadable file; original retained until explicit change");}
  auto openQuality = [&]() {
    playerUI.panel=PlayerUI::QUALITY;playerUI.panelSel=offeredQualities.index(settings.videoMode);playerUI.touch(SDL_GetTicks());
    qualityHelpLines=gfx::wrap(g,ui::F_SMALL,tr(K::ManualQualityHelp),648,2);
  };
  auto sponsorSeek = [&](sponsorblock::Action action) {
    bool paused=pl.paused;
    LOG("SponsorBlock: %s %.3f -> %.3f",action.kind==sponsorblock::Action::UNDO ? "undo" : "skip",pl.position(),action.target);
    startVideo(playing,action.target,playerFromRemote); pl.setPaused(paused);
  };
  auto stopVideo = [&]() {
    seekHold.cancel();
    recordHistory(); localRecording=false; historyVideo.clear(); historyStarted = false;
    extras.select("",i18n::code(settings.lang)); commentsUi.reset();
    sponsors.reset(); sponsorWorker.select("");
    if (nav.localQueue) { nav.clearLocalQueue(); nav.musicSession = nav.musicNow = false; }
    if (nav.ownsQueue && pl.state != player::ENDED) {
      nav.ownsQueue = nav.musicSession = nav.musicNow = false; nav.busy = false; nav.cancelQueue = true;
      nav.action(navWorker, "/api/nav/transport?action=stop");
    }
    pl.halt(); pl.stopPrepare();
    if (videoTex.set) { gfx::videoDestroy(g, videoTex); videoTex = {}; }
    ratePanel = sleepPanel = false; playerUI.panel = PlayerUI::NONE; playerUI.options = false; nextAt = 0;
    if (mini) mini = false;  // fechar o quadro deixa a tela de navegação onde está
    else screen = backTo == PLAYER ? HOME : backTo; };
  // Live pausada não continua de onde parou: a janela de algumas lives no YouTube tem só 30 s. Continuar abre de novo perto do ao vivo.
  auto resumeLive = [&]() { livePaused = false; startVideo(playing, 0, playerFromRemote); };

  auto railPage = [&]() {
    if (screen == NAV && !nav.pages.empty()) {
      const auto& root = nav.pages.front();
      return root.music ? 4 : root.kind == "subscriptions" ? 2 : root.kind == "library" ? 3 : root.kind == "search" ? 1 : 0;
    }
    if (screen == PLAYER && nav.musicNow) return 4;  // o trilho aparece no Tocando agora, com a Música marcada
    return screen == SETTINGS ? 6 : screen == SEARCH || inResults ? 1 : 0;
  };
  auto openNav = [&](const std::string& kind, const std::string& id = "", const std::string& q = "", bool music = false, yt::search::Filters filters = {}) {
    if (screen != NAV) { navReturn = screen == SEARCH ? searchBack : screen; navReturnRail = railFocus; nav.pages.clear(); }
    nav.signedIn=account.signedIn();
    nav.open(navWorker, settings.lang, kind, id, q, music, filters);
    nav.refreshLocal(g,settings.lang); screen = NAV; railFocus = false;
  };
  auto openChannelForVideo = [&](const std::string& id) {
    if (screen != NAV) { navReturn = screen; navReturnRail = railFocus; nav.pages.clear(); }
    nav.channelFromVideo(navWorker, settings.lang, id); screen = NAV; railFocus = false;
  };
  // "Ir para o canal" do player: fecha o vídeo e abre o canal; sem o UC... do canal, descobre pelo vídeo
  auto openPlayerChannel = [&](const std::string& channelId, const std::string& videoId) {
    stopVideo();
    if (!channelId.empty()) openNav("channel", channelId); else openChannelForVideo(videoId);
  };
  // Voltar da busca à Home não deve ancorar a última fileira no topo.
  // A volta direta do player à grade continua preservando o cartão escolhido.
  auto homeTop = [&]() {
    zone = 0;
    scroll = 0;
    auto& shelf = cats[cat];
    shelf.sel = 0;
    shelf.feed.layout.gridColumn = shelf.feed.layout.shortColumn = 0;
    shelf.feed.advanceShelf = false;
  };
  auto navBack = [&]() {
    const bool leavingSearch = nav.pages.size() == 1 && nav.page().kind == "search";
    if (!nav.pages.empty()) nav.pages.pop_back();
    if (nav.pages.empty()) {
      screen = navReturn;
      if (screen == SEARCH || screen == PLAYER) screen = HOME;
      railFocus = screen == HOME && navReturnRail;
      if (leavingSearch && screen == HOME && !inResults) homeTop();
    }
    else {screen = NAV;nav.localRevision=0;nav.refreshLocal(g,settings.lang);}
  };
  auto openSearch = [&]() {
    if (screen==NAV && nav.page().kind=="search") searchUI.filters=nav.page().filters;
    searchBack = screen; searchMusic = screen == NAV && nav.page().music;
    screen = SEARCH; searchUI.resetFocus(); railFocus = false;
  };
  auto doSearch = [&](std::string q) {
    if (q.empty()) return;
    query = q; recent.erase(std::remove(recent.begin(), recent.end(), q), recent.end()); recent.insert(recent.begin(), q);
    if (recent.size() > 6) recent.pop_back();
    if (screen == SEARCH) screen = searchBack;
    openNav(searchMusic ? "music_search" : "search", "", q, searchMusic, searchMusic ? yt::search::Filters{} : searchUI.filters);
  };
  auto goHome = [&]() { nav.pages.clear(); nav.musicSession = false; inResults = false; homeTop(); railFocus = false; screen = HOME; };
  uint64_t musicTokenRevision = ~uint64_t(0);
  bool musicAccountActive = false;
  std::string musicAccess;
  auto syncMusicToken = [&]() {
    auto revision = consoleAccount->tokenRevision(); bool active = consoleAccount->active();
    if (revision == musicTokenRevision && active == musicAccountActive) return;
    musicTokenRevision = revision; musicAccountActive = active;
    auto access = active ? consoleAccount->accessToken() : std::string{};
    if (access == musicAccess) return;
    musicAccess = std::move(access); navWorker.setMusicToken(musicAccess);
    nav.busy = false; nav.actionStamp = ++nav.serial; nav.cancelQueue = false;
    if (!nav.pages.empty()) {
      auto page = nav.page(); nav.pages.clear();
      nav.open(navWorker, settings.lang, page.kind, page.id, page.query, page.music, page.filters);
    }
  };
  auto accountPhoto = [&]() {
    if (!account.signedIn() || account.avatar.empty()) return;
    if (thumbs.get(thumbsWorker, avatarKey(g, thumbs, 40, account.avatar), frame)) {
      gfx::rect(g, ui::W-74, 24, 44, 44, {1,1,1,0.20f}, 22);
      artwork(g, thumbs, thumbsWorker, account.avatar, frame, ui::W-72, 26, 40, 40, true, true);
    }
  };
  if (const char* pv = std::getenv("XT_PLAY")) { Video v; v.id = pv; v.shortForm = std::getenv("XT_PLAY_SHORT") != nullptr; requestVideo(v); }
#ifndef __XSDK__
  if (const char* q = std::getenv("XT_QUERY")) doSearch(q);
#endif
#ifndef __XSDK__
  if (const char* kind = std::getenv("XT_NAV")) {
    const char* id = std::getenv("XT_NAV_ID"), *q = std::getenv("XT_NAV_QUERY");
    openNav(kind, id ? id : "", q ? q : "", std::getenv("XT_MUSIC") != nullptr);
  }
#endif
  // autoplay.txt ao lado do .xex ("<id> [segundos]"): abre direto no player, para testar no console sem controle
  if (FILE* f = std::fopen((assets + "autoplay.txt").c_str(), "r")) {
    char id[32] = {0}; double t0 = 0;
    if (std::fscanf(f, "%31s %lf", id, &t0) >= 1) { Video v; v.id = id; LOG("autoplay %s em %.0f s", id, t0); startVideo(v, t0, false); }
    std::fclose(f);
  }

  Screen loggedScreen = HOME;
#ifdef TUBE360_F33_BENCH
  f33::PlaybackProbe f33Playback(assets,SDL_GetTicks());
#endif
#ifdef TUBE360_F40_BENCH
  f40::PlaybackProbe f40Playback(assets,SDL_GetTicks());
#endif
  const char* screenNames[] = {"Home", "Busca", "Player", "Ajustes", "Navegacao"};
#ifndef __XSDK__
  searchbench::Frames searchFrames;
#endif

  pl.stableOn = settings.stableVolume;
  pl.setVolumePercent(settings.volume);  // volume salvo é só da TV; o app nunca manda SET_VOLUME ao Nest na abertura
  PlayerWatch playerWatch;

  phonectl::Core phoneCore(
      [](unsigned char* bytes, size_t size) {
#ifdef __XSDK__
        XeCryptRandom(bytes, (uint32_t)size);
#else
        FILE* f = std::fopen("/dev/urandom", "rb");
        if (!f || std::fread(bytes, 1, size, f) != size) { for (size_t i = 0; i < size; ++i) bytes[i] = (unsigned char)SDL_rand_bits(); }
        if (f) std::fclose(f);
#endif
      },
      [] { return (uint64_t)SDL_GetTicks(); },
      [&settings] { return phonectl::page(settings.lang); });
  phonectl::Net phoneNet;
#ifndef __XSDK__
  if (const char* fixed = std::getenv("XT_REMOTE_CODE")) phoneCore.setCodeForTest(fixed);  // teste de bancada; no console o código é sempre aleatório
#endif
  SDL_Thread* phoneThread = nullptr;
  size_t phonePaired = 0; uint64_t phoneRemoteStateAt = 0; unsigned phoneNoticeSeen = 0, phoneTooManySeen = 0; uint64_t phoneAddressAt = 0;
  bool phoneWasOn = false, phonePanelPrev = false;
  std::deque<phonectl::Event> phoneBacklog;

  UiContext screens{
    // compartilhado
    .g=g,
    .settings=settings,
    .in=in,
    .thumbs=thumbs,
    .thumbsWorker=thumbsWorker,
    .nav=nav,
    .localUI=localUI,
    .account=account,
    .frame=frame,
    .quit=quit,
    .toast=toast,
    .toastUntil=toastUntil,
    .railFocus=railFocus,
    .railSel=railSel,
    .scroll=scroll,
    .sleep=sleep,
    .ambient=ambient,
    .openSearch=openSearch,
    .goHome=goHome,
    .accountPhoto=accountPhoto,
    .openNavFn=openNav,
    .requestVideoFn=[&](const Video& v, double t) { requestVideo(v, t); },
    .pl=pl,
    .control=control,
    .playing=playing,
    .playerFromRemote=playerFromRemote,
    .screen=screen,
    .startVideoFn=startVideo,
    .navWorker=navWorker,
    .railOpen=railOpen,
    .consoleAccount=consoleAccount,
    .stopVideo=stopVideo,
    .openChannelForVideo=openChannelForVideo,
    // Início
    .zone=zone,
    .inResults=inResults,
    .cat=cat,
    .cats=cats,
    .results=results,
    .castWho=castWho,
    .requestFeedFn=requestFeed,
    // Casca: painéis, conta e timer
    .sleepChoice=sleepChoice,
    .accountBusy=accountBusy,
    .accountKnown=accountKnown,
    .accountFailed=accountFailed,
    .logoutPanel=logoutPanel,
    .quitPanel=quitPanel,
    .applySleep=applySleep,
    .beginLogin=beginLogin,
    .sleepLabel=sleepLabel,
    .accountAt=accountAt,
    .phonePanel=phonePanel,
    .phonePlaybackSerial=phonePlaybackSerial,
    .railPage=railPage,
    .shutdownAt=shutdownAt,
    .sleepPanel=sleepPanel,
    .castCode=castCode,
    .phoneStatus=phoneStatus,
    .loginPanel=loginPanel,
    .loginError=loginError,
    .requestAccount=requestAccount,
    .requestSleep=requestSleep,
    // Busca
    .otherKeyboard=otherKeyboard,
    .typing=typing,
    .query=query,
    .searchBack=searchBack,
    .searchMusic=searchMusic,
    .searchUI=searchUI,
    .doSearch=doSearch,
    .navBack=navBack,
    // Configurações
    .sponsorUI=sponsorUI,
    .speakerPicker=speakerPicker,
    .saveSettings=saveSettings,
    .updateUI=updateUI,
    .updater=updater,
    .settingsRow=settingsRow,
    .speakerChoice=speakerChoice,
    .nestAvailable=nestAvailable,
    .nestChecked=nestChecked,
    .nestName=nestName,
    .nestOffsetMs=nestOffsetMs,
    .nestOut=nestOut,
    .nestSkip=nestSkip,
    .loadDisplay=loadDisplay,
    .rebuildCats=rebuildCats,
    // Player
    .offeredQualities=offeredQualities,
    .defaultQualities=defaultQualities,
    .qualityKnown=qualityKnown,
    .overlayTitle=overlayTitle,
    .overlayMeta=overlayMeta,
    .overlayChapter=overlayChapter,
    .tipLabel=tipLabel,
    .tipValue=tipValue,
    .metaChannel=metaChannel,
    .clockSecond=clockSecond,
    .audioTracks=audioTracks,
    .captionIndex=captionIndex,
    .captionInterface=captionInterface,
    .captionVideo=captionVideo,
    .captionLines=captionLines,
    .captionLineWidths=captionLineWidths,
    .captionLoader=captionLoader,
    .captions=captions,
    .captionWidth=captionWidth,
    .clockDuration=clockDuration,
    .clockLabel=clockLabel,
    .clockWidth=clockWidth,
    .commentsUi=commentsUi,
    .extras=extras,
    .lastMode=lastMode,
    .lastOutput=lastOutput,
    .lastQuality=lastQuality,
    .lastSourceFps=lastSourceFps,
    .lastTargetFps=lastTargetFps,
    .likeState=likeState,
    .manualNoticeLines=manualNoticeLines,
    .manualNoticeUntil=manualNoticeUntil,
    .metaDate=metaDate,
    .metaLang=metaLang,
    .nextAt=nextAt,
    .playerUI=playerUI,
    .overlayUntil=playerUI.until,
    .qualityHelpLines=qualityHelpLines,
    .qualityLabel=qualityLabel,
    .resolutionLabel=resolutionLabel,
    .seekLabel=seekLabel,
    .ratePanel=ratePanel,
    .rateSel=rateSel,
    .seekHold=seekHold,
    .seekSecond=seekSecond,
    .selectedAudio=selectedAudio,
    .selectedTrackLabel=selectedTrackLabel,
    .sponsors=sponsors,
    .trackLabels=trackLabels,
    .trackLang=trackLang,
    .upNext=upNext,
    .videoTex=videoTex,
    .nextDeadline=nextDeadline,
    .endedSent=endedSent,
    .livePaused=livePaused,
    .nextPending=nextPending,
    .openPlayerChannel=openPlayerChannel,
    .openQuality=openQuality,
    .resumeLive=resumeLive,
    .sponsorSeek=sponsorSeek,
    .manualNoticeFont=manualNoticeFont,
    .manualNoticeLang=manualNoticeLang,
    .manualNoticeWidth=manualNoticeWidth,

    .related=related,
    .shelf=shelf,
    .shortsQueue=shortsQueue,
    .shortsFeed=shortsFeed,
    .playedBefore=playedBefore,
    .historyBack=historyBack,
    .shelfChannel=shelfChannel,
    .shortTitle=shortTitle,
    .shortLang=shortLang,
    .shortLines=shortLines,

    .remoteCore=phoneCore,
    .remoteNet=phoneNet,

  };
  screens.ambientLight = &ambientLight;
  cardpreview::active = &cardPreview;
  struct PhoneRun { phonectl::Net* net; phonectl::Core* core; } phoneRun{&phoneNet, &phoneCore};
  phoneThread = yt::worker([](void* p) { auto* r = static_cast<PhoneRun*>(p); r->net->run(*r->core); return 0; }, "remote", &phoneRun);
  struct PhoneThreadGuard { phonectl::Net& net; SDL_Thread*& thread; ~PhoneThreadGuard() { net.quit = true; if (thread) SDL_WaitThread(thread, nullptr); thread = nullptr; } } phoneGuard{phoneNet, phoneThread};  // a thread sai mesmo se uma exceção atravessar o run()
  homeReady.startTicks = SDL_GetTicks(); homeReady.fillUntil = homeReady.startTicks + 5000;
  boot_event("begin","app.first-frame","enter render loop; no disk logging each frame after ready");
  aurora::Runner auroraArt(assets, [](const std::string& line) { LOG("aurora-art: %s", line.c_str()); });  // capa no Aurora: fundo, uma vez, sem esperar (docs/AURORA-ART.md)
  GuideWatch guideWatch;
  GuideWatch::Gate quitGate, shutdownGate;
  const auto guideHoldsExit = [] { LOG("guide: aberto; a saida (timer, Sair) espera o Guide fechar, no maximo 5 min"); };
  const auto guideGaveUp = [](uint64_t waitedMs) { LOG("guide: ainda aberto apos %llu s; saindo/desligando mesmo assim", (unsigned long long)(waitedMs / 1000)); };
#ifdef __XSDK__
  // No display do kernel (SD/entrelaçado) o Guide aparece pela troca de endereço da superfície do XAM (patch v10 do xsdk); a notificação XN_SYS_UI
  // ainda não foi vista no console neste modo, então o log "guide:" pode faltar mesmo com o Guide usado.
  if (tube360_display_kernel) LOG("guide: display do kernel; superficie do XAM exibida por troca de endereco, XN_SYS_UI ainda nao confirmado neste modo");
#endif
  while (!guideWatch.exitReady(quitGate, quit, SDL_GetTicks(), guideHoldsExit, guideGaveUp)) {
#ifndef __XSDK__
    searchFrames.tick(screen==SEARCH);
#endif
    uint64_t now = SDL_GetTicks();
    ui::frame((double)SDL_GetTicksNS() / 1e6);
#ifndef __XSDK__
    screens.errorShot={};
#endif
#ifndef __XSDK__
    {  // bancada: XT_TYPE digita pelo teclado do SDL de verdade (eventos na fila do SDL, como o driver de teclado os entrega). \b = Backspace, \n = Enter, \e = Esc;
       // um caractere a cada XT_TYPE_MS (100), depois de XT_TYPE_AFTER ms (1500)
      static const char* script = std::getenv("XT_TYPE");
      static const uint64_t every = std::getenv("XT_TYPE_MS") ? (uint64_t)std::atoi(std::getenv("XT_TYPE_MS")) : 100;
      static size_t typedAt = 0; static uint64_t typeAt = runStart + (std::getenv("XT_TYPE_AFTER") ? (uint64_t)std::atoi(std::getenv("XT_TYPE_AFTER")) : 1500);
      static char text[8];
      if (script && script[typedAt] && now >= typeAt) {
        const unsigned char c = (unsigned char)script[typedAt];
        const SDL_Keycode special = c == '\b' ? SDLK_BACKSPACE : c == '\n' ? SDLK_RETURN : c == 27 ? SDLK_ESCAPE : SDLK_UNKNOWN;
        if (special != SDLK_UNKNOWN) {
          for (bool down : {true, false}) { SDL_Event k{}; k.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP; k.key.key = special; k.key.down = down; SDL_PushEvent(&k); }
          ++typedAt;
        } else {
          size_t n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
          std::memset(text, 0, sizeof text); std::memcpy(text, script + typedAt, std::min(n, std::strlen(script + typedAt)));
          SDL_Event t{}; t.type = SDL_EVENT_TEXT_INPUT; t.text.text = text; SDL_PushEvent(&t);
          typedAt += n;
        }
        typeAt = now + every;
      }
    }
#endif
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
      if (e.type == SDL_EVENT_QUIT) quit = true;
      if (e.type == SDL_EVENT_GAMEPAD_ADDED && !pad) { pad = SDL_OpenGamepad(e.gdevice.which); if (pad) LOG("controle: %s", SDL_GetGamepadName(pad)); }
      if (e.type == SDL_EVENT_GAMEPAD_REMOVED && pad && e.gdevice.which == SDL_GetGamepadID(pad)) { SDL_CloseGamepad(pad); pad = nullptr; }
#ifndef __XSDK__
      if (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP) {
        bool d = e.type == SDL_EVENT_KEY_DOWN; SDL_Keycode k = e.key.key;
        int b = k == SDLK_UP ? Input::UP : k == SDLK_DOWN ? Input::DOWN : k == SDLK_LEFT ? Input::LEFT : k == SDLK_RIGHT ? Input::RIGHT
              : k == SDLK_RETURN ? Input::A : k == SDLK_ESCAPE ? Input::B : k == SDLK_BACKSPACE ? Input::X : k == SDLK_TAB ? Input::Y
              : k == SDLK_Q ? Input::LT : k == SDLK_E ? Input::RT : k == SDLK_PAGEUP ? Input::LB : k == SDLK_PAGEDOWN ? Input::RB : k == SDLK_F10 ? Input::BACK : k == SDLK_F2 ? Input::START
              : k == SDLK_I && screen != SEARCH ? Input::L3 : k == SDLK_O && screen != SEARCH ? Input::R3 : -1;  // I e O do teclado do PC: cliques do analógico (miniplayer); na busca são letras
        if (b >= 0) in.set(b, d, now);
        // Na busca (com o foco no teclado, não no trilho), Enter busca e Backspace apaga com repetição; o A e o X que as mesmas teclas acionam
        // morrem no in.clear() do fim do quadro, porque searchTyping ocupa o lugar de searchInput nesse quadro.
        if (d && screen == SEARCH && !searchUI.filterOpen && !railFocus && (k == SDLK_RETURN || k == SDLK_BACKSPACE))
          typing.push({k == SDLK_RETURN ? textinput::Kind::Submit : textinput::Kind::Backspace, ""});
      }
      if (e.type == SDL_EVENT_TEXT_INPUT && screen == SEARCH && !searchUI.filterOpen) typing.push({textinput::Kind::Insert, e.text.text});
#endif
    }
    if (pad) {
      auto bt = [&](SDL_GamepadButton b) { return SDL_GetGamepadButton(pad, b); };
      float lx = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX) / 32767.f, ly = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY) / 32767.f;
      in.set(Input::UP, bt(SDL_GAMEPAD_BUTTON_DPAD_UP) || ly < -0.6f, now); in.set(Input::DOWN, bt(SDL_GAMEPAD_BUTTON_DPAD_DOWN) || ly > 0.6f, now);
      in.set(Input::LEFT, bt(SDL_GAMEPAD_BUTTON_DPAD_LEFT) || lx < -0.6f, now); in.set(Input::RIGHT, bt(SDL_GAMEPAD_BUTTON_DPAD_RIGHT) || lx > 0.6f, now);
      in.set(Input::A, bt(SDL_GAMEPAD_BUTTON_SOUTH), now); in.set(Input::B, bt(SDL_GAMEPAD_BUTTON_EAST), now);
      in.set(Input::X, bt(SDL_GAMEPAD_BUTTON_WEST), now); in.set(Input::Y, bt(SDL_GAMEPAD_BUTTON_NORTH), now);
      in.set(Input::START, bt(SDL_GAMEPAD_BUTTON_START), now); in.set(Input::BACK, bt(SDL_GAMEPAD_BUTTON_BACK), now);
      in.set(Input::LB, bt(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER), now); in.set(Input::RB, bt(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER), now);
      in.set(Input::L3, bt(SDL_GAMEPAD_BUTTON_LEFT_STICK), now); in.set(Input::R3, bt(SDL_GAMEPAD_BUTTON_RIGHT_STICK), now);
      in.set(Input::LT, SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 12000, now); in.set(Input::RT, SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 12000, now);
    }
    // Entrada do XAM (Frente X): a fila é lida todo quadro por input_xam.hpp, que tenta as variantes de chamada em ordem de probabilidade, prende a que
    // entregar e loga (`input: ...`). Tecla que chega fora da busca é descartada (no fim da cadeia de entrada) e não espera a busca abrir; botão VK_PAD_* que
    // o controle do SDL não explica (Media Remote) dispara o botão do mapa.
    {
      bool padHeld = false;
      // sem controle, LT/RT que sobraram do quadro anterior são o FF/Rew do Media Remote (Hold), não um controle: contá-los faria o próprio remote virar eco
      for (int b = 0; b < Input::N; ++b) if (in.held[b] && (pad || !remoteHeld || (b != Input::LT && b != Input::RT))) padHeld = true;
#ifndef __XSDK__
      // bancada: XT_XAM_PAD = faixas "de-ate" (ms depois do início, separadas por vírgula) em que o SDL "vê" um botão do controle; entra na MESMA conta de controle
      // ocupado do Xbox. XT_XAM_STALL = "ms:duração": um quadro lento (SDL_Delay no fim daquele quadro).
      if (const char* ranges = std::getenv("XT_XAM_PAD")) {
        unsigned long from = 0, to = 0; int used = 0;
        for (const char* r = ranges; std::sscanf(r, "%lu-%lu%n", &from, &to, &used) == 2; r += used + (r[used] == ',' ? 1 : 0))
          if (now >= runStart + from && now <= runStart + to) padHeld = true;
      }
#endif
      xamPad.tick(padHeld, now);
      xamKeys.nowMs = now; xamKeys.padAgeMs = xamPad.ageMs(now);
    }
#ifdef __XSDK__
    {
      const bool padBusy = xamPad.busy(now);
      const uint64_t t0 = SDL_GetPerformanceCounter();
      xamKeys.pump([](const xaminput::Variant& v, uint32_t& user, textinput::Keystroke& out) {
        INPUT_KEYSTROKE k{};
        const uint32_t r = XamInputGetKeystrokeEx(&user, v.flags, &k);
        if (r == 0) out = {k.virtual_key, k.unicode, k.flags, k.user_index, k.hid_code};
        return r;
      }, xamEvents, padBusy);
      xamKeys.addCost((SDL_GetPerformanceCounter() - t0) * 1000000 / SDL_GetPerformanceFrequency());
    }
#else
    {  // bancada: XT_XAM é uma fila do XAM simulada que passa pelo mesmo Selector e pela mesma cadeia de entrada do Xbox (no PC o texto do SDL só
       // entra na busca; a fila do XAM chega em qualquer tela). Teclas "vk:unicode:flags" em hexa; vírgula = no mesmo quadro, espaço = XT_XAM_MS (100)
       // depois; a primeira depois de XT_XAM_AFTER ms (1500). Fila vazia devolve ERROR_EMPTY, como o console. O controle do SDL não existe na bancada: XT_XAM_PAD (de-ate, ms) diz quando ele "mexeu"; fora dessas faixas os
       // VK_PAD_* da fila valem como Media Remote.
      static const char* script = std::getenv("XT_XAM");
      static const uint64_t every = std::getenv("XT_XAM_MS") ? (uint64_t)std::atoi(std::getenv("XT_XAM_MS")) : 100;
      static uint64_t dueAt = runStart + (std::getenv("XT_XAM_AFTER") ? (uint64_t)std::atoi(std::getenv("XT_XAM_AFTER")) : 1500);
      if (script) xamKeys.pump([&](const xaminput::Variant& v, uint32_t& user, textinput::Keystroke& out) -> uint32_t {
        unsigned vk = 0, unicode = 0, flags = 0; int used = 0;
        if (v.id != 'A' || !*script || now < dueAt || std::sscanf(script, "%x:%x:%x%n", &vk, &unicode, &flags, &used) != 3) return xaminput::EMPTY;
        script += used;
        if (*script == ',') ++script; else { while (*script == ' ') ++script; dueAt = now + every; }
        user = 0; out = {(uint16_t)vk, (uint16_t)unicode, (uint16_t)flags};
        return 0;
      }, xamEvents, xamPad.busy(now));
    }
#endif
#ifndef __XSDK__
    if (const char* stall = std::getenv("XT_XAM_STALL")) {  // quadro lento da bancada: o próximo quadro vê o relógio adiantado
      static bool stalled = false; unsigned long at = 0, ms = 0;
      if (!stalled && std::sscanf(stall, "%lu:%lu", &at, &ms) == 2 && now >= runStart + at) { stalled = true; SDL_Delay((Uint32)ms); }
    }
#endif
    for (const xaminput::Event& ev : xamEvents) {
      // In search, typing owns Enter/Backspace/Escape. Elsewhere use the
      // same navigation actions as a controller, including on the side rail.
      if (screen == SEARCH && !searchUI.filterOpen) {
        if (auto key = textinput::fromKeystroke(ev.key)) {
          if (!railFocus || key->kind == textinput::Kind::Insert) typing.push(std::move(*key));
        }
      }
      if (ev.remoteAct) in.fired[ev.button] = true;
      if (ev.media != xaminput::Media::None && remoteMedia.size() < 16) remoteMedia.push_back(ev);
    }
    xamEvents.clear();
    for (const std::string& l : xamKeys.lines) LOG("input: %s", l.c_str());
    xamKeys.lines.clear();
    in.tick(now);
    boot_session_heartbeat();
#ifdef __XSDK__
    guideWatch.sample(now,[]{return xsdk_system_ui_open();},[](bool open){if(open)LOG("guide: aberto (UI do sistema)");else LOG("guide: fechado");});
#endif
    if (shotPath) {
      in.clear();
      static const char* script = std::getenv("XT_KEYS");
      int step = (int)frame - 40;
#ifndef __XSDK__
      static int interval = std::getenv("XT_KEYS_MS") ? std::atoi(std::getenv("XT_KEYS_MS")) : 0;
      static int keyIndex = 0; static uint64_t keyAt = runStart + (uint64_t)std::max(0, interval);
      if (interval > 0) { step = -1; if (now >= keyAt) { step = keyIndex++ * 24; keyAt = now + interval; } }
#endif
      if (script && step >= 0 && step % 24 == 0 && step / 24 <= (int)std::strlen(script)) {
        char k = script[step / 24];
        int b = k == 'U' ? Input::UP : k == 'D' ? Input::DOWN : k == 'L' ? Input::LEFT : k == 'R' ? Input::RIGHT : k == 'A' ? Input::A
              : k == 'B' ? Input::B : k == 'X' ? Input::X : k == 'Y' ? Input::Y : k == 'S' ? Input::START : k == 'V' ? Input::BACK : k == '[' ? Input::LB : k == ']' ? Input::RB : k == 'l' ? Input::LT : k == 'r' ? Input::RT : k == 'm' ? Input::L3 : k == 'c' ? Input::R3 : -1;
        in.set(Input::LT,k=='l',now);in.set(Input::RT,k=='r',now);
        if (b >= 0) in.fired[b] = true;
      }
    }

    updateUI.poll(updater,g,settings.lang);
    updater.tick(screen==HOME || screen==SETTINGS,frame>60 && now-runStart>=3000);

    // ---------------------------------------------------------------- resultados do trabalho em segundo plano
    if (accountBackend != consoleAccount->revision()) {
      accountBackend = consoleAccount->revision();
      accountBusy = false; accountKnown = false; accountAt = 0; account = {}; rebuildCats();
      nav.pages.clear(); nav.queue.clear(); nav.busy = false;
      if (screen == NAV) screen = HOME;
    }
    if (speakerPicker.poll(pl.directSpeaker.finder())) {
      auto choice = pl.directSpeaker.settings();
      speakerChoice = choice;
      nestAvailable = !choice.host.empty(); nestChecked = true;
      nestName = nestAvailable ? choice.name : tr(K::Nest);
      if (speakerPicker.result.state == nest::SearchState::SaveError) { toast=tr(K::SaveFailed); toastUntil=now+4000; }
    }
    syncMusicToken();
    Result r;
    while (thumbsWorker.pop(r)) if (r.kind == 2) thumbs.arrived(std::move(r));
    double sleepLeft = sleep.remaining(now, sleep.end && pl.paused);
    bool sleepWarning = sleep.active && sleepLeft >= 0 && sleepLeft <= 60 && !shutdownAt;
    double gain = sleepWarning ? std::clamp(sleepLeft / 60, 0.0, 1.0) : 1.0;
    pl.sleepGain((float)gain * phoneGain);
    pl.stableTick();
    pl.directSpeaker.fade(gain);
    if (!sleep.active || !sleep.end) endTimerPending = false;
    if (sleep.active && !shutdownAt &&
        ((!sleep.end && sleepLeft <= 0) || (sleep.end && endTimerPending))) {
      LOG("timer: prazo do console venceu, desligando");
      if (screen == PLAYER) stopVideo();
      sleep = {}; shutdownAt = now + 2000; sleepPanel = false;
    }
    while (control.pop(r)) {
      if (r.key == "/api/shorts/sequence") {  // uma leva da sequência de Shorts: entra no fim da fila, sem repetir; quem esperava no último avança
        std::vector<std::string> ids; for (const auto& item : r.feed.items) ids.push_back(item.id);
        const size_t before = shortsQueue.size();
        const bool wasWaiting = shortsFeed.waiting;
        const long added = shortsFeed.arrived(r.stamp, shortsQueue, ids, r.feed.title, r.feed.error == K::None, now, [](const std::string& id) { Video v; v.id = id; v.shortForm = true; return v; });
        if (added < 0) continue;  // de uma fila que já foi trocada
        if (wasWaiting && r.feed.error != K::None && screen == PLAYER && playing.shortForm) { toast = tr(r.feed.error); toastUntil = now + 4000; }  // o ↓ que esperava não morre calado: o círculo sai e diz por quê
        LOG("shorts: leva %zu ids, +%ld novos (fila %zu)%s%s", ids.size(), added, shortsQueue.size(),
            r.feed.error != K::None ? ", falhou" : "", shortsFeed.ended ? ", fim da sequencia" : "");
        const int at = screens.shortsIndex();
        if (added > 0 && shortsFeed.waiting) {
          shortsFeed.waiting = false;
          // Com um painel aberto (comentários lidos depois do ↓) o Short não troca por baixo: o startVideo fecharia o painel.
          if (screen == PLAYER && playing.shortForm && playerUI.panel == PlayerUI::NONE && at >= 0 && (size_t)at + 1 == before) screens.shortsStep(1);
        }
        continue;
      }
      if (r.key.rfind("/api/seen", 0) == 0) {  // uma página do histórico da conta: entra no mapa e pede a seguinte
        seenBusy = false;
        if (r.key.substr(r.key.rfind("&e=") + 3) != std::to_string(seenEpoch)) continue;  // de antes da troca: nem entra no mapa nem puxa a seguinte
        auto lines = net::split(r.feed.title, '\n');
        auto head = lines.empty() ? std::vector<std::string>{} : net::split(lines[0], '\t');
        const bool ok = !(r.accountRoute && r.backend != consoleAccount->revision()) && r.feed.error == K::None && head.size() >= 2 && head[0] == "ok";
        if (ok) for (size_t i = 1; i < lines.size(); ++i) { auto f = net::split(lines[i], '\t'); if (f.size() == 2) localUI.marks.stage(f[0], std::atoi(f[1].c_str())); }
        seenMore = ok && head[1] == "1";
        if (!seenMore) {
          if (ok) localUI.marks.commitAccount(); else localUI.marks.abortAccount();
          LOG("ja vi: %u videos no mapa da conta%s", (unsigned)localUI.marks.account.size(), ok ? "" : ", leitura interrompida");
        }
        continue;
      }
      if (r.accountRoute && r.backend != consoleAccount->revision()) continue;
      if (r.key.rfind("/api/video/", 0) == 0) {
        auto f = net::split(r.feed.title.substr(0, r.feed.title.find('\n')), '\t');
        bool ok = r.feed.error == K::None && !f.empty() && f[0] == "ok";
        std::string id = r.key.substr(11, 11);
        if (id == playing.id && r.key.ends_with("/next")) nextPending = false;
        if (r.key.find("/rate?") != std::string::npos) {
          if (ok && f.size() > 1 && id == playing.id) likeState = f[1];
          toast = tr(!ok ? K::RateFailed : likeState == "LIKE" ? K::Liked : likeState == "DISLIKE" ? K::Disliked : K::RatingRemoved);
          toastUntil = now + 3000;
        } else if (!nav.localQueue && r.feed.direct && id == playing.id && !r.feed.items.empty()) {
          upNext = r.feed.items.front();
          related.clear();
          for (const auto& it : r.feed.items) if (it.id != playing.id && related.size() < 24) related.push_back(it);
          adoptQueuedNext(playing);
        } else if (ok && id == playing.id && f.size() >= 5) {
          if (nav.localQueue) { likeState = f[1]; continue; }
          likeState = f[1];
          upNext = Video{};
          if (f[2].size() == 11) { upNext.id = f[2]; upNext.channel = f[3]; upNext.title = f[4]; related.assign(1, upNext); }
          size_t nl = r.feed.title.find('\n');
          while (nl != std::string::npos && related.size() < 24) {
            size_t end = r.feed.title.find('\n', nl + 1);
            auto row = net::split(r.feed.title.substr(nl + 1, end == std::string::npos ? std::string::npos : end - nl - 1), '\t');
            nl = end;
            if (row.size() < 5 || row[0] != "rel" || row[1].size() != 11 || row[1] == playing.id || row[1] == upNext.id) continue;
            Video v; v.id = row[1]; v.title = row[2]; v.channel = row[3]; v.dur = std::atoi(row[4].c_str());
            if (row.size() > 5) v.members = yt::membershipWire(row[5]);
            v.shortForm = row.size() > 6 && row[6] == "short";
            related.push_back(std::move(v));
          }
          adoptQueuedNext(playing);
          LOG("player: a seguir=%s relacionados=%zu", upNext.id.empty() ? "-" : upNext.id.c_str(), related.size());
        }
      } else if (r.key.rfind("/api/account", 0) == 0) {
        accountBusy = false;
        Account next; bool ok = r.feed.error == K::None && next.parse(r.feed.title);
        if (ok) {
          bool changed = account.signedIn() != next.signedIn();
          account = next; accountKnown = true; accountFailed = false;
          if (changed) {
            rebuildCats(); scroll = 0;
            if (accountKnown && !account.signedIn()) { nav.pages.clear(); nav.queue.clear(); if (screen == NAV) screen = HOME; }
            // Biblioteca aberta antes de a conta responder só tinha as 2 listas locais: com a conta conhecida, carrega a lista inteira.
            else if (screen == NAV && !nav.pages.empty() && nav.page().kind == "library") nav.load(navWorker, settings.lang, true);
          }
          if (account.signedIn()) {
            if (changed && loginPanel) { toast = tr(K::SignedInAs) + account.name; toastUntil = now + 4000; }
            loginPanel = false; loginError = K::None;
          } else if (loginPanel && account.state == Account::SIGNED_OUT) loginError = r.key == "/api/account/login" ? K::AccountError : K::LoginExpired;
          if (r.key == "/api/account/logout") { logoutPanel = false; toast = tr(K::SignedOutToast); toastUntil = now + 3000; }
          accountAt = now + (loginPanel && account.state == Account::PENDING ? 3000 : 60000);
          if (loginPanel && r.key == "/api/account/login" && account.state == Account::PENDING) accountAt = now;
        } else {
          accountFailed = true;
          if (loginPanel) loginError = K::AccountError;
          if (logoutPanel) { toast = tr(K::AccountError); toastUntil = now + 4000; }
          accountAt = now + (loginPanel && account.state == Account::PENDING ? 3000 : 60000);
        }
      }
    }
    // "Já vi" da conta: nunca durante o player (CPU do vídeo) e uma página por pedido; a leitura nova só começa quando o mapa foi pedido (seenWant)
    if (seenBusy && now > seenSince + 60000) seenBusy = false;  // pedido que nunca voltou
    // seenReady: leitura nova só depois dele (vale 2 min depois de cada começo; ver um vídeo o adianta); as páginas da leitura em curso não esperam.
    if (!seenBusy && screen != PLAYER && (seenMore || (seenWant && now >= seenReady)) && account.signedIn() && consoleAccount->active()) {
      const bool begin = !seenMore;
      if (begin) { localUI.marks.beginAccount(); seenWant = false; seenReady = now + 120000; }
      Job j{8, std::string("/api/seen?lang=") + i18n::code(settings.lang) + (begin ? "&first=1" : "") + "&e=" + std::to_string(seenEpoch), 0};
      control.add(j); seenBusy = true; seenSince = now;
    }
    syncMusicToken();
    while (navWorker.pop(r)) {
      if (r.accountRoute && r.backend != consoleAccount->revision()) continue;
      if (r.catalogRoute && (r.catalogBackend != navWorker.musicRevision.load() || r.backend != consoleAccount->revision())) continue;
      if (r.stamp == nav.actionStamp && nav.busy) {
        nav.busy = false;
        bool ok = r.feed.error == K::None && r.feed.title.rfind("ok", 0) == 0;
        if (r.key.rfind("/api/nav/play?", 0) == 0 && ok) {
          NavPage queue; Navigation::parse(r.feed.title, queue);
          if (nav.cancelQueue) {
            nav.musicSession = nav.musicNow = false;
            if (r.catalog) { nav.clearLocalQueue(); nav.cancelQueue = false; }
            else nav.action(navWorker, "/api/nav/transport?action=stop");
          }
          else {
            // Fila nova zera o estado da tela ANTES de abrir a faixa (senão o modo Vídeo velho decodificaria vídeo na tela Música); a
            // continuação da reprodução automática segue no modo em que a pessoa estava.
            const bool continued = nav.continuing, keepVideo = continued && nav.videoMode;
            nav.continuing = false; nav.resetNow(); nav.videoMode = keepVideo;
            nav.queue = std::move(queue.items); nav.nowId.clear(); nav.ownsQueue = true;
            nav.localQueue = r.catalog || r.localAccount; nav.queueIndex = 0;
            if (nav.localQueue && !nav.queue.empty()) {
              for (size_t i = 0; i < nav.queue.size(); ++i) if (nav.queue[i].id == nav.queueStart) nav.queueIndex = i;
              if (continued && nav.queue.size() > 1 && nav.queue[0].id == playing.id) nav.queueIndex = 1;  // a rádio começa na faixa que acabou
              startVideo(nav.queue[nav.queueIndex].video(),0,false);
            }
          }
          nav.lyrics.clear(); nav.lyricsId.clear(); nav.lyricLines.clear(); nav.lyricScroll = 0; nav.clearLyricTrack();
        } else if (r.key.rfind("/api/nav/related?", 0) == 0) {
          NavPage page; Navigation::parse(r.feed.title, page);
          if (r.key == "/api/nav/related?id=" + playing.id + "&lang=" + i18n::code(settings.lang)) { nav.related = std::move(page.items); nav.relatedLoaded = true; nav.relatedSel = nav.relatedTop = 0; nav.queueChanged(); }
        } else if (r.key.rfind("/api/nav/lyrics?", 0) == 0) {
          if (screen == PLAYER && r.key.rfind("/api/nav/lyrics?id=" + playing.id + "&", 0) == 0) {
            auto fields = net::split(r.feed.title.substr(0, r.feed.title.find('\n')), '\t');
            nav.lyrics = fields.size() > 1 ? fields[1] : "";
            nav.lyricLines = nav.lyrics.empty() ? std::vector<std::string>{} : gfx::wrap(g, ui::F_KEY, nav.lyrics, 714, 200); nav.lyricScroll = 0;
            nav.clearLyricTrack();
            if (!nav.lyrics.empty() && lyrics::decode(r.feed.title, nav.lyricTrack)) LOG("letra: %s, %zu versos%s%s", nav.lyricTrack.synced ? "sincronizada" : "sem tempo", nav.lyricTrack.lines.size(), nav.lyricTrack.source.empty() ? "" : ", ", nav.lyricTrack.source.c_str());
            else if (!nav.lyrics.empty()) LOG("letra: texto corrido");
          }
        } else if (r.key.find("action=subscribe") != std::string::npos && ok && !nav.pages.empty()) {
          for (auto& p : nav.pages) if (r.key.find("id=" + p.channelId + "&") != std::string::npos && !p.channelId.empty()) p.subscribed = r.key.find("value=1") != std::string::npos;
        } else if (r.key.find("action=later") != std::string::npos && ok) { toast = tr(K::AddedLater); toastUntil = now + 3500; nav.menu = false; }
        if (r.key == "/api/nav/transport?action=stop") { nav.cancelQueue = false; nav.ownsQueue = false; }
        if (!ok) {
          if (r.key.rfind("/api/nav/play?", 0) == 0) nav.musicSession = nav.musicNow = false;
          if (r.key.rfind("/api/nav/related?", 0) == 0) { nav.relatedLoaded = true; continue; }
          if (nav.continuing && r.key.rfind("/api/nav/play?", 0) == 0) { nav.continuing = false; stopVideo(); continue; }  // a rádio não veio: acaba como acabaria sem a reprodução automática
          if (r.key.rfind("/api/nav/lyrics?", 0) == 0) { nav.lyricsFailed = true; continue; }  // erro de rede: a aba diz que falhou, sem aviso por cima  // sem letra: a aba mostra "Letra indisponível", sem aviso
          auto fields = net::split(r.feed.title.substr(0, r.feed.title.find('\n')), '\t');
          toast = fields.size() > 1 ? fields[1] : tr(K::ActionFailed); toastUntil = now + 4500;
          LOG("navegação ação: falha \"%s\"", toast.c_str());
        }
      } else {
        if (shelfChannel.stamp && r.stamp == shelfChannel.stamp) {
          // "Do canal" da fileira do player: mesma leitura da página de canal, numa página à parte.
          Navigation scratch; scratch.pages.push_back(shelfChannel); scratch.arrived(r, g, settings.lang);
          shelfChannel = scratch.pages.front(); shelfChannel.loading = false;
        } else nav.arrived(r, g, settings.lang);
        if (screen == NAV && !nav.pages.empty() && nav.page().stamp == r.stamp && !nav.page().items.empty() && !nav.page().error.empty()) {
          toast = nav.page().error; toastUntil = now + 4500;
        }
      }
    }
    while (worker.pop(r)) {
      if (r.accountRoute && r.backend != consoleAccount->revision()) continue;
      Shelf* target = inResults && r.stamp == results.stamp ? &results : nullptr;
      for (auto& c : cats) if (r.stamp == c.stamp) target = &c;
      if (!target && r.stamp == instant.stamp && instant.stamp) target = &instant;  // busca instantânea (pedido mais novo; os velhos caem no `continue`)
      if (!target) continue;  // idioma, conta ou busca já mudou
      if (r.offset > 0) {
        auto& feed = target->feed;
        feed.loadingMore = false;
        if (!feed.pendingShelf.empty()) {
          auto card = std::find_if(feed.items.begin(), feed.items.end(), [&](const Video& v){ return v.id == feed.pendingShelf; });
          if (r.feed.error != K::None) {
            toast = pageErrorText(settings.lang); toastUntil = now + 4000;
          } else if (card != feed.items.end() && r.offset == (int)feed.items.size()) {
            int last = int(card - feed.items.begin());
            card->shelfMore = false;
            if (target->sel > last) target->sel += (int)r.feed.items.size();
            else if (target->sel == last && feed.advanceShelf && !r.feed.items.empty() &&
                     !inResults && target == &cats[cat] && zone == 0 && !railFocus) ++target->sel;
            feed.items.insert(card + 1, r.feed.items.begin(), r.feed.items.end());
            feed.more = r.feed.more;
          }
          feed.pendingShelf.clear();
          feed.advanceShelf = false;
        } else if (r.offset == (int)target->feed.items.size()) {
          if (r.feed.error == K::None) {
            target->feed.items.insert(target->feed.items.end(), r.feed.items.begin(), r.feed.items.end());
            target->feed.more = r.localAccount ? r.feed.more : r.feed.items.size() >= 24;
          } else {
            target->feed.more = false; toast = pageErrorText(settings.lang); toastUntil = now + 4000;
          }
        }
      } else {
        if (!r.localAccount) r.feed.more = !r.feed.direct && r.feed.items.size() >= 24;
        else if (r.feed.error != K::None) r.feed.more = false;  // Home da conta que falhou: sem "mais", senão o laço pede de novo a cada quadro (sem rede: milhares de pedidos)
        LOG("feed %s: %u itens%s", target->kind.empty() ? "busca" : target->kind.c_str(), (unsigned)r.feed.items.size(), r.feed.error != K::None ? (std::string(", com erro: ") + i18n::get(i18n::Lang::EN, r.feed.error)).c_str() : "");  // F71; o texto em inglês deixa o teste conferir a causa
        target->failed = r.feed.error != K::None;
        // Home mostrada do disco: a rede troca a lista por trás, sem piscar (mesmas miniaturas por id) e sem tirar o foco do cartão em que o usuário está.
        const bool wasCached = target->feed.cached;
        std::string focusId; ItemGrid keepLayout;
        if (wasCached) { if (target->sel >= 0 && target->sel < (int)target->feed.items.size()) focusId = target->feed.items[(size_t)target->sel].id; keepLayout = std::move(target->feed.layout); }
        if (wasCached && r.feed.error != K::None) { target->feed.layout = std::move(keepLayout); target->feed.loading = false; target->feed.loadingMore = false; toast = tr(r.feed.error); toastUntil = now + 6000; }  // sem rede: a Home guardada continua, com o aviso
        else {
          target->feed = std::move(r.feed);
          target->feed.firstPage = target->feed.items.size();
          if (wasCached) {
            // Só a posição (coluna) sobrevive; as fileiras se refazem do conteúdo novo (a contagem igual não prova formato igual: Shorts, prateleiras).
            target->feed.layout.gridColumn = keepLayout.gridColumn; target->feed.layout.shortColumn = keepLayout.shortColumn;
            bool foundFocus = false;
            for (size_t i = 0; i < target->feed.items.size(); i++) if (target->feed.items[i].id == focusId) { target->sel = (int)i; foundFocus = true; break; }
            // O cartão em foco saiu da lista (a rede devolve outra ordem): o foco cai no mesmo lugar da grade, dentro da lista nova.
            if (!foundFocus) target->sel = std::clamp(target->sel, 0, std::max(0, (int)target->feed.items.size() - 1));  // a rolagem se refaz sozinha a partir do foco (homeDraw)
          }
          // Guarda a Home que acabou de chegar (a primeira página, sem erro), só se mudou: nada de gravar a cada atualização igual.
          if (target == &cats[0] && target->kind == "home" && target->feed.error == K::None && !target->feed.items.empty()) {
            auto raw = serializeHome(target->feed);
            if (!raw.empty() && raw != lastHomeRaw) { lastHomeRaw = raw; diskcache::putHome(raw); }
          }
        }
        if (target->kind == "home" && account.signedIn() && target->feed.error == K::None) seenWant = true;  // a Home já está na tela: agora o "já vi" da conta
      }
    }
    // Home guardada no disco: lida pela thread de cache durante o boot; aqui só entra se o feed da rede ainda não chegou e se é a Home DESTA conta.
    if (!homeCacheTried && diskcache::state().homeReady.load()) {
      homeCacheTried = true;
      const std::string raw = diskcache::takeHome();
      // Também vale quando o pedido já voltou com erro (sem rede a falha é instantânea e chega antes da leitura do disco).
      if (!raw.empty() && !inResults && !cats.empty() && cats[0].kind == "home" && cats[0].feed.items.empty() && (cats[0].feed.loading || cats[0].feed.error != K::None)) {
        Feed cached;
        if (parseHome(raw, cached)) {
          const K failed = cats[0].feed.error;
          cats[0].feed.items = std::move(cached.items); cats[0].feed.title = cached.title; cats[0].feed.more = cached.more && failed == K::None; cats[0].feed.direct = true; cats[0].feed.cached = true;
          cats[0].feed.error = K::None; cats[0].feed.loading = false;
          if (failed != K::None) { toast = tr(failed); toastUntil = SDL_GetTicks() + 6000; }  // Home guardada com o aviso de sem conexão
          lastHomeRaw = raw;
          boot_event("info","home.cache","items=%u loop_ms=%u",(unsigned)cats[0].feed.items.size(),(unsigned)(SDL_GetTicks() - uint32_t(homeReady.startTicks)));
        } else boot_event("info","home.cache","state=ignored; other account, language or damaged file");
      }
    }
    // Preenchimento inicial da Home: o lote custa quase o mesmo com mais miniaturas, então a primeira tela enche em menos quadros.
    // O teto de 4 por quadro acaba quando a Home fica pronta, 5 s depois do primeiro quadro, ou ao sair da Home (feed com erro, miniatura que falha).
    thumbsWorker.busy = pl.state != player::IDLE && pl.state != player::ENDED && pl.state != player::FAILED;
    thumbs.upload(g, frame, (!homeReady.done && screen == HOME && SDL_GetTicks() < homeReady.fillUntil) ? 4 : 2);
    if (!homeReady.done && screen == HOME && !inResults && !cats.empty()) {
      const Shelf& home = cats[0];
      const uint32_t at = SDL_GetTicks() - uint32_t(homeReady.startTicks);
      // Feed da rede, ou o do disco enquanto a rede não responde (o do disco também é uma Home usável).
      if (!homeReady.feedAt && !home.feed.items.empty() && (!home.feed.loading || home.feed.cached)) {
        homeReady.feedAt = at ? at : 1; homeReady.cache = home.feed.cached;
        boot_event("info","home.feed","items=%u loop_ms=%u source=%s",(unsigned)home.feed.items.size(),(unsigned)at,home.feed.cached ? "disk" : "net");
      }
      if (!homeReady.thumbAt && thumbs.uploaded) {
        homeReady.thumbAt = at ? at : 1;
        boot_event("info","home.thumb","first=1 loop_ms=%u",(unsigned)at);
      }
      if (homeReady.feedAt) {
        // Pronta: o feed está na tela e as miniaturas da primeira fileira já têm vaga na GPU (o controle já é lido desde o primeiro quadro).
        const size_t row = std::min<size_t>(home.feed.items.size(), (size_t)ui::columns(settings.cols));
        size_t have = 0; for (size_t i = 0; i < row; i++) if (thumbs.byId.count(home.feed.items[i].id)) have++;
        if (row > 0 && have == row) {
          homeReady.done = true;
          boot_event("info","home.ready","loop_ms=%u feed_ms=%u source=%s thumbs_uploaded=%u batches=%u upload_ms=%.1f upload_max_ms=%.1f frames=%llu",
                     (unsigned)at,(unsigned)homeReady.feedAt,homeReady.cache ? "disk" : "net",(unsigned)thumbs.uploaded,(unsigned)thumbs.batches,thumbs.uploadMs,thumbs.uploadMaxMs,(unsigned long long)frame);
          LOG("home pronta: %u ms depois de entrar no laço (feed %u ms, %s, %u miniaturas em %u lotes, %.1f ms de cópia no thread da UI)",(unsigned)at,(unsigned)homeReady.feedAt,homeReady.cache ? "disco" : "rede",(unsigned)thumbs.uploaded,(unsigned)thumbs.batches,thumbs.uploadMs);
        }
      }
    }

    // ---------------------------------------------------------------- comandos do celular
    std::deque<std::vector<std::string>> cmds;
    bool remoteOnline = false;
    {
      phone.drain(cmds, phoneStatus);
      remoteOnline = phoneStatus.online;
      if (castWho != phoneStatus.who) {
        toast = phoneStatus.who.empty() ? tr(K::PhoneDisconnected) : tr(K::PhoneConnected) + phoneStatus.who;
        toastUntil = now + 5000;
      }
      castCode = phoneStatus.code; castWho = phoneStatus.who;
    }
#ifndef __XSDK__
    // Teste: XT_PHONE_VOLUME=<ms>:<percentual> injeta o comando de volume do celular (o mesmo que o Lounge entrega) uma vez
    if (const char* injected = std::getenv("XT_PHONE_VOLUME")) {
      static bool sent = false; int at = 0, percent = 0;
      if (!sent && std::sscanf(injected, "%d:%d", &at, &percent) == 2 && now - runStart >= (uint64_t)at) { sent = true; cmds.push_back({"volume", std::to_string(percent), "0"}); }
    }
#endif
    bool shutdownCommand = std::any_of(cmds.begin(),cmds.end(),[](const auto& c) { return !c.empty() && c[0] == "desligar"; });
    bool phonePlay = std::any_of(cmds.begin(),cmds.end(),[](const auto& c) { return c.size() >= 2 && c[0] == "play" && !(c.size() > 4 && c[4] == "navigation"); });
    if (shutdownCommand && !shutdownAt) {
      LOG("timer: desligar recebido"); stopVideo();
      shutdownAt = SDL_GetTicks()+2000; sleepPanel = false;
    }
    for (auto& c : cmds) {
      if (c.empty()) continue;
      if (c[0] == "desligar" && !shutdownAt) {
        LOG("timer: desligar recebido"); stopVideo();
        shutdownAt = SDL_GetTicks() + 2000; sleepPanel = false;
      }
      if (shutdownAt) continue;
      if (c[0] == "aviso" && c.size() >= 2) {
        const std::string pre = i18n::get(i18n::Lang::PT, K::PhoneConnected), en = i18n::get(i18n::Lang::EN, K::PhoneConnected);
        if (c[1].rfind(pre, 0) == 0 || c[1].rfind(en, 0) == 0) {
          castWho = c[1].substr(c[1].rfind(pre, 0) == 0 ? pre.size() : en.size()); toast = tr(K::PhoneConnected) + castWho;
        } else if (c[1].find("desconectou") != std::string::npos || c[1].find("disconnected") != std::string::npos) {
          castWho.clear(); toast = tr(K::PhoneDisconnected);
        } else toast = tr(K::PhoneUpdated);
        toastUntil = now + 5000;
        continue;
      }
      if (c[0] == "volume" && c.size() >= 3) {
        double level = std::atof(c[1].c_str())/100;
        if (!std::isfinite(level)) continue;
        level = std::clamp(level,0.0,1.0);
        bool muted = c[2] == "1";
        phoneGain = muted ? 0 : level;
        pl.sleepGain((float)gain * phoneGain);
        pl.directSpeaker.volume(level,muted);
        shelf.volumeShown = (int)std::lround(muted ? 0 : level*100); shelf.volumeSpeaker = false; shelf.volumeUntil = now + 2500;  // o indicador aparece também quando o celular muda o volume (player, Shorts e Tocando agora)
        LOG("cast: volume %.0f, mudo %s", std::atof(c[1].c_str()), c[2].c_str());
        continue;
      }
      bool queueStart = c[0] == "play" && c.size() > 4 && c[4] == "navigation";
      if (queueStart && (nav.cancelQueue || phonePlay || phonePlaybackSerial)) continue;
      if (c[0] == "play" && c.size() >= 2) {
        if (endTimerPending) continue;
        Video v; v.id = c[1]; double t = c.size() > 2 ? std::atof(c[2].c_str()) : 0; v.title = c.size() > 3 ? c[3] : "";
        for (auto& c : cats) for (auto& it : c.feed.items) if (it.id == v.id) v = it;
        for (auto& it : results.feed.items) if (it.id == v.id) v = it;
        if (!queueStart) {
          bool serverQueue = (nav.ownsQueue && !nav.localQueue) || (nav.busy && nav.actionPath.rfind("/api/nav/play?",0) == 0);
          nav.clearLocalQueue(); nav.musicSession = nav.musicNow = false; nav.cancelQueue = true;
          nav.busy = false; nav.actionStamp = ++nav.serial;
          if (serverQueue) navWorker.add({6,"/api/nav/transport?action=clear",++nav.serial},true);
        }
        phonePlaybackSerial = c.size() > 5 && c[4] == "cast" ? std::strtoull(c[5].c_str(), nullptr, 10) : 0;
        startVideo(v, t, true);
        LOG("cast: play %s em %.2f", v.id.c_str(), t);
        if (!queueStart) { toast = tr(K::PhoneRequest); toastUntil = now + 2500; }
      } else if (screen == PLAYER || mini) {
        if (c[0] == "pause") pl.setPaused(true);
        else if (c[0] == "resume") { if (pl.live && pl.paused) resumeLive(); else pl.setPaused(false); }
        else if (c[0] == "stop") stopVideo();
        else if (c[0] == "seek" && c.size() >= 2 && !pl.live && pl.state != player::CONNECTING) startVideo(playing, std::max(0.0, pl.position() + std::atof(c[1].c_str())), playerFromRemote);
        overlayUntil = now + 4000;
      }
    }

    if (screen == PLAYER && nav.musicSession) {
      nav.prepareNow(g, playing, settings.lang);
    }
    searchUI.update(g,query,recent,settings.lang,screen==SEARCH && !searchMusic && !searchUI.filterOpen);
    {  // Busca instantânea: depois de 350 ms sem digitar (e no mínimo 700 ms entre pedidos) pede os resultados do que está escrito; o pedido velho que ainda
       // espera na fila é descartado, o em voo é ignorado quando chega (carimbo velho). A lista fica até a nova chegar: nada pisca. Só vídeos (Música não).
      static std::string seen, asked; static uint64_t changedAt = 0, lastAt = 0;
      const bool on = screen == SEARCH && !searchMusic && !searchUI.filterOpen;
      std::string q = query;
      while (!q.empty() && q.back() == ' ') q.pop_back();
      while (!q.empty() && q.front() == ' ') q.erase(q.begin());
      auto dropQueued = [&]() { SDL_LockMutex(worker.mu); worker.jobs.erase(std::remove_if(worker.jobs.begin(), worker.jobs.end(), [&](const Job& j) { return j.kind == 1 && j.stamp == instant.stamp; }), worker.jobs.end()); SDL_UnlockMutex(worker.mu); };
      if (!on || q.size() < 2) {
        if (instant.stamp && (!instant.feed.items.empty() || instant.feed.loading || !asked.empty())) { dropQueued(); instant.stamp = ++stamp; instant.feed = Feed{}; asked.clear(); }
        seen = q;
      } else {
        if (q != seen) { seen = q; changedAt = now; }
        if (q != asked && now >= changedAt + 350 && now >= lastAt + 700) {
          dropQueued();
          instant.query = q; requestFeed(instant, 1); asked = q; lastAt = now;
          LOG("busca instantanea: t=%llu pedido \"%s\"", (unsigned long long)now, q.c_str());
        }
      }
      searchUI.instantDirect = instant.feed.items.empty() || instant.feed.direct;
    }
    if (screen==NAV && !nav.pages.empty() && nav.page().kind=="search") {
      auto& p=nav.page();
      if (p.filterLabel.empty()) {
        p.filterLabel=SearchUI::summary(p.filters,settings.lang);
        p.filterLines=gfx::wrap(g,ui::F_CHAN,p.filterLabel,ui::W-440,2);
      }
    }
    if((screen==PLAYER||mini) && now>=localUI.checkpoint){recordLocal();localUI.checkpoint=now+30000;}
    auto localRevision=localUI.submitted;
    localUI.tick(toast,toastUntil,now,settings.lang);
    syncLocalCats();  // todo quadro: a aba vazia some assim que a pessoa sai dela (a em foco fica), não só na próxima mudança local
    if(localRevision!=localUI.submitted) for(auto& shelf:cats)if(shelf.kind=="local_later" || shelf.kind=="local_history"){requestFeed(shelf,3);if(!shelf.feed.items.empty())shelf.sel=std::clamp(shelf.sel,0,int(shelf.feed.items.size())-1);else shelf.sel=0;}
    nav.refreshLocal(g,settings.lang);
    // ---------------------------------------------------------------- lógica por tela
    // código de pareamento e quem está conectado pelo Transmitir (o código troca a cada 5 min)
    if (!accountBusy && now >= accountAt) requestAccount("/api/account");
    const i18n::Lang keyboardLang=i18n::keyboardLanguage(settings.lang,otherKeyboard);
    const auto keyboardRows=keyboard::rows(keyboardLang,settings.keyboardLayout);
    const char* keys[] = {keyboardRows[0], keyboardRows[1], keyboardRows[2], keyboardRows[3]};
    bool behindLive = screen == PLAYER && pl.live && (pl.paused || (pl.shownFrames &&
        (pl.liveDebt >= 1.0 || (pl.lastFrameMs && now > pl.lastFrameMs + 1000))));
    extras.poll();
    dearrow::active = settings.dearrow ? &dearrowStore : nullptr;
    if (dearrow::active) dearrowStore.frame(now, (screen==PLAYER || mini) && pl.state==player::PLAYING); else dearrowStore.idle();  // o quadro do miniplayer também é vídeo tocando: o freio continua
    if (sponsorWorker.poll(sponsors,(screen==PLAYER||mini) && pl.state==player::PLAYING && !pl.live && !nav.musicNow,now))
      LOG("SponsorBlock: %u trechos pos=%.3f estado=%d %s",(unsigned)sponsors.segments.size(),pl.position(),(int)pl.state,sponsorWorker.diagnostic.line().c_str());
    if ((screen==PLAYER||mini) && !pl.live && !nav.musicNow && !shutdownAt) {
      auto action=sponsors.update(pl.position(),pl.duration,now,settings.sponsorBlock,pl.state==player::PLAYING && !pl.paused);
      if (action) sponsorSeek(action);
    }
    int optionCount = behindLive ? PlayerUI::COUNT : PlayerUI::EDGE;
    if (playerUI.selected >= optionCount) playerUI.selected = PlayerUI::CHANNEL;
    // entrada: o painel aberto mais por cima captura o controle; sem painel, vale a tela (métodos de ui_*.hpp)
    screens.sleepWarning = sleepWarning;
    screens.pageMenuIntercept();
#ifndef __XSDK__
    if (frame == 2 && settings.phoneRemote && std::getenv("XT_REMOTE_PANEL")) screens.remotePanelOpen = true;  // bancada: abre o painel de pareamento sem teclas
#endif
    phoneNet.enabled = settings.phoneRemote;
    if (settings.phoneRemote && now >= phoneAddressAt) {  // o endereço que o painel mostra também vale como Host; lido aqui, a thread da rede só vê a cópia
      phoneAddressAt = now + 2000;
      in_addr a{}; phoneNet.advertisedIp = ::inet_pton(AF_INET, phonectl::localAddress().c_str(), &a) == 1 ? a.s_addr : 0;
    }
    if (!settings.phoneRemote) {
      if (phoneWasOn) { phoneCore.reset(); phoneBacklog.clear(); phonePaired = 0; phoneNoticeSeen = 0; phoneTooManySeen = 0; phonePanelPrev = false; }  // desligar derruba todas as sessões
      phoneWasOn = false; screens.remotePanelOpen = false;
    } else {
      phoneWasOn = true;
      if (screens.remotePanelOpen != phonePanelPrev) {  // o pareamento só vale com o painel aberto na TV
        if (screens.remotePanelOpen) phoneCore.openPairing(); else phoneCore.closePairing();
        phonePanelPrev = screens.remotePanelOpen;
      }
      if (screens.remotePanelOpen && !phoneCore.pairingOpen()) screens.remotePanelOpen = false;  // a janela fecha sozinha em 5 min
      if (now >= phoneRemoteStateAt) { phoneRemoteStateAt = now + 500; phoneCore.setNowPlaying(dearrow::title(playing.id, playing.title, !nav.musicNow), screen == PLAYER || mini, pl.paused); }  // o mesmo título da TV (DeArrow)
      size_t paired = phoneCore.sessions();
      if (paired != phonePaired) LOG("celular: %u sessao(oes) pareada(s), porta %d", (unsigned)paired, phoneNet.port.load());
      if (paired > phonePaired) { toast = tr(K::RemoteConnected); toastUntil = now + 4000; screens.remotePanelOpen = false; }
      phonePaired = paired;
      if (unsigned many = phoneCore.tooManyNotices(); many != phoneTooManySeen) {  // 10 erros: a janela fechou, o dono abre de novo
        phoneTooManySeen = many; toast = tr(K::RemoteTooMany); toastUntil = now + 8000; LOG("celular: 10 codigos errados, pareamento fechado");
      }
      if (unsigned notices = phoneCore.wrongCodeNotices(); notices != phoneNoticeSeen) { phoneNoticeSeen = notices; screens.remoteNoticeUntil = now + 10000; LOG("celular: codigo errado 5 vezes, codigo novo na TV"); }
      for (auto& e : phoneCore.drain()) if (phoneBacklog.size() < phonectl::kMaxQueue) phoneBacklog.push_back(std::move(e));  // o excedente some
      if (screens.remotePanelOpen) {
        // painel de pareamento: o celular já pareado fecha com Voltar (ou OK); o resto do que chegou é descartado
        for (const auto& e : phoneBacklog) if (e.action == phonectl::Action::Back || e.action == phonectl::Action::Ok) screens.remotePanelOpen = false;
        phoneBacklog.clear();
        if (ctl::hit(in, ctl::Ctx::Panel, ctl::Act::Open) || ctl::hit(in, ctl::Ctx::Panel, ctl::Act::Back)) screens.remotePanelOpen = false;
        in.clear();
      } else if (!phoneBacklog.empty()) {
        // um evento por quadro: o que veio em rajada anda na ordem, cada passo com a tela já atualizada
        const phonectl::Event e = phoneBacklog.front(); phoneBacklog.pop_front();
        const bool modal = phonePanel || loginPanel || logoutPanel || quitPanel || nav.menu || nav.unsubscribe || searchUI.filterOpen || localUI.resume || localUI.clear >= 0 ||
                           speakerPicker.open || sleepPanel || ratePanel || sleepWarning || shutdownAt || updateUI.open || sponsorUI.open ||
                           (screen == PLAYER && playerUI.panel != PlayerUI::NONE) || (screen == PLAYER && nextAt);
        const ctl::Ctx ctx = screen == PLAYER ? (nav.musicNow ? ctl::Ctx::Music : playing.shortForm ? ctl::Ctx::Shorts : ctl::Ctx::Player)
                           : screen == SETTINGS ? ctl::Ctx::Settings : screen == SEARCH ? ctl::Ctx::Search : ctl::Ctx::Home;
        phonectl::Ports ports;
        // mesma condição do A do controle: sem pausa invisível durante a abertura; live pausada volta à borda
        ports.playPause = [&] {
          if ((screen != PLAYER && !mini) || (pl.waiting() && !pl.paused)) return;
          if (pl.live && pl.paused) resumeLive(); else pl.setPaused(!pl.paused);
        };
        ports.volume = [&](int step) { if (screen == PLAYER || mini) screens.adjustVolume(now, step); };  // só onde o controle também muda o volume
        ports.search = [&](const std::string& q) {
          if (modal) return;
          if (screen == PLAYER) stopVideo();
          if (screen != SEARCH) { searchBack = screen; searchMusic = screen == NAV && !nav.pages.empty() && nav.page().music; }
          doSearch(q);
        };
        LOG("celular: acao %d%s ctx %d", (int)e.action, modal ? " (painel aberto)" : "", (int)ctx);
        const bool movesOrCloses = e.action == phonectl::Action::Back || e.action == phonectl::Action::Ok || e.action == phonectl::Action::Up ||
                                   e.action == phonectl::Action::Down || e.action == phonectl::Action::Left || e.action == phonectl::Action::Right;
        if (!modal || movesOrCloses) phonectl::inject(e, in, ctx, ports);
      }
    }
    {  // Media Remote (#13): Play, Pause, Stop, avançar, voltar, próximo, anterior e volume. OK, Back, Title e Info já viraram botão do mapa em input_xam.hpp. Com um painel por cima
       // (a mesma lista do celular) só o botão age; as teclas de mídia esperam. Cada tecla vira o botão do mapa do contexto ou a ação que o app já tem para ela.
      const ctl::Ctx ctx = screen == PLAYER ? (nav.musicNow ? ctl::Ctx::Music : playing.shortForm ? ctl::Ctx::Shorts : ctl::Ctx::Player)
                         : screen == SETTINGS ? ctl::Ctx::Settings : screen == SEARCH ? ctl::Ctx::Search : ctl::Ctx::Home;
      const bool playerPanel = screen == PLAYER && (playerUI.panel != PlayerUI::NONE || nextAt);
      const bool overlay = phonePanel || loginPanel || logoutPanel || quitPanel || nav.menu || nav.unsubscribe || searchUI.filterOpen || localUI.resume || localUI.clear >= 0 ||
                           speakerPicker.open || sleepPanel || ratePanel || sleepWarning || shutdownAt || updateUI.open || sponsorUI.open || screens.remotePanelOpen;
      const bool onPlayer = screen == PLAYER || mini;
      for (const xaminput::Event& ev : remoteMedia) {
        using xaminput::Media;
        const bool seek = ev.media == Media::Forward || ev.media == Media::Rewind;
        if (seek && ev.phase == xaminput::Phase::Up) { remoteHold.release(); continue; }
        if (!ev.mediaAct || overlay || (playerPanel && ev.media != Media::Stop)) continue;
        const char* what = nullptr;
        switch (ev.media) {
          case Media::Play: case Media::Pause:  // as duas alternam, como o Menu (Start), que também não age durante a busca
            if (onPlayer && !seekHold.active && screens.togglePause()) what = "pausa/retoma";
            break;
          case Media::Stop:  // sai do vídeo (no miniplayer, fecha o quadro); com um painel do player (ou o próximo vídeo) por cima é o B, que fecha o painel
            if (playerPanel) { in.fired[Input::B] = true; what = "fecha o painel"; }
            else if (onPlayer) { stopVideo(); what = "sai do video"; }
            break;
          case Media::Forward: case Media::Rewind:  // segura LT/RT: a busca por segurar do player (10 s por aperto, acelera segurando)
            if (ctx == ctl::Ctx::Player) { remoteHold.press(ev.media == Media::Forward ? 1 : -1, now); what = "busca"; }
            break;
          case Media::Next: case Media::Prev: {  // o botão de próximo/anterior do contexto (LB/RB no player, nos Shorts e na Música); sem ele, nada
            const ctl::Btn b = ctl::button(ctx, ev.media == Media::Next ? ctl::Act::NextItem : ctl::Act::PrevItem);
            if (b != ctl::Btn::Count) { in.fired[ctl::inputIndex<Input>(b)] = true; what = "proximo/anterior"; }
            break;
          }
          case Media::VolUp: case Media::VolDown: {  // o volume do app, como o do celular: o botão de volume do contexto (Shorts) ou o passo direto; só no player
            if (!onPlayer) break;
            phonectl::Ports ports; ports.volume = [&](int step) { screens.adjustVolume(now, step); };
            phonectl::Event e; e.action = ev.media == Media::VolUp ? phonectl::Action::VolumeUp : phonectl::Action::VolumeDown;
            phonectl::inject(e, in, ctx, ports); what = "volume";
            break;
          }
          default: break;
        }
        if (what && ev.phase == xaminput::Phase::Down) LOG("remote: tecla %s (vk=0x%04X) -> %s", xaminput::mediaName(ev.media), (unsigned)ev.key.virtualKey, what);
      }
      remoteMedia.clear();
      // FF/Rew: LT/RT segurados enquanto a tecla está apertada. Fora do player (ou com painel por cima) a busca cai; com o controle do SDL ligado ele reescreve LT/RT todo quadro
      int dir = remoteHold.frame(now);
      if (dir && (ctx != ctl::Ctx::Player || overlay || playerPanel)) { remoteHold = {}; dir = 0; }
      if (dir) { in.held[Input::LT] = dir < 0; in.held[Input::RT] = dir > 0; remoteHeld = true; }
      else if (remoteHeld) { remoteHeld = false; if (!pad) in.held[Input::LT] = in.held[Input::RT] = false; }
    }
    if (screens.volumeSaveAt && now >= screens.volumeSaveAt) { screens.volumeSaveAt = 0; saveSettings(); }
    if (!shutdownAt) shutdownGate = {};
    {  // miniplayer: L3 (clique do analógico esquerdo; I no PC) minimiza e amplia, R3 (O no PC) fecha o quadro, Menu pausa na Início e nas páginas
      const bool miniModal = loginPanel || logoutPanel || quitPanel || phonePanel || nav.menu || nav.unsubscribe || searchUI.filterOpen || localUI.resume || localUI.clear >= 0 ||
                             speakerPicker.open || sleepPanel || ratePanel || sleepWarning || shutdownAt || updateUI.open || sponsorUI.open || screens.remotePanelOpen;
      if (mini) {
        if (pl.state == player::ENDED || pl.state == player::FAILED) miniExpand();  // fim e falha têm a tela cheia (próximo vídeo, tentar de novo)
        else if (!miniModal) {
          if (in.hit(Input::L3)) miniExpand();
          else if (in.hit(Input::R3)) { LOG("miniplayer: fechado (%s, %.1f s)", playing.id.c_str(), pl.position()); stopVideo(); }
          else if ((screen == HOME || screen == NAV) && in.hit(Input::START)) pl.setPaused(!pl.paused);
        }
      } else if (screen == PLAYER && in.hit(Input::L3)) {
        const bool open = !nav.musicNow && !nav.musicSession && !nav.localQueue && !playing.shortForm && !playing.id.empty() && !pl.live && !pl.audioOnly &&
                          (pl.state == player::PLAYING || pl.state == player::BUFFERING || pl.state == player::CONNECTING) &&
                          playerUI.panel == PlayerUI::NONE && !ratePanel && !sleepPanel && !sleepWarning && !shutdownAt && !nextAt && !shelf.open && !miniModal;
        if (open) miniMinimize(now);
      }
      screens.miniOn = mini;
    }
    if (shutdownAt) {
      if (now >= shutdownAt && guideWatch.exitReady(shutdownGate, true, now, guideHoldsExit, guideGaveUp)) {
        if (powerDownXbox()) quit = true;
        else { shutdownAt = 0; toast = tr(K::SleepError); toastUntil = now + 6000; }
      }
    } else if (updateUI.input(updater,in,screen==HOME && !phonePanel && !loginPanel && !logoutPanel && !quitPanel && !nav.menu && !localUI.resume && localUI.clear<0 && !sleepPanel && !sleepWarning && !shutdownAt,screen==SETTINGS && !localUI.resume && localUI.clear<0 && !speakerPicker.open && !loginPanel && !logoutPanel)) {
    } else if (sleepWarning) {
      screens.sleepWarningInput();
    } else if (sleepPanel) {
      screens.sleepPanelInput(now);
    } else if (speakerPicker.open && screen != SETTINGS) {
      screens.speakerPickerInput(now);  // aberto pelo painel de som ("Procurar caixas") no player ou na Música
    } else if (ratePanel && (screen != PLAYER || pl.state == player::FAILED)) {
      ratePanel = false;  // o vídeo parou ou falhou com o painel aberto: o A não pode avaliar por trás da grade
    } else if (ratePanel) {
      screens.ratePanelInput(now);
    } else if (screen == PLAYER && playerUI.panel != PlayerUI::NONE) {
      screens.playerPanelInput(now);
    } else if (screen == PLAYER && nextAt) {
      screens.playerNextInput();
    } else if (loginPanel) {
      screens.loginInput(now);
    } else if (logoutPanel) {
      screens.logoutInput();
    } else if (quitPanel) {
      screens.quitInput();
    } else if (phonePanel) {
      screens.phoneInput();
    } else if (searchUI.filterOpen) {
      screens.filtersInput();
    } else if (localUI.resume || localUI.clear>=0) {
      screens.localInput(now);
    } else if (nav.menu) {
      screens.videoMenuInput(now);
    } else if (nav.unsubscribe) {
      screens.unsubscribeInput();
    } else if (screen == NAV && !railFocus && !nav.pages.empty()) {
      screens.navInput(now);
    } else if (screen == SETTINGS) {
      if (auto code = screens.settingsInput(now)) return *code;
    } else if (screen == SEARCH && typing.any()) {
      screens.searchTyping();
    } else if ((screen == HOME || screen == NAV || screen == SEARCH) && railFocus) {
      screens.railInput();
    } else if (screen == HOME) {
      screens.homeInput(now);
    } else if (screen == SEARCH) {
      screens.searchInput(keys);
    } else if (screen == PLAYER && nav.musicNow) {
      screens.musicNowInput(now);
    } else if (screen == PLAYER) {
      screens.playerFailedKeys(now);
      screens.playerInput(now,optionCount);
    }
    typing.clear();  // o que não foi aplicado (fora da busca, painel por cima) se perde: nenhuma tecla do chatpad vira ação por engano
    screens.playerUpdate(now);
    // Vigia do player (marca a sessão para o relatório de erro)
    {
      using Phase = PlayerWatch::Phase;
      PlayerWatch::Sample w; w.now = now; w.inPlayer = screen == PLAYER || mini;  // inclui o Tocando agora: música travada também gera relatório
      w.phase = pl.state == player::CONNECTING ? Phase::Connecting : pl.state == player::BUFFERING ? Phase::Buffering :
                pl.state == player::PLAYING ? Phase::Playing : Phase::Idle;
      w.paused = pl.paused; w.live = pl.live; w.nest = pl.nest || pl.speakerRequested; w.seeking = seekHold.active; w.position = pl.position();
      w.bytes = (uint64_t)SDL_GetAtomicInt(&pl.netBytes); w.frames = pl.framesIn; w.streamEnded = pl.decDone || (pl.playingAudio && pl.audioDone);  // música só com áudio termina por `audioDone`
      if (playerWatch.update(w)) {
        boot_session_player_stuck(playerWatch.stuck);
        LOG("vigia: player %s (estado=%d pos=%.1f bytes=%llu quadros=%llu fim=%d)", playerWatch.stuck ? "parado" : w.inPlayer ? "voltou" : "saiu da tela", (int)pl.state, w.position, (unsigned long long)w.bytes, (unsigned long long)w.frames, (int)w.streamEnded);
      }
    }
    // Live retomada pelo próprio Nest (toque em cima, Google Home) também volta para o ao vivo.
    if (screen == PLAYER && pl.live) { if (pl.paused) livePaused = true; else if (livePaused) resumeLive(); }
    else livePaused = false;
    if ((screen == PLAYER || mini) && account.signedIn() && consoleAccount->active() &&
        (pl.shownFrames > 0 || (pl.playingAudio && pl.firstPts >= 0)) && (!historyStarted || now >= historyAt)) {
      Job j{7, "/api/account/watched?id=" + playing.id + "&pos=" + std::to_string(pl.position()) +
          "&progress=" + (historyStarted ? "1" : "0"), 0};
      control.add(j); historyStarted = true; historyAt = now + 30000;
    }
    if(screen==PLAYER && pl.state==player::ENDED && localUI.library.position(playing.id)>0)recordLocal();
    if (screen==PLAYER && pl.state==player::ENDED && !shutdownAt && audio::repeatAtEnd(pl.loop,pl.live,sleep.active && sleep.end)) {
      LOG("repetir: %s",playing.id.c_str()); startVideo(playing,0,playerFromRemote);
    }
    // Música (0.4.5 M): o que o player precisa saber da fila para trocar de faixa sem pausa, e a troca quando a posição cruza para a seguinte
    pl.crossfade = settings.crossfade; pl.audioQuality = musicrules::effectiveQuality(settings.musicQuality);
    {
      music::Player::Next following;
      size_t to = 0;
      if (screen == PLAYER && nav.localQueue && pl.playingAudio && !nav.podcast && !pl.loop && !(sleep.active && sleep.end) && nav.advance(to) &&
          to != nav.queueIndex && to < nav.queue.size() && nav.queue[to].members == yt::Membership::None && nav.queue[to].duration != 0)
        following = {nav.queue[to].id, true, nav.queueKind != "album"};   // álbum é contínuo: gapless sim, crossfade não
      pl.setNext(following);
      if (screen == PLAYER && nav.localQueue && pl.crossed.load()) {
        size_t next = 0;
        if (nav.advance(next) && !(sleep.active && sleep.end)) {
          nav.queueIndex = next; if (nav.nowZone != MusicNavigation::ZoneQueue) nav.queueSel = (int)next;
          startVideo(nav.queue[next].video(),0,false);  // o player já está na faixa: start() só a adota
        } else pl.endAtJoin();   // a fila ou o timer mudaram entre o aviso e o quadro: termina na emenda, a seguinte não toca
      }
    }
    // Fim natural continua sendo informado mesmo com um cartão aberto.
    if (screen == PLAYER && nav.localQueue && pl.state == player::ENDED) {
      size_t following = 0;
      if (nav.advance(following) && !(sleep.active && sleep.end)) {
        nav.queueIndex = following; if (nav.nowZone != MusicNavigation::ZoneQueue) nav.queueSel = (int)following; startVideo(nav.queue[following].video(),0,false);
      } else if (nav.autoplay && !nav.queue.empty() && !nav.podcast && !(sleep.active && sleep.end)) {
        // Reprodução automática: acabou a fila, segue com a rádio da última faixa (a resposta troca a fila e continua dali)
        if (!nav.continuing) {  // liga já: o pedido sai quando o worker estiver livre (letra ou relacionados podem estar em andamento)
          nav.continuing = true; nav.cancelQueue = false; nav.queueStart.clear(); nav.radioFor = playing.id;
          nav.queueTitle = std::string(tr(K::MusicMixOf)) + " " + playing.title;
        }
      } else { endTimerPending = sleep.active && sleep.end; stopVideo(); }
    }
    // Faixa da fila do Music que falhou (rede cortou, áudio menor que a duração): segue para a próxima em 2 s, como no YouTube Music; 3 seguidas param
    if (screen == PLAYER && nav.localQueue && pl.state == player::FAILED) {
      if (!musicFailAt) musicFailAt = now;
      else if (now - musicFailAt >= 2000 && musicFailStreak < 3) {
        size_t following = 0; musicFailAt = 0;
        if (nav.advance(following) && !(sleep.active && sleep.end)) {
          ++musicFailStreak; LOG("musica: faixa falhou, segue para a proxima (%d seguidas)", musicFailStreak);
          nav.queueIndex = following; if (nav.nowZone != MusicNavigation::ZoneQueue) nav.queueSel = (int)following; startVideo(nav.queue[following].video(),0,false);
        } else musicFailStreak = 3;
      }
    } else {
      musicFailAt = 0;
      if (pl.state == player::PLAYING && pl.position() > 5) musicFailStreak = 0;
    }
    if (nav.continuing && !nav.radioFor.empty() && !nav.busy) {
      nav.action(navWorker,"/api/nav/play?kind=radio&id="+net::urlEncode(nav.radioFor)+"&lang="+i18n::code(settings.lang)); nav.radioFor.clear();
    }
    if (screen == PLAYER && playing.shortForm) screens.shortsFeedTick(now);
    // Fim de um Short emenda no próximo da fila (ou repete o último), sem o "a seguir em 8 s" de vídeo comum
    if (screen == PLAYER && pl.state == player::ENDED && playing.shortForm && !playerFromRemote && !shutdownAt && !nav.localQueue && !(sleep.active && sleep.end)) screens.shortsEnded();
    if (screen == PLAYER && pl.state == player::ENDED && !nextDeadline) nextDeadline = now + 8000;
    if (screen == PLAYER && pl.state == player::ENDED && !shutdownAt && !nav.continuing && (playerFromRemote || !nextPending || now >= nextDeadline)) {
      if (!endedSent) {
        endTimerPending = sleep.active && sleep.end;
        if (endTimerPending) LOG("timer: fim de video, aguardando desligar");
        if (phonePlaybackSerial && playerFromRemote && !endTimerPending) phone.publish({playing.id, pl.position(), pl.duration, 4, phonePlaybackSerial}, playing.id);
        endedSent = true; ratePanel = sleepPanel = false; playerUI.panel = PlayerUI::NONE;
        // Pedido pelo celular: o app do celular escolhe o próximo. Timer "no fim do vídeo": desliga, não emenda.
        if (!playerFromRemote && !upNext.id.empty() && !(sleep.active && sleep.end)) nextAt = now + 8000;
        else stopVideo();
      } else if (nextAt && now >= nextAt) { Video v = upNext; startVideo(v, 0, false); }
    }
    // Vídeo que não toca e não adianta tentar de novo (privado, idade, removido, membros): a fila segue para o próximo, como o YouTube.
    if (screen == PLAYER && pl.state == player::FAILED && !playerFromRemote && !nav.localQueue && !nav.musicNow && !playing.shortForm && !nav.videoQueue.empty() && playingFromQueue &&
        !i18n::playerRetryable(pl.error) && skippedFailed != playing.id) {
      skippedFailed = playing.id;
      Video next = nav.videoQueue.front().video();
      LOG("fila: %s nao toca (%s), pulando para %s", playing.id.c_str(), pl.error.c_str(), next.id.c_str());
      startVideo(next, 0, false);
    }
    if (screen != loggedScreen) {
      LOG("navegacao: %s -> %s", screenNames[loggedScreen], screenNames[screen]);
      loggedScreen = screen;
    }
    in.clear();
    Shelf& cur = inResults ? results : cats[(size_t)cat];
    const Video* focusVid = nullptr;
    if (!cur.feed.items.empty()) { cur.sel = std::clamp(cur.sel, 0, (int)cur.feed.items.size() - 1); focusVid = &cur.feed.items[(size_t)cur.sel]; }

    if (now >= phoneStateAt) {
      int state = (screen != PLAYER && !mini) ? -1 : (pl.state == player::ENDED || pl.state == player::FAILED) ? 4 : pl.paused ? 2 : pl.state == player::PLAYING ? 1 : 3;
      auto speaker = pl.directSpeaker.sample();
      bool speakerVolume = nestOut && pl.directSpeaker.configured() && speaker.volume >= 0;
      phone.publish({(screen == PLAYER || mini) ? playing.id : "", pl.position(), pl.duration, state, phonePlaybackSerial,
                     speakerVolume ? speaker.volume*100 : 100, speakerVolume && speaker.muted, playerPositionRevision});
      phoneStateAt = now + 250;
    }

    {  // Pré-carga do próximo vídeo (preload_next.hpp): nos últimos 30 s de um vídeo comum que toca sem engasgo e que tem "a seguir", resolve o próximo e abre o começo
       // dele; a troca (fim do vídeo, A no cartão, reprodução automática) adota o que já está pronto. Sair do player cancela. Outro "a seguir" reinicia pela chave.
      const bool tail = (screen == PLAYER || mini) && !nav.musicNow && !nav.localQueue && !playing.shortForm && !playerFromRemote && !upNext.id.empty() && upNext.id != playing.id &&
                        pl.state == player::PLAYING && !pl.paused && !pl.live && pl.duration > 45 && pl.duration - pl.position() <= 30 && pl.audioQueuedSec() >= 0.3 &&
                        playback::nextWillPlay(pl.loop, sleep.active, sleep.end, sleep.remaining(now), pl.duration - pl.position());
      if (tail) pl.preloadNext(upNext.id);
      else if (screen != PLAYER && !mini) pl.preload.cancel();
    }
    if (focusVid && screen == HOME) { if (const Thumbs::Slot* s = thumbs.get(thumbsWorker, focusVid->id, frame, cur.feed.direct)) ambientWant = s->avg; }
    ambient = ui::mix(ambient, ambientWant, 0.06f);
    railOpen += ((railFocus ? 1.f : 0.f) - railOpen) * 0.25f;

    // ---------------------------------------------------------------- quadro do vídeo
    thumbs.configure(g, thumbsWorker, ui::columns(settings.cols), screen == PLAYER && nav.musicNow,
                     screen == NAV && !nav.pages.empty() && !nav.page().banner.empty());
    ambientLight.step(now);
    cardPreview.enabled = settings.cardPreview;
    cardPreview.frame(g, now, !mini && screen != PLAYER && pl.state == player::IDLE, i18n::code(settings.lang));
    gfx::begin(g);
    gfx::backdrop(g, ui::W, ui::H, ui::BG);
    if (screen == PLAYER || mini) {
      if (player::Frame* f = pl.take()) {
        if (f->surface) gfx::videoUse(g,videoTex,f->surface,f->pts);
        else {
          if (videoTex.surface || f->w != videoTex.w || f->h != videoTex.h) { if (videoTex.set) gfx::videoDestroy(g, videoTex); gfx::videoCreate(g, videoTex, f->w, f->h); LOG("vídeo %dx%d", f->w, f->h); }
          gfx::videoUpload(g, videoTex, f->yuv.data(), f->yuv.size(), f->pts);
        }
        videoTex.bt709 = f->bt709; videoTex.fullRange = f->fullRange;
        if (settings.ambient && screen == PLAYER && ambientLight.due(now)) {  // 8 pontos por borda, 5 vezes por segundo: nada por pixel
          ambientlight::Planes p; p.w = f->w; p.h = f->h; p.bt709 = f->bt709; p.fullRange = f->fullRange;
          if (f->surface) { p.y = f->surface->data[0]; p.cb = f->surface->data[1]; p.cr = f->surface->data[2]; p.ys = f->surface->stride[0]; p.cs = f->surface->stride[1]; }
          else if (!f->yuv.empty()) { const int cw = (f->w + 1) / 2; p.y = f->yuv.data(); p.cb = p.y + (size_t)f->w * f->h; p.cr = p.cb + (size_t)cw * ((f->h + 1) / 2); p.ys = f->w; p.cs = cw; }
          ambientLight.feed(ambientlight::sample(p), now);
        }
        pl.recycle(f);
      }
    }

    // ---------------------------------------------------------------- desenho
    double t = now / 1000.0;
    // ambiente: brilho grande e suave na cor do vídeo em foco, por cima do fundo e do destaque (assim não há emenda)
    if (screen == SEARCH) screens.glow();

    if (screen == HOME) {
      screens.homeDraw(cur,t,sleepLeft);
    } else if (screen == SEARCH) {
      screens.searchDraw(keys,t);
    }

    if (screen == SETTINGS) screens.settingsDraw();

    if (screen == NAV) { nav.columnsSetting = settings.cols; nav.draw(g, thumbs, thumbsWorker, frame, now, settings.lang, !railFocus, settings.hideShorts); accountPhoto(); }

    if (screen == HOME || screen == SEARCH || screen == SETTINGS || screen == NAV) {
      screens.railDraw(remoteOnline);
    }

    if (screen == PLAYER && nav.musicNow) { screens.musicNowDraw(); screens.railDraw(remoteOnline); }  // o trilho por cima do degradê do fundo
    else if (screen == PLAYER) screens.playerDraw(now,t,optionCount,behindLive,sleepWarning,sleepLeft);

    if (sleep.active && screen == PLAYER && nav.musicNow) {
      screens.musicSleepDraw(sleepLeft);
    }
    if (mini) miniplayerDraw(g, settings.lang, dearrow::title(playing.id, !captions.title.empty() ? captions.title : pl.title.empty() ? playing.title : pl.title, true), pl.position(), pl.duration,
                             pl.paused, pl.waiting(), screen == HOME || screen == NAV, now, miniSince, t, ui::RAIL + (ui::large ? 270.f : 200.f) * railOpen);
    auto storageWarning=storageToast.update(now);
    K storageKey=storageWarning==storage::Full ? K::StorageFull :
                 storageWarning==storage::WriteFailed ? K::StorageWriteFailed : K::StorageUsb;
    screens.overlaysDraw(now,t,sleepWarning,sleepLeft,storageWarning==storage::None ? nullptr : tr(storageKey));
    bool shoot = shotPath && (int)frame == shotFrame;
#ifndef __XSDK__
    if (shotPath && std::getenv("XT_SHOT_MS")) shoot = now - runStart >= (uint64_t)std::atoi(std::getenv("XT_SHOT_MS"));
#endif
    gfx::end(g, shoot ? shotPath : nullptr);
    if (shoot) {
      LOG("captura: frame %llu, tempo %llu ms, tela %d, vídeo %s, posição %.2f", (unsigned long long)frame, (unsigned long long)(now - runStart), (int)screen, playing.id.c_str(), pl.position());
      LOG("captura conta: conectada=%d foto=%d", account.signedIn(), !account.avatar.empty());
      LOG("captura home: itens=%u carregando=%d", cats.empty() ? 0u : (unsigned)cats[0].feed.items.size(), cats.empty() ? 0 : (int)cats[0].feed.loading);  // o teste confere que a Home não ficou vazia
      LOG("captura painel sair: %d", quitPanel);
#ifndef __XSDK__
      if(screen==PLAYER){
        LOG("captura qualidade: modo=%s fixa=%d mascara=%x painel=%d selecao=%d fonte=%d pausa=%d aviso=%d estado=%d erro=%s",playback::modeName(settings.videoMode),playback::manual(settings.videoMode),pl.qualityAvailable.load(),playerUI.panel,playerUI.panelSel,pl.actualHeight.load(),pl.paused.load(),now<manualNoticeUntil,pl.state.load(),pl.state==player::FAILED?pl.error.c_str():"");
        if(playerUI.panel==PlayerUI::QUALITY)for(int i=0;i<offeredQualities.count;++i)LOG("captura opcao qualidade: %s | %s",playback::modeName(offeredQualities.modes[i]),tr(videoModeLabel(offeredQualities.modes[i])));
      }
      if(screens.errorShot.feed)LOG("captura erro Home: %s | %s | %s",tr(screens.errorShot.title),tr(screens.errorShot.help),screens.errorShot.feed->errorDetail.c_str());
#endif
      LOG("captura busca: painel=%d tipo=%d duracao=%d data=%d ordem=%d sugestoes=%u lista=%d selecao=%d recentes=%u",
          searchUI.filterOpen,searchUI.filterOpen ? searchUI.draft.type : searchUI.filters.type,
          searchUI.filterOpen ? searchUI.draft.duration : searchUI.filters.duration,
          searchUI.filterOpen ? searchUI.draft.date : searchUI.filters.date,
          searchUI.filterOpen ? searchUI.draft.order : searchUI.filters.order,
          (unsigned)searchUI.remote.size(),searchUI.listFocus,searchUI.selected,(unsigned)recent.size());
      if (screen == NAV && !nav.pages.empty()) LOG("captura navegação: %s sel=%d canal=%d zona=%d pilha=%u menu=%d prateleira=%d",
          nav.page().kind.c_str(), nav.page().sel, nav.page().channelSel, nav.page().zone, (unsigned)nav.pages.size(), railFocus, nav.page().shelf);
      quit = true;
    }
    frame++;
#ifndef __XSDK__
    { static const int delay = std::getenv("XT_FRAME_DELAY") ? std::atoi(std::getenv("XT_FRAME_DELAY")) : 0; if (delay > 0) SDL_Delay((uint32_t)delay); }  // bancada: modela um quadro mais lento (30 fps = 33)
#endif
#ifdef TUBE360_F33_BENCH
    if (f33Playback.update(pl,now)) quit=true;
#endif
#ifdef TUBE360_F40_BENCH
    if (f40Playback.update(pl,now)) quit=true;
#endif
    if (frame % 600 == 0 && screen == PLAYER) LOG("player: %s pos %.1f quadros %lld perdidos %lld", playing.id.c_str(), pl.position(), (long long)pl.shownFrames, (long long)pl.droppedFrames);
  }
  if (screens.volumeSaveAt) { screens.volumeSaveAt = 0; saveSettings(); }
  recordHistory();
  if(localUI.submitted!=localUI.library.revision)localUI.writer.submit(localUI.library);
  phone.stop();
  phoneNet.quit = true; SDL_WaitThread(phoneThread, nullptr); phoneThread = nullptr;  // join explícito antes do SDL_Quit/boot_close; o PhoneThreadGuard fica de reserva
  captionLoader.stop();
  auroraArt.stop();  // antes do SDL_Quit; uma gravação travada no pendrive não prende a saída
  extras.close();
  pl.halt();
  sponsorWorker.close();
  dearrow::active = nullptr; dearrowStore.close();
  searchUI.worker.close();
  pl.directSpeaker.shutdown();
  SDL_LockMutex(worker.mu); worker.quit = true; SDL_SignalCondition(worker.cv); SDL_UnlockMutex(worker.mu);
  SDL_LockMutex(navWorker.mu); navWorker.quit = true; SDL_SignalCondition(navWorker.cv); SDL_UnlockMutex(navWorker.mu);
  SDL_WaitThread(nt, nullptr);
  SDL_LockMutex(control.mu); control.quit = true; SDL_SignalCondition(control.cv); SDL_UnlockMutex(control.mu);
  SDL_LockMutex(thumbsWorker.mu); thumbsWorker.quit = true; SDL_BroadcastCondition(thumbsWorker.cv); SDL_UnlockMutex(thumbsWorker.mu);
  SDL_WaitThread(wt, nullptr);
  SDL_WaitThread(ct, nullptr);
  for (auto* th : tw) SDL_WaitThread(th, nullptr);
  vkDeviceWaitIdle(g.dev);
  gfx::videoDestroy(g,videoTex);
  LOG("miniaturas: %u bytes GPU, pico de RGBA aguardando upload %u bytes", (unsigned)(thumbs.slots.size() * thumbs.slotBytes + thumbs.bannerBytes), (unsigned)thumbs.peakPending);
  LOG("%s saindo", brandName.c_str());
  boot_event("end","app.exit","normal shutdown frames=%llu run_ms=%llu simulated_frame_delay_ms=%u",(unsigned long long)frame,(unsigned long long)(SDL_GetTicks()-runStart),g.simFrameDelay);
  diskcache::stop();
  localUI.shutdown();  // F61 (#42): o gravador da Biblioteca termina antes de SDL_Quit e da destruição de mutex/condição; antes do boot_close para a última gravação ficar no log
  boot_close();
  SDL_Quit();
  return 0;
}

#ifdef __XSDK__
extern "C" void tube360_storage_write_failed(int error) { storage::writeFailed(error); }
#endif

int main(int argc,char** argv) {
#ifdef __XSDK__
  boot_open("","app");
  xsdk_on_terminate(boot_session_terminated);
  boot_event("info","session.terminate","system termination callback registered; raw kernel marker");
#else
  boot_open(std::getenv("XT_ASSETS")?std::getenv("XT_ASSETS"):"assets/","app");
#endif
  boot_session_version(unsigned(updates::buildId),updates::appVersion);
  boot_event("info","main","C runtime reached main; build=%u version=%s",unsigned(updates::buildId),updates::appVersion);
  boot_app_environment();
  try {
    int result=run(argc,argv);
    if(result==0)boot_session_clean();
    return result;
  }
  catch(const std::exception& error){return startup::fail(K::StartupVideo,error.what());}
}
