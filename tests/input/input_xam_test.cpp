// Fila de teclas do XAM autodiagnosticada (Frente X, rodada 0.4.5): camadas e rodízio (no máximo UMA variante nova por quadro), marcador antes da chamada,
// variante pulada depois de uma trava, classes de tecla, controle ocupado por tempo E por quadros, mapa do Media Remote e as linhas de log.
// Contra uma fila FALSA (o XAM real só roda no console): g++ -std=c++20 -Iclient/src tests/input/input_xam_test.cpp
#include <sys/stat.h>
#include <unistd.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
#include "input_xam.hpp"

int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FALHOU: %s (linha %d)\n", #c, __LINE__); ++fails; } } while (0)

using namespace xaminput;
using textinput::Keystroke;

// Uma fila do XAM que as variantes em `sees` (nomes entre barras, "|A|C|") enxergam; as outras devolvem `others`. UMA fila só, que qualquer variante esvazia (como o XAM de verdade).
struct Fake {
  std::deque<Keystroke> q;
  std::string sees;
  uint32_t others = EMPTY;
  std::string refuse; uint32_t refuseCode = 0;   // variantes (nomes entre barras) que recusam o argumento
  std::string hang;                              // variante cuja chamada "trava" (lança): o console nunca volta dela
  int calls = 0; std::string order; std::map<std::string, int> per;
  std::vector<std::string>* events = nullptr;    // sequência before/call/after, quando o teste quer
  uint32_t operator()(const Variant& v, uint32_t& user, Keystroke& out) {
    const std::string tag = std::string("|") + v.name + "|";
    ++calls; order += std::string(order.empty() ? "" : " ") + v.name; ++per[v.name];
    if (events) events->push_back(std::string("call ") + v.name);
    if (hang.find(tag) != std::string::npos) throw std::runtime_error("travou");
    if (refuse.find(tag) != std::string::npos) return refuseCode;
    if (sees.find(tag) == std::string::npos) return others;
    if (q.empty()) return EMPTY;
    out = q.front(); q.pop_front(); user = v.user == 0xFF ? 0 : v.user;
    return 0;
  }
};
static Keystroke key(uint16_t vk, uint16_t unicode = 0, uint16_t flags = 1, uint8_t user = 0, uint8_t hid = 0) { return Keystroke{vk, unicode, flags, user, hid}; }
static std::string all(const Selector& s) { std::string r; for (auto& l : s.lines) r += l + "\n"; return r; }
static bool has(const std::string& hay, const char* needle) { return hay.find(needle) != std::string::npos; }
static size_t count(const std::string& hay, const std::string& needle) { size_t n = 0, p = 0; while ((p = hay.find(needle, p)) != std::string::npos) { ++n; p += needle.size(); } return n; }

// a mesma conta do app (main.cpp): PadActivity.tick antes do pump, busy() no pump; `heldA` = o SDL viu o A; `fireA` conta o A que o SDL dispara
struct App {
  PadActivity pad; Selector s; std::vector<Event> ev; int firedA = 0; std::string log;
  void frame(Fake& f, uint64_t now, bool heldA) {
    if (heldA) ++firedA;
    pad.tick(heldA, now);
    s.nowMs = now; s.padAgeMs = pad.ageMs(now);
    s.pump(f, ev, pad.busy(now));
    for (auto& e : ev) if (e.remoteAct && e.button == A) ++firedA;
    ev.clear(); for (auto& l : s.lines) log += l + "\n"; s.lines.clear();
  }
};

int main() {
  // a lista de variantes: a do XDK primeiro; sem a I (não-Ex 0x193) nem a G; E com usuários 0 a 3; B e F na camada 2; nenhuma flag que trava
  CHECK(NV == 9 && VARIANTS[0].id == 'A' && VARIANTS[0].user == 0xFF && VARIANTS[0].flags == 0x400000FF && VARIANTS[0].layer == 1);
  std::string names; int layer2 = 0;
  for (const Variant& v : VARIANTS) {
    names += std::string(v.name) + " "; layer2 += v.layer == 2;
    CHECK(v.id != 'I' && v.id != 'G');
    CHECK(v.flags != 0x4 && v.flags != 0x40000000 && v.flags != 0x04000000);  // nunca a flag 0x4 sozinha nem 0x40000000 sozinha
    CHECK(!(v.user == 0xFF && v.flags == 0xFF));                              // 0xFF/0xFF (a da 0.4.3) deu fila vazia no console
    CHECK(v.flags & 0xFF);                                                    // sempre alguma classe de dispositivo
    CHECK(v.layer == 1 || v.id == 'B' || v.id == 'F');                         // só B e F ficam na camada 2
  }
  CHECK(names == "A E0 E1 E2 E3 D C B F " && layer2 == 2);
  for (int u = 0; u < 4; ++u) CHECK(VARIANTS[1 + u].id == 'E' && VARIANTS[1 + u].user == (uint32_t)u && VARIANTS[1 + u].flags == 0xFF);

  {  // Real USB keyboard VKs from the living-room console, including repeats and releases.
    Fake f; f.sees = "|A|";
    f.q = {key(0x28,0),key(0x27,0),key(0x27,0,5),key(0x27,0,2),
           key(0x0d,13),key(0x0d,13,5),key(0x1b,0),key(0x08,8),key(0x41,'a')};
    Selector s; std::vector<Event> ev;
    s.pump(f,ev,false);
    const int expected[] = {DOWN,RIGHT,RIGHT,NONE,A,NONE,B,B,NONE};
    CHECK(ev.size()==9);
    for (size_t i=0; i<ev.size() && i<9; ++i) {
      CHECK(ev[i].cls==Class::Keyboard);
      CHECK((ev[i].remoteAct ? ev[i].button : NONE)==expected[i]);
    }
  }
  {  // só a A responde: escolhida no 1º quadro, tecla entregue uma vez
    Fake f; f.sees = "|A|"; f.q = {key(0x41, 'a'), key(0x41, 'a', 2)};
    Selector s; std::vector<Event> ev;
    s.pump(f, ev, false);
    CHECK(s.chosen == 0 && ev.size() == 2 && ev[0].variant == 'A' && ev[0].cls == Class::Keyboard);
    CHECK(has(all(s), "variante A escolhida (XamInputGetKeystrokeEx user 0xFF flags 0x400000FF) pela 1a tecla: vk=0x0041 unicode=0x0061 flags=0x0001"));
    CHECK(has(all(s), "primeira tecla de teclado/chatpad (variante A)"));
    CHECK(has(all(s), "ligado: camada 1 na ordem A E0 E1 E2 E3 D C (uma variante nova por quadro); camada 2 (B F) so depois de 20 s"));
    ev.clear(); s.lines.clear();
    f.q = {key(0x41, 'b')}; s.pump(f, ev, false);
    CHECK(ev.size() == 1 && s.chosen == 0 && !has(all(s), "escolhida"));          // presa: não escolhe de novo
  }
  {  // só a C (7ª): UMA variante nova por quadro, na ordem; só no 7º quadro a C é chamada, entrega e fica presa
    Fake f; f.sees = "|C|"; f.q = {key(0x41, 'z')};
    Selector s; std::vector<Event> ev; std::map<std::string, int> firstFrame;
    for (int i = 1; i <= 7; ++i) { Fake before = f; (void)before; const auto seen = f.per; s.pump(f, ev, false);
      int fresh = 0; for (auto& [n, c] : f.per) if (!seen.count(n)) { ++fresh; firstFrame[n] = i; }
      CHECK(fresh <= 1); }
    CHECK(s.chosen == 6 && VARIANTS[6].id == 'C' && ev.size() == 1 && ev[0].variant == 'C');
    CHECK(firstFrame["A"] == 1 && firstFrame["E0"] == 2 && firstFrame["E3"] == 5 && firstFrame["D"] == 6 && firstFrame["C"] == 7);
    CHECK(!f.per.count("B") && !f.per.count("F"));                                // a camada 2 não entra
    CHECK(has(all(s), "variante C escolhida") && has(all(s), "variante A retorno 0x10D2 (fila vazia)"));
  }
  {  // a ordem importa: se A e C enxergam a mesma fila, A leva
    Fake f; f.sees = "|A|C|"; f.q = {key(0x41, 'x')};
    Selector s; std::vector<Event> ev; s.pump(f, ev, false);
    CHECK(s.chosen == 0 && ev.size() == 1);
  }
  {  // nenhuma responde: a camada 1 inteira em 7 quadros; B e F só depois de 20 s sem tecla, uma por quadro; nada é escolhido; retorno logado uma vez por mudança
    Fake f; f.sees = ""; f.others = 0x48F;
    Selector s; std::vector<Event> ev; uint64_t t = 1000;
    for (int i = 0; i < 7; ++i) { s.nowMs = t; s.pump(f, ev, false); t += 16; }
    CHECK(f.order == "A A E0 A E0 E1 A E0 E1 E2 A E0 E1 E2 E3 A E0 E1 E2 E3 D A E0 E1 E2 E3 D C");  // dentro da janela rápida, as testadas são lidas todo quadro
    for (int i = 0; i < 800; ++i) { s.nowMs = t; s.pump(f, ev, false); t += 16; }  // ~13 s
    CHECK(!f.per.count("B") && !f.per.count("F") && s.chosen == -1 && ev.empty());
    CHECK(count(all(s), "variante A retorno 0x48F (sem dispositivo)") == 1);
    t = 1000 + 20000 - 1; s.nowMs = t; s.pump(f, ev, false);
    CHECK(!f.per.count("B"));                                                      // 19,999 s: ainda não
    t += 2; f.order.clear();
    s.nowMs = t; s.pump(f, ev, false);
    CHECK(f.per.count("B") && !f.per.count("F") && has(all(s), "camada 2 aberta: 20 s sem nenhuma tecla"));
    t += 16; s.nowMs = t; s.pump(f, ev, false);
    CHECK(f.per.count("F") && f.per["B"] >= 1 && s.chosen == -1);
    // a tecla que chega no B (camada 2) é achada: o B fica preso
    f.sees = "|B|"; f.q = {key(0x41, 'q')};
    for (int i = 0; i < 4 && ev.empty(); ++i) { t += 16; s.nowMs = t; s.pump(f, ev, false); }
    CHECK(s.chosen == 7 && ev.size() == 1);
  }
  {  // com tecla chegando, a camada 2 nunca entra (o relógio da calma volta a cada tecla)
    Fake f; f.sees = "|E3|"; Selector s; std::vector<Event> ev; uint64_t t = 0;
    for (int i = 0; i < 3000; ++i) { t += 16; if (i % 50 == 0) f.q = {key(0x41, 'a')}; s.nowMs = t; s.pump(f, ev, false); }
    CHECK(s.chosen == 4 && !f.per.count("B") && !f.per.count("F"));
  }
  {  // a calma de 20 s conta da ÚLTIMA tecla: a escolhida morre depois de 3 s de uso e a procura nova NÃO abre a camada 2 (o relógio da primeira tecla já passou de 20 s)
    Fake f; f.sees = "|A|"; Selector s; std::vector<Event> ev; uint64_t t = 0;
    for (; t < 19000; t += 16) { s.nowMs = t; s.pump(f, ev, false); }
    f.q = {key(0x41, 'a')};
    for (int i = 0; i < 3 && s.chosen < 0; ++i, t += 16) { s.nowMs = t; s.pump(f, ev, false); }
    CHECK(s.chosen == 0);
    f.refuse = "|A|"; f.refuseCode = 0x57;
    for (; t < 23000; t += 16) { s.nowMs = t; s.pump(f, ev, false); }
    CHECK(s.chosen == -1 && !f.per.count("B") && !f.per.count("F"));
  }
  {  // procura depois dos 5 s: as testadas caem para 1 em 3 quadros (custo ocioso baixo), a menos que o SDL tenha visto botão
    Fake f; f.sees = ""; Selector s; std::vector<Event> ev; uint64_t t = 0;
    for (int i = 0; i < 400; ++i) { s.nowMs = t; s.pump(f, ev, false); t += 16; }
    const int before = f.calls; for (int i = 0; i < 300; ++i) { s.nowMs = t; s.pump(f, ev, false); t += 16; }
    CHECK(f.calls - before == 100 * 7);
    const int busyBefore = f.calls; for (int i = 0; i < 30; ++i) { s.nowMs = t; s.pump(f, ev, true); t += 16; }
    CHECK(f.calls - busyBefore == 30 * 7);                                         // controle ocupado: lê todo quadro
  }
  {  // a escolhida para de responder: erro de verdade por 30 quadros solta e procura de novo; fila vazia nunca solta
    Fake f; f.sees = "|A|"; f.q = {key(0x41, 'a')};
    Selector s; std::vector<Event> ev; s.pump(f, ev, false);
    for (int i = 0; i < 200; ++i) s.pump(f, ev, false);
    CHECK(s.chosen == 0);
    f.refuse = "|A|"; f.refuseCode = 0x57;
    for (int i = 0; i < 29; ++i) s.pump(f, ev, false);
    CHECK(s.chosen == 0);
    s.pump(f, ev, false);
    CHECK(s.chosen == -1 && has(all(s), "variante A parou de responder (erro 0x57 por 30 quadros)"));
    f.sees = "|E0|"; f.q = {key(0x41, 'k')}; s.lines.clear(); ev.clear();
    for (int i = 0; i < 4 && s.chosen < 0; ++i) s.pump(f, ev, false);
    CHECK(s.chosen == 1 && ev.size() == 1 && has(all(s), "variante E0 escolhida"));
  }
  {  // reserva: a escolhida (A) vê só o chatpad; o remote só aparece na E1 (camada 1). A reserva em rodízio pega e o log diz; B e F nunca são reserva
    Fake h; h.sees = "|A|"; h.q = {key(0x41, 'a')}; Selector s3; std::vector<Event> e3; s3.pump(h, e3, false);
    h.sees = "|E1|"; h.q = {key(0x5810, 0, 1)}; e3.clear();
    for (int i = 0; i < (int)NV * 2 && e3.empty(); ++i) s3.pump(h, e3, false);
    CHECK(e3.size() == 1 && e3[0].variant == 'E' && e3[0].button == UP && s3.chosen == 0);
    CHECK(has(all(s3), "variante E1 (reserva) tambem entrega tecla: vk=0x5810") && count(all(s3), "(reserva)") == 1);
    for (int i = 0; i < 3000; ++i) s3.pump(h, e3, false);
    CHECK(!h.per.count("B") && !h.per.count("F"));
    CHECK(h.per["A"] >= 3000 && h.per["E0"] > 300 && h.per["C"] > 300);              // a escolhida todo quadro; as outras da camada 1 em rodízio
  }
  {  // nenhuma tecla duplica: com UMA fila compartilhada, o total de eventos é o de teclas postas, na mesma ordem
    Fake f; f.sees = "|A|E0|E1|E2|E3|D|C|B|F|";
    for (int i = 0; i < 50; ++i) f.q.push_back(key(0x41, (uint16_t)('a' + i % 26), 1));
    Selector s; std::vector<Event> ev;
    for (int i = 0; i < 20; ++i) s.pump(f, ev, false);
    CHECK(ev.size() == 50 && f.q.empty());
    std::string text; for (auto& e : ev) text += (char)e.key.unicode;
    std::string want; for (int i = 0; i < 50; ++i) want += (char)('a' + i % 26);
    CHECK(text == want);
  }

  {  // ---- marcador: a linha e o marcador saem ANTES da 1a chamada de cada variante, uma vez por variante, e o `after` logo depois
    std::vector<std::string> events;
    Fake f; f.sees = ""; f.events = &events;
    Selector s; std::vector<Event> ev;
    s.before = [&](const Variant& v) { events.push_back(std::string("before ") + v.name); };
    s.after = [&](const Variant& v) { events.push_back(std::string("after ") + v.name); };
    s.pump(f, ev, false);
    CHECK(events.size() == 3 && events[0] == "before A" && events[1] == "call A" && events[2] == "after A");
    events.clear(); s.pump(f, ev, false);                                          // 2º quadro: A de novo (sem marcador) e a E0 nova (com)
    CHECK(events.size() == 4 && events[0] == "call A" && events[1] == "before E0" && events[2] == "call E0" && events[3] == "after E0");
    for (int i = 0; i < 3000; ++i) s.pump(f, ev, false);
    int befores = 0, afters = 0; for (auto& e : events) { befores += e.rfind("before ", 0) == 0; afters += e.rfind("after ", 0) == 0; }
    CHECK(befores == 6 && afters == 6);                                            // E0 E1 E2 E3 D C: uma vez cada (a A saiu do vetor no clear), nunca por quadro
  }
  {  // marcador de verdade no HD: a variante trava (a chamada não volta), o marcador fica; a abertura seguinte pula a variante e o log diz
    char tmpl[] = "/tmp/tube360-input-XXXXXX"; std::string dir = mkdtemp(tmpl); dir += "/";
    {
      Fake f; f.sees = "|C|"; f.hang = "|D|"; f.q = {key(0x41, 'z')};
      Selector s; std::vector<Event> ev;
      s.before = [&](const Variant& v) { markBefore(dir, v.name); };
      s.after = [&](const Variant&) { markAfter(dir); };
      bool died = false;
      try { for (int i = 0; i < 20; ++i) s.pump(f, ev, false); } catch (const std::runtime_error&) { died = true; }
      CHECK(died && f.per["D"] == 1 && !f.per.count("C"));                          // travou na D: nada depois foi tentado
      struct stat st{}; CHECK(::stat((dir + "input-probe.txt").c_str(), &st) == 0);
      std::string got; if (FILE* m = std::fopen((dir + "input-probe.txt").c_str(), "r")) { char b[32] = ""; if (std::fscanf(m, "%31s", b) == 1) got = b; std::fclose(m); }
      CHECK(got == "D");
    }
    {  // abertura seguinte
      Fake f; f.sees = "|C|"; f.hang = "|D|"; f.q = {key(0x41, 'z')};
      Selector s; std::vector<Event> ev; s.skip = loadSkip(dir);
      CHECK(s.skip.size() == 1 && s.skip[0] == "D");
      struct stat st{}; CHECK(::stat((dir + "input-probe.txt").c_str(), &st) != 0);   // o marcador foi consumido
      s.before = [&](const Variant& v) { markBefore(dir, v.name); };
      s.after = [&](const Variant&) { markAfter(dir); };
      for (int i = 0; i < 20; ++i) s.pump(f, ev, false);
      CHECK(!f.per.count("D") && s.chosen == 6 && ev.size() == 1);
      CHECK(has(all(s), "variante D pulada (travou na abertura anterior)") && count(all(s), "pulada") == 1);
      CHECK(::stat((dir + "input-probe.txt").c_str(), &st) != 0);                    // nada ficou marcado
    }
    {  // e a terceira abertura continua pulando (lista permanente)
      Selector s; s.skip = loadSkip(dir); CHECK(s.skip.size() == 1 && s.skip[0] == "D");
    }
    std::remove((dir + "input-skip.txt").c_str()); ::rmdir(dir.c_str());
  }

  {  // classes e mapa do remote
    Fake f; f.sees = "|A|"; Selector s; std::vector<Event> ev;
    f.q = {key(0x5810), key(0x5800), key(0x5800, 0, 2)};
    s.pump(f, ev, true);                                              // controle do SDL mexeu: a fila só ecoa, NÃO é remote
    CHECK(ev.size() == 3 && ev[0].cls == Class::Pad && !ev[0].remoteAct && !ev[1].remoteAct);
    ev.clear(); f.q = {key(0x5810), key(0x5811), key(0x5812), key(0x5813), key(0x5800), key(0x5801), key(0x5802), key(0x5803), key(0x5814), key(0x5815)};
    s.pump(f, ev, false);                                             // SDL calado: é o remote
    const int want[] = {UP, DOWN, LEFT, RIGHT, A, B, X, Y, A, B};  // o OK (VK_PAD_START) seleciona e o Back (VK_PAD_BACK) volta; Menu e View não existem no remote
    CHECK(ev.size() == 10);
    for (size_t i = 0; i < ev.size() && i < 10; ++i) CHECK(ev[i].cls == Class::Remote && ev[i].remoteAct && ev[i].button == want[i]);
    ev.clear(); f.q = {key(0x5810, 0, 2), key(0x5810, 0, 4), key(0x5806), key(0x5816)};  // soltar (com o aperto já visto): nada; repetir: age; gatilho e clique do analógico: sem ação
    s.pump(f, ev, false);
    CHECK(ev.size() == 4 && !ev[0].remoteAct && ev[1].remoteAct && ev[1].button == UP && !ev[2].remoteAct && !ev[3].remoteAct);
    ev.clear(); f.q = {key(0x5814, 0, 5), key(0x5800, 0, 5), key(0x5801, 0, 5), key(0x5811, 0, 5)};  // segurar: só o direcional repete; OK, A e B agem uma vez por aperto
    s.pump(f, ev, false);
    CHECK(ev.size() == 4 && !ev[0].remoteAct && !ev[1].remoteAct && !ev[2].remoteAct && ev[3].remoteAct && ev[3].button == DOWN);
    CHECK(has(all(s), "primeira tecla de controle") && has(all(s), "primeira tecla de remote (variante A): vk=0x5810"));
    CHECK(count(all(s), "primeira tecla de remote") == 1 && count(all(s), "primeira tecla de controle") == 1);
    // com o bit REMOTE das flags (valor só de teste; no app o bit é 0 = desconhecido): a tecla é remote mesmo com o controle do SDL ocupado
    Selector r; std::vector<Event> er; r.remoteBit = 0x0080;
    f.q = {key(0x5813, 0, 0x0081), key(0x5813, 0, 0x0001)}; r.pump(f, er, true);
    CHECK(er.size() == 2 && er[0].cls == Class::Remote && er[0].remoteAct && er[0].button == RIGHT && er[1].cls == Class::Pad && !er[1].remoteAct);
    CHECK(has(all(r), "extras=0x0080"));
    Selector z; std::vector<Event> ez;                                // sem o bit conhecido, a flag 0x80 sozinha não faz remote
    f.q = {key(0x5813, 0, 0x0081)}; z.pump(f, ez, true);
    CHECK(ez.size() == 1 && ez[0].cls == Class::Pad && !ez[0].remoteAct);
  }
  {  // Media Remote (#13): o tube360.log do arek0041-debug reproduzido na fila (variante A, usuário 0xFF, flags 0x8000 + KEYDOWN 1 / REPEAT 5 / KEYUP 2)
    auto press = [](Fake& f, uint16_t vk, uint8_t hid, bool repeat) {
      f.q.push_back(key(vk, 0, 0x8001, 0xFF, hid)); if (repeat) f.q.push_back(key(vk, 0, 0x8005, 0xFF, hid)); f.q.push_back(key(vk, 0, 0x8002, 0xFF, hid));
    };
    auto replay = [&](Fake& f) {  // a ordem do log: Play Pause Stop FF Rew Next Prev OK Info Title Display Vol+ Vol- Mute 1..9 0
      press(f, 0xFA, 0x16, false); press(f, 0x13, 0x18, false); press(f, 0x5876, 0x19, true); press(f, 0x5878, 0x14, false); press(f, 0x5879, 0x15, false);
      press(f, 0x587A, 0x1A, false); press(f, 0x587B, 0x1B, false); press(f, 0x5814, 0x22, true); press(f, 0x587C, 0x0F, true); press(f, 0x5887, 0x51, true);
      press(f, 0x5875, 0x4F, true); press(f, 0xAF, 0x10, true); press(f, 0xAE, 0x11, false); press(f, 0xAD, 0x0E, false);
      for (int d = 1; d <= 9; ++d) press(f, (uint16_t)(0x30 + d), (uint8_t)d, false);
      press(f, 0x30, 0xFF, false);
    };
    auto acts = [](const std::vector<Event>& ev) {  // o que o main faria: botão do mapa ou tecla de mídia
      std::string r; for (const Event& e : ev) { if (e.mediaAct) r += std::string(mediaName(e.media)) + " "; else if (e.remoteAct) r += std::string(btnName(e.button)) + " "; } return r;
    };
    Fake f; f.sees = "|A|"; Selector s; std::vector<Event> ev; replay(f);
    s.pump(f, ev, false, 200);                                        // o controle do SDL calado
    CHECK(ev.size() == 54);                                           // 24 teclas: as que repetiram no log têm 3 eventos, as outras 2
    CHECK(acts(ev) == "Play Pause Stop avancar voltar proximo anterior A View B volume+ volume+ volume- ");
    for (const Event& e : ev) {                                       // os 0x58xx são remote; Play, Pause, volume e dígitos chegam como tecla de teclado; só o 1º aperto age
      const uint16_t vk = e.key.virtualKey;
      if ((vk & 0xFF00) == 0x5800) CHECK(e.cls == Class::Remote); else CHECK(e.cls == Class::Keyboard);
      if (e.phase == Phase::Up) CHECK(!e.mediaAct && !e.remoteAct);
      if (e.phase == Phase::Repeat && (vk == 0x5876 || vk == 0x5814 || vk == 0x587C || vk == 0x5887)) CHECK(!e.mediaAct && !e.remoteAct);
      if (vk >= 0x30 && vk <= 0x39) CHECK(e.media == Media::None && !e.remoteAct);
      if (vk == 0xAD || vk == 0x5875) CHECK(e.media == Media::None && !e.remoteAct);
    }
    CHECK(has(all(s), "pad vk=0x5876 flags=0x8001 classe=remote controle_ocupado=0 sdl_ha_ms=-1 acao=- (variante A) = Stop"));
    CHECK(has(all(s), "pad vk=0x587C flags=0x8001 classe=remote controle_ocupado=0 sdl_ha_ms=-1 acao=View (variante A) = Info"));
    CHECK(has(all(s), "pad vk=0x5887 flags=0x8001 classe=remote controle_ocupado=0 sdl_ha_ms=-1 acao=B (variante A) = Title"));
    CHECK(has(all(s), "pad vk=0x5875 flags=0x8001 classe=remote controle_ocupado=0 sdl_ha_ms=-1 acao=- (variante A) = Display"));
    CHECK(has(all(s), "pad vk=0x5814 flags=0x8001 classe=remote controle_ocupado=0 sdl_ha_ms=-1 acao=A (variante A)"));
    CHECK(has(all(s), "vk desconhecido 0x00AD") && has(all(s), "= VK_VOLUME_MUTE") && has(all(s), "vk desconhecido 0x00FA") && has(all(s), "= VK_PLAY"));
    // com o controle do SDL ocupado, as teclas que nenhum controle manda continuam sendo do remote; só o OK (o mesmo código do Start do controle) é eco e não age
    Fake g; g.sees = "|A|"; Selector t; std::vector<Event> et; replay(g);
    t.pump(g, et, true, 200);
    CHECK(acts(et) == "Play Pause Stop avancar voltar proximo anterior View B volume+ volume+ volume- ");
    // o Start de verdade do controle (o SDL vê) nunca vira A
    Fake h; h.sees = "|A|"; Selector u; std::vector<Event> eu; h.q = {key(0x5814, 0, 0x8001), key(0x5814, 0, 0x8002)};
    u.pump(h, eu, true);
    CHECK(eu.size() == 2 && eu[0].cls == Class::Pad && !eu[0].remoteAct && !eu[0].mediaAct);
  }
  {  // Hold: FF e Rew seguram o gatilho enquanto a tecla está apertada
    Hold h; CHECK(h.frame(0) == 0);
    h.press(1, 100); CHECK(h.frame(116) == 1 && h.frame(132) == 1);
    h.press(1, 140); CHECK(h.frame(150) == 1);                          // REPETIR só renova
    h.release(); CHECK(h.frame(166) == 0 && h.frame(182) == 0);          // soltou: o gatilho cai no quadro seguinte e fica solto
    h.press(-1, 1000); h.release();                                      // aperto e soltura no MESMO quadro (quadro lento): segura um quadro inteiro
    CHECK(h.frame(1016) == -1 && h.frame(1032) == 0);
    h.press(1, 2000); CHECK(h.frame(2016) == 1); h.release(); h.press(1, 2020);  // soltou e apertou de novo antes do quadro: continua
    CHECK(h.frame(2032) == 1 && h.frame(2048) == 1);
    h.press(-1, 2100); CHECK(h.frame(2116) == -1);                        // trocar de direção
    h.press(1, 2120); h.release(); CHECK(h.frame(2130) == 1 && h.frame(2140) == 0);   // a nova direção também segura um quadro, mesmo solta logo
    h.press(1, 3000); CHECK(h.frame(3016) == 1);                          // KEYUP perdido: solta sozinho depois de 1,5 s sem aperto nem repetição
    CHECK(h.frame(4500) == 1 && h.frame(4501) == 0 && h.frame(4517) == 0);
  }
  {  // vk desconhecido: um log por código, com o nome quando o Windows tem um; texto e botão do controle não entram
    Fake f; f.sees = "|A|"; Selector s; std::vector<Event> ev;
    f.q = {key(0xB3), key(0xB3, 0, 2), key(0xB3), key(0x0031, '1'), key(0x31), key(0xFA, 0, 0x0081), key(0x41, 'a'), key(0x5800), key(0x08, 8)};
    s.pump(f, ev, true);
    const std::string l = all(s);
    CHECK(count(l, "vk desconhecido 0x00B3") == 1 && has(l, "= VK_MEDIA_PLAY_PAUSE"));
    CHECK(count(l, "vk desconhecido 0x0031") == 1 && has(l, "= digito"));
    CHECK(has(l, "vk desconhecido 0x00FA (flags 0x0081 extras=0x0080 user 0x0 hid 0x00, variante A, classe teclado/chatpad)"));
    CHECK(!has(l, "vk desconhecido 0x0041") && !has(l, "vk desconhecido 0x5800") && !has(l, "vk desconhecido 0x0008"));
    CHECK(ev.size() == 9);
  }
  {  // a 1a tecla por COMBINAÇÃO classe/usuário/hid/flags: o chatpad e o remote não se escondem atrás do controle, nem uma tecla de outro usuário/hid atrás da primeira
    Fake f; f.sees = "|A|"; Selector s; std::vector<Event> ev;
    f.q = {key(0x41, 'a', 1, 0, 0x04), key(0x42, 'b', 1, 0, 0x05), key(0x44, 'd', 1, 0, 0x04), key(0x45, 'e', 0x0101, 0, 0x04)};
    s.pump(f, ev, false);
    CHECK(count(all(s), "primeira tecla de teclado/chatpad") == 3);                  // hid 4, hid 5 e flags 0x100: a repetida do primeiro não conta
    CHECK(has(all(s), "extras=0x0100"));
    CHECK(count(all(s), "primeira tecla de") <= (int)Selector::MAX_FIRST);
    Fake g; g.sees = "|A|"; Selector t; std::vector<Event> et;
    for (int i = 0; i < 100; ++i) g.q.push_back(key(0x41, 'a', (uint16_t)(1 + (i << 3)), (uint8_t)i));
    t.pump(g, et, false);
    CHECK(count(all(t), "primeira tecla de") == (int)Selector::MAX_FIRST);           // o log tem teto
  }
  {  // as 40 primeiras VK_PAD_* ganham a linha com controle ocupado e idade do SDL
    Fake f; f.sees = "|A|"; Selector s; std::vector<Event> ev; s.padAgeMs = 120;
    for (int i = 0; i < 60; ++i) f.q.push_back(key(0x5800, 0, 1));
    s.pump(f, ev, true); for (int i = 0; i < 2; ++i) s.pump(f, ev, true);
    CHECK(count(all(s), "pad vk=0x5800") == (int)Selector::MAX_PADLOG);
    CHECK(has(all(s), "pad vk=0x5800 flags=0x0001 classe=controle controle_ocupado=1 sdl_ha_ms=120 acao=- (variante A)"));
    Fake g; g.sees = "|A|"; Selector t; std::vector<Event> et; g.q = {key(0x5810, 0, 1)}; t.padAgeMs = UINT64_MAX; t.pump(g, et, false);
    CHECK(has(all(t), "pad vk=0x5810 flags=0x0001 classe=remote controle_ocupado=0 sdl_ha_ms=-1 acao=cima (variante A)"));
  }
  {  // resumo e custo: duas linhas, sem corte, com as 9 variantes mesmo depois de 3600 quadros
    Fake f; f.sees = "|A|"; f.q = {key(0x41, 'a')}; Selector s; std::vector<Event> ev;
    for (int i = 0; i < 600; ++i) { s.pump(f, ev, false); s.addCost(40); }
    CHECK(has(all(s), "resumo 600 quadros:") && has(all(s), "escolhida A") && has(all(s), "custo medio 40 us e maximo 40 us"));
    CHECK(s.calls < 600 * 4);
    s.lines.clear();
    for (int i = 600; i < 3600; ++i) { s.pump(f, ev, false); s.addCost(40); }
    const std::string l = all(s);
    size_t at = l.find("resumo por variante"), end = l.find('\n', at);
    CHECK(at != std::string::npos);
    const std::string by = l.substr(at, end - at);
    for (const Variant& v : VARIANTS) CHECK(has(by, (std::string(" ") + v.name + "=").c_str()) || has(by, (std::string(": ") + v.name + "=").c_str()));
    CHECK(has(by, "B=nao_tentada") && has(by, "F=nao_tentada") && has(by, "A=") && by.size() < 500);
    for (auto& line : s.lines) CHECK(line.size() < 500);                            // nenhuma linha bateu no teto do buffer
    // com a D pulada, o resumo diz
    Selector p; p.skip = {"D"}; Fake e; e.sees = ""; std::vector<Event> pe; for (int i = 0; i < 600; ++i) p.pump(e, pe, false);
    CHECK(has(all(p), "D=pulada") && !e.per.count("D"));
  }
  {  // custo no PC com a fila falsa (o custo do XAM de verdade só o console mede: o app loga `custo medio` no resumo)
    Selector s; std::vector<Event> ev; long calls = 0;
    auto none = [&](const Variant&, uint32_t&, Keystroke&) -> uint32_t { ++calls; return EMPTY; };
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 20000; ++i) s.pump(none, ev, false);
    const double ns = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t0).count() / 20000;
    std::printf("custo da logica sem tecla (camada 1, quadro rapido): %.0f ns por quadro; %.1f chamadas ao XAM por quadro\n", ns, (double)calls / 20000);
    CHECK(ns < 20000);
  }

  // ---- os cenários do revisor, agora com o controle ocupado por tempo E por quadros (a mesma conta do app)
  {  // [3] o SDL vê o A e dispara; a fila entrega o mesmo A (descer e soltar) um quadro depois de um quadro lento de 450 ms: UMA ação
    Fake f; App a; a.s.chosen = 0;
    a.frame(f, 10000, true);
    f.sees = "|A|"; f.q = {key(0x5800, 0, 1), key(0x5800, 0, 2)};
    a.frame(f, 10450, false);
    CHECK(a.firedA == 1);
    CHECK(!has(a.log.c_str(), "primeira tecla de remote"));
  }
  {  // [3b] procura depois de 5 s (lê a fila 1 quadro em 3) e o 1º aperto da sessão cai num quadro pesado
    Fake f; f.sees = "|A|"; App a;
    for (int i = 0; i < 301; ++i) a.frame(f, 1000 + i * 16, false);
    f.q = {key(0x5800, 0, 1), key(0x5800, 0, 2)};
    uint64_t t = 1000 + 301 * 16;
    a.frame(f, t, true);          // quadro 302: o SDL dispara A (a fila já tem a tecla, mas este não é um quadro de leitura)
    a.frame(f, t + 450, false);   // quadro 303 depois de 450 ms
    CHECK(a.firedA == 1);
  }
  {  // o remote de verdade, sem controle do SDL por perto, age uma vez por aperto
    Fake f; f.sees = "|A|"; App a;
    for (int i = 0; i < 400; ++i) a.frame(f, 1000 + i * 16, false);
    f.q = {key(0x5800, 0, 1), key(0x5800, 0, 2)};
    a.frame(f, 20000, false); a.frame(f, 20016, false);
    CHECK(a.firedA == 1 && has(a.log.c_str(), "primeira tecla de remote (variante A): vk=0x5800"));
  }
  {  // [4] o KEYUP do A que abriu o app, herdado na fila no 1º quadro, é do controle; o remote de verdade que vem depois aparece no log
    Fake f; f.sees = "|A|"; App a; f.q = {key(0x5800, 0, 2)};
    a.frame(f, 900, false);
    CHECK(!has(a.log.c_str(), "primeira tecla de remote") && has(a.log.c_str(), "primeira tecla de controle (variante A): vk=0x5800 unicode=0x0000 flags=0x0002"));
    for (int i = 0; i < 700; ++i) a.frame(f, 1000 + i * 16, false);
    f.q = {key(0x5810, 0, 0x0011)};
    a.frame(f, 20000, false);
    CHECK(has(a.log.c_str(), "primeira tecla de remote (variante A): vk=0x5810 unicode=0x0000 flags=0x0011 extras=0x0010"));
    CHECK(a.firedA == 0);
  }
  {  // PadActivity: tempo OU quadros
    PadActivity p; CHECK(!p.busy(1000));                                           // nunca visto
    p.tick(true, 1000); CHECK(p.busy(1000) && p.ageMs(1000) == 0);
    p.tick(false, 1450); CHECK(p.busy(1450));                                      // 450 ms depois, mas só 1 quadro
    p.tick(false, 1460); p.tick(false, 1470); CHECK(p.busy(1470));                 // 3 quadros
    p.tick(false, 1480); CHECK(!p.busy(1480));                                     // 4 quadros e 480 ms: livre
    p.tick(true, 1490); for (int i = 0; i < 4; ++i) p.tick(false, 1500 + i * 5); CHECK(p.busy(1520));  // 4 quadros, mas só 30 ms: ocupado pelo tempo
    p.tick(false, 1900); CHECK(!p.busy(1900));                                     // 410 ms e 6 quadros
  }
  if (fails) { std::printf("%d falha(s)\n", fails); return 1; }
  std::printf("input: ok\n");
  return 0;
}
