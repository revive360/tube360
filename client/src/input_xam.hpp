#pragma once
// Fila de teclas do XAM (chatpad, teclado USB, Media Remote) com autodiagnóstico: nenhuma chamada do XAM é conhecida como a certa no console
// (a 0.4.3 leu só XamInputGetKeystrokeEx(&0xFF, 0xFF) e recebeu zero teclas), então o app tenta as variantes seguras em ordem de probabilidade,
// prende a primeira que devolve tecla e LOGA o que viu. Puro (sem SDL nem xsdk): tests/input compila este arquivo contra uma fila falsa.
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <iterator>
#include <string>
#include <vector>
#include "text_input.hpp"

namespace xaminput {

using textinput::Keystroke;
constexpr uint32_t EMPTY = 0x10D2, NOT_CONNECTED = 0x48F;

// Uma chamada possível: XamInputGetKeystrokeEx (0x198, usuário por ponteiro). O XDK nunca manda o usuário 0xFF ao XAM: troca por XINPUT_FLAG_ANYUSER
// (0x40000000) nas flags (xkelib _xamext.h:254; desmontagem de um jogo de varejo, WWE-AllStars-Recomp docs/research/scripted-input.md:134-146).
// A letra de cada variante é a da build de diagnóstico (DIAG.md). `layer`: 1 = formato de título real (XDK, FSD, ATG, WWE), tentada desde o quadro 1,
// no máximo UMA variante nova por quadro; 2 = sem título conhecido por trás (B, F), só depois de QUIET_MS sem nenhuma tecla.
struct Variant { char id; const char* name; uint32_t user, flags; int layer; };
// Fora da lista, de propósito: o não-Ex 0x193 (nenhum título o usa; o import ficou fora do XEX), flag 0x4 sozinha e 0x40000000 no XamInputGetState (o Xenia
// anota "should trap"), 0xFF/0xFF (provada vazia no console) e 0xFF/0x1 (subconjunto da anterior).
inline constexpr Variant VARIANTS[] = {
    {'A', "A", 0xFF, 0x400000FF, 1},  // exatamente o XInputGetKeystroke(XUSER_INDEX_ANY, XINPUT_FLAG_ANYDEVICE) do XDK (FSD, a cada Update())
    {'E', "E0", 0x00, 0x000000FF, 1}, // usuário 0 explícito, todas as classes, sem a flag de usuário (o jogo WWE drena assim por usuário 0 a 3)
    {'E', "E1", 0x01, 0x000000FF, 1},
    {'E', "E2", 0x02, 0x000000FF, 1},
    {'E', "E3", 0x03, 0x000000FF, 1},
    {'D', "D", 0xFF, 0x40000002, 1},  // qualquer usuário, só teclado/chatpad (o que a amostra ATG usa para texto)
    {'C', "C", 0xFF, 0x40000001, 1},  // qualquer usuário, só controle
    {'B', "B", 0x00, 0x400000FF, 2},  // o mesmo da A com 0 no ponteiro (nunca sai do XDK)
    {'F', "F", 0x00, 0x00000001, 2},  // usuário 0, só controle
};
constexpr size_t NV = std::size(VARIANTS);

enum class Class { Pad, Keyboard, Remote };
constexpr const char* className(Class c) { return c == Class::Pad ? "controle" : c == Class::Keyboard ? "teclado/chatpad" : "remote"; }

// VK_PAD_* (XInput.h; xenia-canary src/xenia/ui/virtual_key.h:318-340 @103257c5aa): o espaço de códigos que o XInputGetKeystroke usa.
constexpr bool isPadVk(uint16_t vk) { return (vk & 0xFF00) == 0x5800; }

// Botões do mapa do app, na MESMA ordem do enum de Input em main.cpp (main.cpp confere com static_assert).
enum Btn { UP, DOWN, LEFT, RIGHT, A, B, X, Y, START, BACK, LB, RB, LT, RT, NONE = -1 };

// Teclas do Media Remote que não são botão do controle. Os códigos vêm do tube360.log anexado à issue #13 (arek0041-debug, 0.4.5 num console com o remote): Play
// e Pause chegam como tecla de teclado (VK_PLAY, VK_PAUSE), o volume como VK_VOLUME_*, os dígitos como 0x30 a 0x39; Stop, avançar, voltar, próximo, anterior,
// Info, Title e Display chegam na faixa 0x58xx dos botões do controle, mas com códigos que nenhum controle manda (por isso valem como remote mesmo com o SDL
// vendo o controle). Todas mandam KEYDOWN, REPEAT (se segurar) e KEYUP.
enum class Media { None, Play, Pause, Stop, Forward, Rewind, Next, Prev, VolUp, VolDown };
inline Media mediaKey(uint16_t vk) {
  switch (vk) {
    case 0x00FA: return Media::Play;     // VK_PLAY
    case 0x0013: return Media::Pause;    // VK_PAUSE
    case 0x5876: return Media::Stop;
    case 0x5878: return Media::Forward;
    case 0x5879: return Media::Rewind;
    case 0x587A: return Media::Next;     // o salto da direita
    case 0x587B: return Media::Prev;     // o salto da esquerda
    case 0x00AF: return Media::VolUp;    // VK_VOLUME_UP
    case 0x00AE: return Media::VolDown;  // VK_VOLUME_DOWN
    default: return Media::None;
  }
}
// Segurar repete só o que é contínuo (volume, busca); Play, Pause, Stop e os saltos agem uma vez por aperto.
constexpr bool repeats(Media m) { return m == Media::Forward || m == Media::Rewind || m == Media::VolUp || m == Media::VolDown; }
constexpr const char* mediaName(Media m) {
  constexpr const char* N[] = {"-", "Play", "Pause", "Stop", "avancar", "voltar", "proximo", "anterior", "volume+", "volume-"};
  return N[(int)m];
}
// Nome da tecla do remote na faixa 0x58xx ("" se o código não é de remote): só para o log; quem não tem ação (Display) também aparece.
inline const char* remoteKeyName(uint16_t vk) {
  switch (vk) {
    case 0x5875: return "Display"; case 0x5876: return "Stop"; case 0x5878: return "avancar"; case 0x5879: return "voltar"; case 0x587A: return "proximo";
    case 0x587B: return "anterior"; case 0x587C: return "Info"; case 0x5887: return "Title";
    default: return "";
  }
}

// Tecla do Media Remote -> botão do app (o remote entra na mesma fila que o controle). OK chega como VK_PAD_START (log da #13, e dois testadores viram o
// Menu abrir em vez de selecionar), então vale A; Back e Title voltam (B); Info abre as opções do contexto (View), que o Back do remote abria antes. Os outros
// botões do controle (Menu, View, gatilhos, analógico) não existem no remote. Só KEYDOWN age, e REPEAT só nos direcionais (como no controle, só eles repetem):
// o OK segurado por meio segundo não seleciona duas vezes.
inline int remoteButton(uint16_t vk) {
  switch (vk) {
    case 0x5810: return UP;     // VK_PAD_DPAD_UP
    case 0x5811: return DOWN;   // VK_PAD_DPAD_DOWN
    case 0x5812: return LEFT;   // VK_PAD_DPAD_LEFT
    case 0x5813: return RIGHT;  // VK_PAD_DPAD_RIGHT
    case 0x5800: return A;      // VK_PAD_A
    case 0x5801: return B;      // VK_PAD_B
    case 0x5802: return X;      // VK_PAD_X
    case 0x5803: return Y;      // VK_PAD_Y
    case 0x5814: return A;      // VK_PAD_START: o OK do remote (log da #13)
    case 0x5815: return B;      // VK_PAD_BACK: o Back do remote (inferido: não está no log, mas dois testadores viram o Back abrir as opções, que é o View)
    case 0x5887: return B;      // Title
    case 0x587C: return BACK;   // Info (View: opções)
    default: return NONE;
  }
}

// Nome só para o log (Windows VK; xenia-canary virtual_key.h): ajuda a ler o que o remote mandou sem ação mapeada.
inline const char* vkName(uint16_t vk) {
  switch (vk) {
    case 0x13: return "VK_PAUSE"; case 0xFA: return "VK_PLAY"; case 0x25: return "VK_LEFT"; case 0x26: return "VK_UP"; case 0x27: return "VK_RIGHT"; case 0x28: return "VK_DOWN";
    case 0x21: return "VK_PRIOR"; case 0x22: return "VK_NEXT"; case 0x24: return "VK_HOME"; case 0x23: return "VK_END"; case 0x2D: return "VK_INSERT";
    case 0xA6: return "VK_BROWSER_BACK"; case 0xAC: return "VK_BROWSER_HOME"; case 0xAD: return "VK_VOLUME_MUTE"; case 0xAE: return "VK_VOLUME_DOWN";
    case 0xAF: return "VK_VOLUME_UP"; case 0xB0: return "VK_MEDIA_NEXT_TRACK"; case 0xB1: return "VK_MEDIA_PREV_TRACK"; case 0xB2: return "VK_MEDIA_STOP";
    case 0xB3: return "VK_MEDIA_PLAY_PAUSE"; case 0xB5: return "VK_LAUNCH_MEDIA_SELECT"; case 0x5816: return "VK_PAD_LTHUMB_PRESS"; case 0x5817: return "VK_PAD_RTHUMB_PRESS";
    case 0x5838: return "VK_PAD_GUIDE?";
    default: return vk >= 0x30 && vk <= 0x39 ? "digito" : vk >= 0x70 && vk <= 0x87 ? "VK_Fn" : "";
  }
}

enum class Phase { Down, Repeat, Up };

struct Event {
  char variant = '?';
  Keystroke key;
  Class cls = Class::Keyboard;
  bool remoteAct = false;  // tecla de remote com botão mapeado: o main dispara `button` (KEYDOWN; REPEAT só nos direcionais)
  int button = NONE;
  Phase phase = Phase::Down;
  Media media = Media::None;  // tecla de mídia (remote ou teclado USB), em qualquer fase; fora do controle
  bool mediaAct = false;      // `media` deve agir agora: KEYDOWN, ou REPEAT de tecla que repete. Soltar só interessa à busca (Hold)
};

// FF e Rew seguram LT/RT (a busca por segurar do player) enquanto a tecla está apertada: o app chama `frame` uma vez por quadro e põe o gatilho segundo a direção
// devolvida (1 avançar, -1 voltar, 0 solto). Aperto e soltura no mesmo quadro (quadro lento) ainda seguram um quadro inteiro, senão o player nunca veria o gatilho.
// Se o KEYUP se perder, solta sozinho depois de FAILSAFE_MS sem aperto nem repetição.
struct Hold {
  static constexpr uint64_t FAILSAFE_MS = 1500;
  int dir = 0; bool seen = false, ending = false; uint64_t lastMs = 0;
  void press(int d, uint64_t nowMs) { if (d != dir) seen = false; dir = d; ending = false; lastMs = nowMs; }
  void release() { ending = dir != 0; }
  int frame(uint64_t nowMs) {
    if (!dir) return 0;
    if ((ending && seen) || nowMs - lastMs > FAILSAFE_MS) { dir = 0; seen = ending = false; return 0; }
    seen = true;
    return dir;
  }
};

constexpr const char* btnName(int b) {
  constexpr const char* N[] = {"cima", "baixo", "esquerda", "direita", "A", "B", "X", "Y", "Menu", "View", "LB", "RB", "LT", "RT"};
  return b >= 0 && b < 14 ? N[b] : "-";
}

// Atividade do controle lido pelo SDL: a fila do XAM repete os botões do controle (VK_PAD_*) um ou mais quadros depois, e só o que o SDL NÃO viu é do
// remote. "Há pouco" vale por tempo (BUSY_MS) E por quadros (BUSY_FRAMES): um quadro lento (abrir vídeo, 450 ms) ou uma fila lida 1 em 3 deixa a tecla
// chegar depois dos 400 ms, mas nunca depois de 3 quadros.
struct PadActivity {
  static constexpr uint64_t BUSY_MS = 400, BUSY_FRAMES = 3;
  uint64_t lastMs = 0, lastFrame = 0, frame = 0; bool any = false;
  void tick(bool held, uint64_t nowMs) { ++frame; if (held) { lastMs = nowMs; lastFrame = frame; any = true; } }
  bool busy(uint64_t nowMs) const { return any && (nowMs - lastMs < BUSY_MS || frame - lastFrame <= BUSY_FRAMES); }
  uint64_t ageMs(uint64_t nowMs) const { return any ? nowMs - lastMs : UINT64_MAX; }
};

// Marcador de variante em curso no HD (`input-probe.txt`) e lista das que já travaram o console (`input-skip.txt`), na pasta `dir`. O marcador existe só durante a
// 1a chamada de cada variante: se a abertura seguinte o encontra, o console travou DENTRO dela; o nome vai para a lista e a variante é pulada daqui em diante
// (apagar `input-skip.txt` para tentar de novo). Escrito uma vez por variante, nunca por quadro.
inline std::vector<std::string> loadSkip(const std::string& dir) {
  std::vector<std::string> names;
  auto readNames = [&](const std::string& path, bool all) {
    std::vector<std::string> r;
    if (FILE* f = std::fopen(path.c_str(), "r")) {
      char n[32];
      while (std::fscanf(f, "%31s", n) == 1) { r.emplace_back(n); if (!all) break; }
      std::fclose(f);
    }
    return r;
  };
  names = readNames(dir + "input-skip.txt", true);
  const std::vector<std::string> stuck = readNames(dir + "input-probe.txt", false);
  if (!stuck.empty()) {
    if (std::find(names.begin(), names.end(), stuck[0]) == names.end()) {
      names.push_back(stuck[0]);
      if (FILE* f = std::fopen((dir + "input-skip.txt").c_str(), "a")) { std::fprintf(f, "%s\n", stuck[0].c_str()); std::fclose(f); }
    }
    std::remove((dir + "input-probe.txt").c_str());
  }
  return names;
}
inline void markBefore(const std::string& dir, const char* name) {
  if (FILE* f = std::fopen((dir + "input-probe.txt").c_str(), "w")) { std::fprintf(f, "%s\n", name); std::fflush(f); std::fclose(f); }
}
inline void markAfter(const std::string& dir) { std::remove((dir + "input-probe.txt").c_str()); }

class Selector {
 public:
  static constexpr uint32_t DEAD_AFTER = 30;       // quadros seguidos com erro de verdade (nem fila vazia, nem sem dispositivo) na escolhida: solta e tenta de novo
  static constexpr uint64_t FAST_FRAMES = 300;     // sem nenhuma tecla ainda: lê as já testadas todo quadro nos primeiros 5 s; depois, a cada 3º quadro
  static constexpr uint64_t SUMMARY_EVERY = 3600;  // quadros entre resumos no log
  static constexpr uint64_t QUIET_MS = 20000;      // sem tecla em nenhuma variante por tanto tempo: a camada 2 (B, F) entra
  static constexpr size_t MAX_FIRST = 24, MAX_PADLOG = 40;
  int chosen = -1;                                 // índice em VARIANTS; -1 = ainda procurando
  uint16_t remoteBit = 0;                          // bit REMOTE das flags da tecla; 0 = desconhecido (nenhuma fonte pública traz o valor), então não vale
  std::vector<std::string> lines;                  // linhas novas do log (sem o prefixo "input: "); quem loga as consome
  uint64_t frames = 0, calls = 0, keys = 0, costTotalUs = 0, costMaxUs = 0;
  uint64_t nowMs = 0;                              // relógio do quadro: quem chama põe ANTES do pump
  uint64_t padAgeMs = UINT64_MAX;                  // ms desde o último botão do controle visto pelo SDL (só para o log)
  std::vector<std::string> skip;                   // nomes de variantes que travaram a abertura anterior (marcador): nunca são chamadas
  // Antes da 1a chamada de cada variante e logo depois que ela volta. O app grava a linha no log (com flush) e um marcador no HD: se o console travar
  // dentro da chamada, a última linha do log e o marcador dizem qual foi; a abertura seguinte pula essa variante. Só a 1a chamada: o HD não é escrito por quadro.
  std::function<void(const Variant&)> before, after;

  void addCost(uint64_t us) { costTotalUs += us; costMaxUs = std::max(costMaxUs, us); }

  // Um quadro. `pull(variant, user, out)` chama o XAM e devolve o código dele (0 = entregou uma tecla; `user` entra com o da variante e volta
  // com o do XAM). `padBusy`: o controle lido pelo SDL mexeu há pouco (PadActivity::busy). Cada chamada TIRA uma tecla da fila do XAM: variantes diferentes
  // nunca devolvem a mesma tecla duas vezes, então não há tecla duplicada; o que uma variante "de reserva" tira é processado igual (nada se perde).
  // No máximo UMA variante nunca chamada entra por quadro; a escolhida é lida todo quadro.
  template <class Pull>
  void pump(Pull&& pull, std::vector<Event>& out, bool padBusy, int budget = 32) {
    if (frames == 0) start();
    ++frames; freshUsed_ = false;
    if (chosen < 0) {
      const bool scan = frames <= FAST_FRAMES || frames % 3 == 0 || padBusy;
      for (size_t i = 0; i < NV && chosen < 0; ++i) {
        if (!open(i) || (!tried_[i] && freshUsed_)) continue;
        if (!tried_[i] || scan) drain(i, pull, out, padBusy, budget);
        if (got_[i]) choose(i, firstKey_[i]);
      }
    } else {
      drain((size_t)chosen, pull, out, padBusy, budget);
      // Reserva: uma outra variante da camada 1 por quadro, em rodízio. Ela pode ser a única que enxerga o remote (a escolhida pode ver só o chatpad).
      for (size_t step = 0; step < NV; ++step) {
        rr_ = (rr_ + 1) % NV;
        if ((int)rr_ == chosen || VARIANTS[rr_].layer != 1 || skipped_[rr_]) continue;
        drain(rr_, pull, out, padBusy, budget);
        break;
      }
      if (hardRun_ >= DEAD_AFTER) {
        note("variante %s parou de responder (erro 0x%X por %u quadros): procurando de novo", VARIANTS[chosen].name, (unsigned)hardCode_, (unsigned)hardRun_);
        chosen = -1; hardRun_ = 0;
      }
    }
    if (frames == SUMMARY_EVERY / 6 || frames % SUMMARY_EVERY == 0) summary();
  }

 private:
  uint32_t lastRet_[NV] = {}; bool seen_[NV] = {}; unsigned changes_[NV] = {}; unsigned delivered_[NV] = {}; bool got_[NV] = {}, tried_[NV] = {}, skipped_[NV] = {};
  bool alsoSaid_[NV] = {}; Keystroke firstKey_[NV];
  uint32_t hardCode_ = 0, hardRun_ = 0; size_t rr_ = 0;
  uint64_t lastKeyMs_ = 0; bool freshUsed_ = false, layer2Said_ = false;
  std::vector<std::array<uint32_t, 4>> first_; std::vector<uint16_t> unknown_, down_; size_t padLogged_ = 0;

  template <class... A> void note(const char* fmt, A... a) {
    char buf[512]; std::snprintf(buf, sizeof buf, fmt, a...); lines.emplace_back(buf);
  }

  void start() {
    lastKeyMs_ = nowMs;
    std::string l1, l2;
    for (const Variant& v : VARIANTS) { std::string& l = v.layer == 1 ? l1 : l2; if (!l.empty()) l += ' '; l += v.name; }
    note("ligado: camada 1 na ordem %s (uma variante nova por quadro); camada 2 (%s) so depois de %llu s sem nenhuma tecla; a escolhida e lida todo quadro", l1.c_str(), l2.c_str(),
         (unsigned long long)(QUIET_MS / 1000));
    for (const std::string& n : skip)
      for (size_t i = 0; i < NV; ++i)
        if (n == VARIANTS[i].name && !skipped_[i]) { skipped_[i] = true; note("variante %s pulada (travou na abertura anterior)", VARIANTS[i].name); }
  }

  bool open(size_t i) {
    if (skipped_[i]) return false;
    if (VARIANTS[i].layer == 1 || tried_[i]) return true;
    if (nowMs - lastKeyMs_ < QUIET_MS) return false;
    if (!layer2Said_) { layer2Said_ = true; note("camada 2 aberta: %llu s sem nenhuma tecla, entram as variantes sem titulo conhecido por tras", (unsigned long long)(QUIET_MS / 1000)); }
    return true;
  }

  void choose(size_t i, const Keystroke& k) {
    chosen = (int)i; hardRun_ = 0;
    const Variant& v = VARIANTS[i];
    note("variante %s escolhida (XamInputGetKeystrokeEx user 0x%X flags 0x%X) pela 1a tecla: vk=0x%04X unicode=0x%04X flags=0x%04X", v.name,
         (unsigned)v.user, (unsigned)v.flags, (unsigned)k.virtualKey, (unsigned)k.unicode, (unsigned)k.flags);
  }

  template <class Pull>
  void drain(size_t i, Pull& pull, std::vector<Event>& out, bool padBusy, int budget) {
    const Variant& v = VARIANTS[i];
    got_[i] = false;
    for (int n = 0; n < budget; ++n) {
      uint32_t user = v.user; Keystroke k;
      const bool fresh = !tried_[i];
      if (fresh) { tried_[i] = true; freshUsed_ = true; if (before) before(v); }
      ++calls;
      const uint32_t r = pull(v, user, k);
      if (fresh && after) after(v);
      if (r != 0) {
        if (!seen_[i] || (r != lastRet_[i] && changes_[i] < 6)) {
          note("variante %s retorno 0x%X%s", v.name, (unsigned)r, r == EMPTY ? " (fila vazia)" : r == NOT_CONNECTED ? " (sem dispositivo)" : " (o XAM recusou o argumento)");
          ++changes_[i];
        }
        seen_[i] = true; lastRet_[i] = r;
        if ((int)i == chosen) { if (r == EMPTY || r == NOT_CONNECTED) hardRun_ = 0; else { hardCode_ = r; ++hardRun_; } }
        return;
      }
      if (!seen_[i]) { seen_[i] = true; lastRet_[i] = 0; }
      if ((int)i == chosen) hardRun_ = 0;
      k.user = (uint8_t)user;
      ++keys; ++delivered_[i]; lastKeyMs_ = nowMs; if (!got_[i]) firstKey_[i] = k;
      got_[i] = true;
      if (chosen >= 0 && (int)i != chosen && !alsoSaid_[i]) { alsoSaid_[i] = true; note("variante %s (reserva) tambem entrega tecla: vk=0x%04X flags=0x%04X", v.name, (unsigned)k.virtualKey, (unsigned)k.flags); }
      out.push_back(classify(v, k, padBusy));
    }
  }

  Event classify(const Variant& v, const Keystroke& k, bool padBusy) {
    Event e; e.variant = v.id; e.key = k;
    const bool pad = isPadVk(k.virtualKey), up = k.flags & textinput::KEYUP;
    // KEYUP sem KEYDOWN nesta sessão é a soltura de um botão apertado antes do app abrir (o A que o abriu): é do controle, nunca do remote.
    const bool seenDown = std::find(down_.begin(), down_.end(), k.virtualKey) != down_.end();
    const bool orphanUp = pad && up && !seenDown;
    if (pad && !up && !seenDown && down_.size() < 64) down_.push_back(k.virtualKey);
    const bool remoteFlag = remoteBit && (k.flags & remoteBit);
    const bool remoteOnly = *remoteKeyName(k.virtualKey) != 0;  // 0x58xx que nenhum controle manda: não é eco do controle, mesmo com o SDL vendo botão
    const bool repeat = k.flags & 0x0004;
    // O remote chega na mesma fila que o controle, com os mesmos VK_PAD_*. Sem o valor do bit REMOTE (nenhuma fonte pública), o que o distingue é o
    // controle lido pelo SDL não ter mexido há pouco: botão que a fila entrega e o SDL não viu é do remote (ou de um controle que o SDL não enxerga,
    // e aí também vale como entrada).
    if (remoteFlag || remoteOnly || (pad && !padBusy && !orphanUp)) e.cls = Class::Remote;
    else e.cls = pad ? Class::Pad : Class::Keyboard;
    e.phase = up ? Phase::Up : repeat ? Phase::Repeat : Phase::Down;
    if (e.cls != Class::Pad && !up) {
      if (e.cls == Class::Remote) e.button = remoteButton(k.virtualKey);
      else switch (k.virtualKey) {
        case 0x25: e.button = LEFT; break;
        case 0x26: e.button = UP; break;
        case 0x27: e.button = RIGHT; break;
        case 0x28: e.button = DOWN; break;
        case textinput::VK_RETURN: e.button = A; break;
        case textinput::VK_BACK:
        case textinput::VK_ESCAPE: e.button = B; break;
      }
      e.remoteAct = e.button != NONE && (!repeat || e.button <= RIGHT);
    }
    if (e.cls != Class::Pad) {
      e.media = mediaKey(k.virtualKey);
      e.mediaAct = e.media != Media::None && (e.phase == Phase::Down || (e.phase == Phase::Repeat && repeats(e.media)));
    }
    char extra[24] = "";
    if (k.flags & ~(uint16_t)0x0007) std::snprintf(extra, sizeof extra, " extras=0x%04X", (unsigned)(k.flags & ~(uint16_t)0x0007));
    // A 1a tecla de cada combinação classe/usuário/hid/flags: o remote só se distingue do controle e do chatpad por esses campos, então por classe não basta.
    const std::array<uint32_t, 4> tup = {(uint32_t)e.cls, k.user, k.hid, (uint32_t)(k.flags & ~(uint16_t)0x0007)};
    if (first_.size() < MAX_FIRST && std::find(first_.begin(), first_.end(), tup) == first_.end()) {
      first_.push_back(tup);
      note("primeira tecla de %s (variante %s): vk=0x%04X unicode=0x%04X flags=0x%04X%s user=0x%X hid=0x%02X", className(e.cls), v.name, (unsigned)k.virtualKey,
           (unsigned)k.unicode, (unsigned)k.flags, extra, (unsigned)k.user, (unsigned)k.hid);
    }
    // As 40 primeiras VK_PAD_*: com o controle ocupado e há quantos ms o SDL viu botão, o remote se separa do eco do controle mesmo sem o bit REMOTE.
    if (pad && padLogged_ < MAX_PADLOG) {
      ++padLogged_;
      note("pad vk=0x%04X flags=0x%04X classe=%s controle_ocupado=%d sdl_ha_ms=%lld acao=%s (variante %s)", (unsigned)k.virtualKey, (unsigned)k.flags, className(e.cls), padBusy ? 1 : 0,
           padAgeMs == UINT64_MAX ? -1LL : (long long)padAgeMs, e.remoteAct ? btnName(e.button) : "-", v.name);
      if (remoteOnly) lines.back() += std::string(" = ") + remoteKeyName(k.virtualKey);
    }
    // vk que o app não entende: um por código, para o teste final dizer o que o remote mandou. Texto digitado nunca entra (unicode imprimível).
    const bool text = textinput::printable(k.unicode) || k.virtualKey == textinput::VK_BACK || k.virtualKey == textinput::VK_RETURN ||
                      k.virtualKey == textinput::VK_ESCAPE || k.virtualKey == textinput::VK_SPACE;
    if (!text && !pad && (k.virtualKey < 0x25 || k.virtualKey > 0x28) && std::find(unknown_.begin(), unknown_.end(), k.virtualKey) == unknown_.end() && unknown_.size() < 64) {
      unknown_.push_back(k.virtualKey);
      note("vk desconhecido 0x%04X (flags 0x%04X%s user 0x%X hid 0x%02X, variante %s, classe %s)", (unsigned)k.virtualKey, (unsigned)k.flags, extra,
           (unsigned)k.user, (unsigned)k.hid, v.name, className(e.cls));
      if (*vkName(k.virtualKey)) lines.back() += std::string(" = ") + vkName(k.virtualKey);
    }
    return e;
  }

  void summary() {
    note("resumo %llu quadros: %llu chamadas (%.1f por quadro), %llu teclas, escolhida %s, custo medio %.0f us e maximo %llu us por quadro",
         (unsigned long long)frames, (unsigned long long)calls, frames ? (double)calls / (double)frames : 0.0, (unsigned long long)keys, chosen >= 0 ? VARIANTS[chosen].name : "-",
         frames ? (double)costTotalUs / (double)frames : 0.0, (unsigned long long)costMaxUs);
    std::string s;
    for (size_t i = 0; i < NV; ++i) {
      char b[48];
      if (skipped_[i]) std::snprintf(b, sizeof b, "%s%s=pulada", i ? " " : "", VARIANTS[i].name);
      else if (!tried_[i]) std::snprintf(b, sizeof b, "%s%s=nao_tentada", i ? " " : "", VARIANTS[i].name);
      else std::snprintf(b, sizeof b, "%s%s=%u(0x%X)", i ? " " : "", VARIANTS[i].name, delivered_[i], (unsigned)lastRet_[i]);
      s += b;
    }
    note("resumo por variante, teclas(ultimo retorno): %s", s.c_str());
  }
};

}  // namespace xaminput
