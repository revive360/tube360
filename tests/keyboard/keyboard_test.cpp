// Teclado da busca (rodada 0.4.3, frente T): layouts ABC e QWERTY e a entrada de texto físico (chatpad, teclado USB, teclado do PC).
// Compila só os cabeçalhos puros: g++ -std=c++20 -Iclient/src tests/keyboard/keyboard_test.cpp
#include <cstdio>
#include <deque>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "keyboard_layout.hpp"
#include "input_xam.hpp"
#include "text_input.hpp"

int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FALHOU: %s (linha %d)\n", #c, __LINE__); ++fails; } } while (0)

using i18n::Lang;
using keyboard::Layout;
using namespace textinput;

// os caracteres UTF-8 de uma fileira
static std::vector<std::string> chars(const std::string& row) {
  std::vector<std::string> out;
  for (size_t i = 0; i < row.size();) {
    size_t n = 1;
    unsigned char c = (unsigned char)row[i];
    if (c >= 0xF0) n = 4; else if (c >= 0xE0) n = 3; else if (c >= 0xC0) n = 2;
    out.push_back(row.substr(i, n)); i += n;
  }
  return out;
}
static std::multiset<std::string> all(const std::array<const char*, 4>& rows) {
  std::multiset<std::string> out;
  for (const char* row : rows) for (auto& c : chars(row)) out.insert(c);
  return out;
}
static Keystroke key(uint16_t vk, uint16_t unicode, uint16_t flags = 0x0001) { return Keystroke{vk, unicode, flags}; }
// a tecla do XAM já como evento (o teste de layout não passa por aqui)
static Key must(const Keystroke& k) { auto r = fromKeystroke(k); CHECK(r.has_value()); return r ? *r : Key{}; }

// Uma fila do XAM simulada: entrega as teclas em ordem e, vazia, devolve 0x10D2 (ERROR_EMPTY), como o console.
struct FakeXam {
  std::deque<Keystroke> keys;
  std::vector<std::pair<char, uint32_t>> calls;  // variante e flags de cada chamada
  char answers = 'A';                            // só esta variante enxerga a fila; as outras devolvem o erro `others`
  uint32_t others = xaminput::EMPTY;
  uint32_t refuseWith = 0; char refuseVariant = 0;  // esta variante devolve este erro
  uint32_t operator()(const xaminput::Variant& v, uint32_t& user, Keystroke& out) {
    calls.push_back({v.id, v.flags});
    if (refuseWith && v.id == refuseVariant) return refuseWith;
    if (v.id != answers || keys.empty()) return v.id == answers ? xaminput::EMPTY : others;
    out = keys.front(); keys.pop_front(); user = 0;
    return 0;
  }
};
// um quadro do app: lê o XAM, e a busca só aceita as teclas se estiver ativa; o que sobra é descartado (main.cpp)
static Result frame(FakeXam& xam, xaminput::Selector& poller, Queue& q, std::string& query, bool searchActive) {
  std::vector<xaminput::Event> ev;
  poller.pump(xam, ev, true);
  for (auto& e : ev) if (auto k = fromKeystroke(e.key)) q.push(*k);
  Result r = apply(q.take(), query, searchActive);
  q.clear();
  return r;
}

int main() {
  // ---------------------------------------------------------------- layouts
  for (Lang lang : {Lang::EN, Lang::PT, Lang::ES, Lang::AR}) {
    auto abc = keyboard::rows(lang, Layout::ABC);
    CHECK(std::string(abc[0]) == i18n::get(lang, i18n::Key::Keyboard1) && std::string(abc[1]) == i18n::get(lang, i18n::Key::Keyboard2));  // ABC é o de sempre, byte a byte
    CHECK(std::string(abc[2]) == i18n::get(lang, i18n::Key::Keyboard3) && std::string(abc[3]) == i18n::get(lang, i18n::Key::Keyboard4));
    for (auto row : abc) CHECK(chars(row).size() == 10);
    auto qwerty = keyboard::rows(lang, Layout::QWERTY);
    for (auto row : qwerty) CHECK(chars(row).size() == 10);  // a grade da tela e a navegação supõem 4 fileiras de 10
    if (lang == Lang::AR) {
      for (int r = 0; r < 4; ++r) CHECK(std::string(qwerty[r]) == abc[r]);  // árabe intacto, com a opção em QWERTY
      CHECK(std::string(qwerty[0]) == "ابتثجحخدذر");
    } else {
      CHECK(all(qwerty) == all(abc));  // as mesmas teclas (letras, dígitos, & - ' ., ç/ñ), só em outra ordem
      CHECK(std::string(qwerty[0]) == "1234567890" && std::string(qwerty[1]) == "qwertyuiop");
      CHECK(std::string(qwerty[3]).substr(0, 7) == "zxcvbnm");
      CHECK(std::string(qwerty[2]).rfind("asdfghjkl", 0) == 0);
      CHECK(std::string(qwerty[2]) != abc[2] && std::string(qwerty[1]) != abc[1]);
    }
  }
  CHECK(std::string(keyboard::rows(Lang::PT, Layout::QWERTY)[2]) == "asdfghjklç");
  CHECK(std::string(keyboard::rows(Lang::ES, Layout::QWERTY)[2]) == "asdfghjklñ");
  CHECK(std::string(keyboard::rows(Lang::EN, Layout::QWERTY)[2]) == "asdfghjkl&");
  {  // cada letra de a a z aparece uma vez em cada idioma latino
    for (Lang lang : {Lang::EN, Lang::PT, Lang::ES}) {
      std::string letters;
      for (auto row : keyboard::rows(lang, Layout::QWERTY)) letters += row;
      for (char c = 'a'; c <= 'z'; ++c) { int n = 0; for (char l : letters) n += l == c; CHECK(n == 1); }
    }
  }
  // troca (RB): em árabe o outro teclado é o latino e segue a opção; em inglês/português/espanhol o outro é o árabe e não segue
  CHECK(i18n::keyboardLanguage(Lang::AR, true) == Lang::EN);
  CHECK(std::string(keyboard::rows(i18n::keyboardLanguage(Lang::AR, true), Layout::QWERTY)[1]) == "qwertyuiop");
  CHECK(std::string(keyboard::rows(i18n::keyboardLanguage(Lang::AR, false), Layout::QWERTY)[1]) == i18n::get(Lang::AR, i18n::Key::Keyboard2));
  for (Lang ui : {Lang::EN, Lang::PT, Lang::ES}) {
    CHECK(i18n::keyboardLanguage(ui, true) == Lang::AR);
    CHECK(std::string(keyboard::rows(i18n::keyboardLanguage(ui, true), Layout::QWERTY)[0]) == "ابتثجحخدذر");
    CHECK(std::string(keyboard::rows(i18n::keyboardLanguage(ui, false), Layout::QWERTY)[1]) == "qwertyuiop");
  }
  // a opção: ausente ou inválida cai no ABC
  CHECK(keyboard::parse("qwerty") == Layout::QWERTY && keyboard::parse("abc") == Layout::ABC);
  CHECK(keyboard::parse("") == Layout::ABC && keyboard::parse("azerty") == Layout::ABC && keyboard::parse("QWERTY") == Layout::ABC);
  CHECK(std::string(keyboard::name(Layout::QWERTY)) == "qwerty" && keyboard::parse(keyboard::name(Layout::ABC)) == Layout::ABC);

  // ---------------------------------------------------------------- uma tecla do XAM
  CHECK(must(key(0x41, 'a')).kind == Kind::Insert && must(key(0x41, 'a')).text == "a");
  CHECK(must(key(0x41, 'A', 0x0001 | 0x0010)).text == "A");           // Shift: o unicode já vem maiúsculo
  CHECK(must(key(0x31, '7')).text == "7" && must(key(0xBD, '-')).text == "-" && must(key(0x37, '&')).text == "&");
  CHECK(must(key(0x45, 0x00E9)).text == "\xC3\xA9");                    // é pelo unicode, mesmo que o vk seja só o E
  CHECK(must(key(0x43, 0x00E7)).text == "\xC3\xA7" && must(key(0x4E, 0x00F1)).text == "\xC3\xB1");  // ç ñ
  CHECK(must(key(0, 0x65E5)).text == "\xE6\x97\xA5");                   // 3 bytes
  CHECK(must(key(0x41, 'a', 0x0004 | 0x0001)).text == "a" && must(key(0x41, 'a', 0x0004)).text == "a");  // repetição de tecla segurada
  CHECK(!fromKeystroke(key(0x41, 'a', 0x0002)));                         // soltar a tecla não digita
  CHECK(must(key(VK_BACK, 0x08)).kind == Kind::Backspace && must(key(VK_BACK, 0)).kind == Kind::Backspace);
  CHECK(must(key(VK_RETURN, 0x0D)).kind == Kind::Submit && must(key(VK_RETURN, 0)).kind == Kind::Submit);
  CHECK(must(key(VK_ESCAPE, 0x1B)).kind == Kind::Back && must(key(VK_ESCAPE, 0)).kind == Kind::Back);
  CHECK(must(key(VK_SPACE, ' ')).text == " " && must(key(VK_SPACE, 0)).text == " ");
  CHECK(!fromKeystroke(key(VK_BACK, 0x08, 0x0002)) && !fromKeystroke(key(VK_RETURN, 0x0D, 0x0002)));
  for (uint16_t vk : {0x5800, 0x5801, 0x5810, 0x5814, 0x5820, 0x58FF}) CHECK(!fromKeystroke(key(vk, 0)));  // botões do controle (VK_PAD_*)
  for (uint16_t vk : {0x09, 0x10, 0x11, 0x25, 0x26, 0x27, 0x28, 0x70, 0x7B, 0x5B}) CHECK(!fromKeystroke(key(vk, 0)));  // Tab, Shift, Ctrl, setas, F-teclas, Windows
  for (uint16_t cp : {0x0000, 0x0007, 0x0009, 0x001F, 0x007F, 0x0085, 0xD83D, 0xDE00, 0xE000, 0xF8FF, 0xFFFE, 0xFFFF}) CHECK(!fromKeystroke(key(0x41, cp)));  // controle, substituto, uso privado

  // ---------------------------------------------------------------- editar a consulta
  {
    std::string q = "ol";
    CHECK(insert(q, "\xC3\xA1") && q == "ol\xC3\xA1");
    CHECK(backspace(q) && q == "ol");                                   // apaga o á inteiro, não um byte
    q = "a\xE6\x97\xA5"; CHECK(backspace(q) && q == "a");              // 3 bytes
    q = "a\xF0\x9F\x98\x80"; CHECK(backspace(q) && q == "a");          // 4 bytes (texto do SDL)
    q.clear(); CHECK(!backspace(q) && q.empty());
    q.clear(); CHECK(insert(q, "a\tb\n\x7F") && q == "ab");             // controle não entra
    CHECK(!insert(q, "\t") && !insert(q, "") && q == "ab");
    q = std::string(255, 'x'); CHECK(!insert(q, "\xC3\xA9") && q.size() == 255);  // dois bytes não cabem em 256
    CHECK(insert(q, "y") && q.size() == 256 && !insert(q, "z") && q.size() == 256);
  }

  // ---------------------------------------------------------------- aplicar a fila na busca
  {
    std::string q;
    std::vector<Key> keys = {must(key(0x4F, 'o')), must(key(0x4C, 'l')), must(key(0x41, 0xE1)), must(key(VK_BACK, 8)), must(key(VK_BACK, 8)), must(key(0x4F, 'o'))};
    Result r = apply(keys, q, true);
    CHECK(q == "oo" && r.edited && !r.submit && !r.back);                 // olá, dois Backspace (o á inteiro e o l), o
    r = apply({must(key(0x42, 'b')), must(key(VK_RETURN, 13)), must(key(0x43, 'c'))}, q, true);
    CHECK(q == "oob" && r.submit && !r.back);                            // Enter busca; o que vem depois fica sem efeito
    r = apply({must(key(0x42, 'b')), must(key(VK_ESCAPE, 0x1B)), must(key(0x43, 'c'))}, q, true);
    CHECK(q == "oobb" && r.back && !r.submit);
    std::string empty;
    r = apply({must(key(VK_BACK, 8))}, empty, true);
    CHECK(empty.empty() && !r.edited);                                  // Backspace no vazio não faz nada
    std::string typed = "abc";
    r = apply({Key{Kind::Submit, ""}, Key{Kind::Backspace, ""}}, typed, true);
    CHECK(r.submit && typed == "abc");                                  // o que vem depois do Enter não vale
    r = apply({Key{Kind::Backspace, ""}, Key{Kind::Insert, "z"}}, typed, true);
    CHECK(typed == "abz" && r.edited);
  }

  // ---------------------------------------------------------------- fora da busca, a tecla não faz nada
  {
    std::string q = "fixo";
    Result r = apply({must(key(0x41, 'a')), must(key(VK_BACK, 8)), must(key(VK_RETURN, 13)), must(key(VK_ESCAPE, 0x1B)), Key{Kind::Submit, ""}}, q, false);
    CHECK(q == "fixo" && !r.edited && !r.submit && !r.back);
  }

  // ---------------------------------------------------------------- a fila do XAM, quadro a quadro
  {
    FakeXam xam; xaminput::Selector poller; Queue q; std::string query;
    auto type = [&](const char* text) { for (const char* c = text; *c; ++c) xam.keys.push_back(key(0x41, (uint16_t)(unsigned char)*c)); };
    type("tube360");
    xam.keys.push_back(key(0x5800, 0));                               // A do controle chegando junto
    xam.keys.push_back(key(0x41, 'x', 0x0002));                       // soltar uma tecla
    xam.keys.push_back(key(0x50, 'p', 0x0001));
    xam.keys.push_back(key(0x50, 'p', 0x0002));
    Result r = frame(xam, poller, q, query, true);
    CHECK(query == "tube360p" && r.edited && !r.submit);
    xam.keys.push_back(key(0x45, 0xE9));
    xam.keys.push_back(key(VK_BACK, 8)); xam.keys.push_back(key(VK_BACK, 8));
    frame(xam, poller, q, query, true);
    CHECK(query == "tube360");                                          // letra, acento e dois Backspace no mesmo quadro
    xam.keys.push_back(key(VK_RETURN, 13));
    r = frame(xam, poller, q, query, true);
    CHECK(r.submit && query == "tube360");
    CHECK(poller.chosen == 0);

    // teclas que chegam com a busca fechada: descartadas, não esperam a busca abrir
    type("zzz"); xam.keys.push_back(key(VK_BACK, 8)); xam.keys.push_back(key(VK_RETURN, 13));
    r = frame(xam, poller, q, query, false);
    CHECK(query == "tube360" && !r.edited && !r.submit && !r.back);
    CHECK(xam.keys.empty() && !q.any());                               // o XAM foi drenado e a fila local ficou vazia
    r = frame(xam, poller, q, query, true);                            // a busca abre no quadro seguinte: nada para repetir
    CHECK(query == "tube360" && !r.edited && !r.submit);

    // no máximo 32 teclas por quadro; o resto vem no seguinte
    std::string many;
    for (int i = 0; i < 40; ++i) xam.keys.push_back(key(0x41, 'k'));
    frame(xam, poller, q, many, true);
    CHECK(many.size() == 32 && xam.keys.size() == 8);
    frame(xam, poller, q, many, true);
    CHECK(many.size() == 40 && xam.keys.empty());
  }
  {
    // o XAM recusa a variante A (0x57): a E0 (uma variante nova por quadro) entrega e fica presa; o log diz o código. Fila vazia e dispositivo ausente NÃO soltam a escolhida
    FakeXam xam; xaminput::Selector poller; Queue q; std::string query;
    xam.refuseWith = 0x57; xam.refuseVariant = 'A'; xam.answers = 'E';
    xam.keys.push_back(key(0x41, 'a'));
    for (int i = 0; i < 3 && poller.chosen < 0; ++i) frame(xam, poller, q, query, true);
    CHECK(poller.chosen == 1 && query == "a");
    std::string log; for (auto& l : poller.lines) log += l + "\n";
    CHECK(log.find("variante A retorno 0x57") != std::string::npos && log.find("variante E0 escolhida") != std::string::npos);
    FakeXam gone; xaminput::Selector p2; Queue q2; std::string s;
    gone.others = 0x48F; gone.answers = 'C';
    gone.keys.push_back(key(0x41, 'z'));
    for (int i = 0; i < 8 && p2.chosen < 0; ++i) frame(gone, p2, q2, s, true);
    CHECK(p2.chosen == 6 && s == "z");
    for (int i = 0; i < 100; ++i) frame(gone, p2, q2, s, true);
    CHECK(p2.chosen == 6);                                              // fila vazia e sem dispositivo nas outras não derrubam a escolhida
  }
  {
    // o log da primeira tecla existe para conferir o mapa do chatpad no console. O controle também entra na fila (VK_PAD_*, 0x58xx) e quase sempre chega
    // antes (o A que abriu a busca): a primeira tecla de teclado/chatpad tem de ir ao log mesmo assim
    FakeXam xam; xaminput::Selector poller; Queue q; std::string query, log;
    auto drain = [&] { for (auto& l : poller.lines) log += l + "\n"; poller.lines.clear(); };
    frame(xam, poller, q, query, true); drain();                                              // app aberto, fila vazia
    xam.keys.push_back(key(0x5800, 0, 0x0001)); xam.keys.push_back(key(0x5800, 0, 0x0002));  // A do controle
    frame(xam, poller, q, query, true); drain();
    xam.keys.push_back(key(0x5813, 0, 0x0001));                                               // direcional
    frame(xam, poller, q, query, true); drain();
    xam.keys.push_back(key(0x41, 'a', 0x0001));                                               // a do chatpad
    frame(xam, poller, q, query, true); drain();
    CHECK(query == "a");
    CHECK(log.find("primeira tecla de controle (variante A): vk=0x5800") != std::string::npos);
    CHECK(log.find("primeira tecla de teclado/chatpad (variante A): vk=0x0041 unicode=0x0061") != std::string::npos);
    CHECK(log.find("primeira tecla de controle (variante A): vk=0x5813") == std::string::npos);  // só a primeira de cada combinação
    // tecla já na fila no primeiro quadro (o A que abriu o app no Aurora): a linha da fila vazia não apaga a da tecla
    FakeXam boot; xaminput::Selector p2; Queue q2; std::string s2;
    boot.keys.push_back(key(0x41, 'a', 0x0002));
    frame(boot, p2, q2, s2, true);
    std::string l2; for (auto& l : p2.lines) l2 += l + "\n";
    CHECK(l2.find("vk=0x0041") != std::string::npos && l2.find("0x10D2") != std::string::npos);
  }
  {  // sem nenhuma resposta: UMA variante nova por quadro (a camada 1 toda em 7 quadros), a camada 2 só depois de 20 s, e nenhuma é escolhida
    FakeXam xam; xaminput::Selector poller; Queue q; std::string query;
    xam.answers = 0;
    frame(xam, poller, q, query, true);
    CHECK(xam.calls.size() == 1 && poller.chosen == -1);
  }

  if (fails) { std::printf("%d falha(s)\n", fails); return 1; }
  std::printf("keyboard: ok\n");
  return 0;
}
