// Valida o mapa único de botões (client/src/controls.hpp, issue #40). Build: g++ -std=c++20 -Iclient/src
#include <cstdio>
#include <string>
#include "controls.hpp"
struct FakeInput { enum { UP, DOWN, LEFT, RIGHT, A, B, X, Y, START, BACK, LB, RB, LT, RT, N }; bool fired[N] = {};
  bool hit(int b) { bool f = fired[b]; fired[b] = false; return f; } };
int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FALHOU: %s (linha %d)\n", #c, __LINE__); ++fails; } } while (0)
int main() {
  using namespace ctl;
  for (int c = 0; c < (int)Ctx::Count; ++c) {
    Ctx cx = (Ctx)c;
    CHECK(act(cx, Btn::B) == Act::Back);                 // B volta em todo lugar
    CHECK(act(cx, Btn::View) != Act::Back);
    for (int a = 1; a < (int)Act::Count; ++a) {          // nenhuma ação em dois botões
      int n = 0; for (int b = 0; b < (int)Btn::Count; ++b) n += act(cx, Btn(b)) == Act(a);
      CHECK(n <= 1);
    }
    for (int b = 0; b < (int)Btn::Count; ++b) {          // toda ação mapeada tem rótulo
      Act a = act(cx, Btn(b)); CHECK(a == Act::None || label(a) != i18n::Key::None);
    }
    CHECK(act(cx, Btn::X) != Act::Search && act(cx, Btn::Y) != Act::WatchLater);  // X nunca é busca, Y nunca é salvar
    // Menu = pausar/retomar exatamente onde o vídeo ou a música tocam; fora deles fica livre (a única exceção é o "verificar de novo" do painel de atualização)
    const bool playing = cx == Ctx::Player || cx == Ctx::PlayerShelf || cx == Ctx::Shorts || cx == Ctx::Music || cx == Ctx::MusicNow;
    CHECK((act(cx, Btn::Menu) == Act::Pause) == playing);
    CHECK(act(cx, Btn::Menu) == Act::None || act(cx, Btn::Menu) == Act::Pause || (cx == Ctx::Update && act(cx, Btn::Menu) == Act::Refresh));
    // Mapa único entre contextos (decisão de 2026-11-29): Opções SEMPRE no View, em todo contexto que tem opções
    if (has(cx, Act::Options)) CHECK(button(cx, Act::Options) == Btn::View);
    // anterior/próximo (faixa, vídeo, item) SEMPRE em LB/RB, em todo contexto que os tem; nunca em LT/RT
    if (has(cx, Act::PrevItem)) CHECK(button(cx, Act::PrevItem) == Btn::LB && button(cx, Act::NextItem) == Btn::RB);
    CHECK(act(cx, Btn::LT) != Act::PrevItem && act(cx, Btn::RT) != Act::NextItem);
    // o que não é opção nem modo no View fica livre: nada de Opções no Menu
    CHECK(act(cx, Btn::Menu) != Act::Options);
  }
  // Os contextos de lista (Início, coleções, canal, busca, Música) abrem as opções do cartão no View, e o Menu sai sem ação
  for (Ctx c : {Ctx::Home, Ctx::Collection, Ctx::Channel, Ctx::Search, Ctx::MusicPage}) CHECK(button(c, Act::Options) == Btn::View && act(c, Btn::Menu) == Act::None);
  // Player, fileira, Shorts e Música (fila): View = opções e Menu = pausa, nos quatro
  for (Ctx c : {Ctx::Player, Ctx::PlayerShelf, Ctx::Shorts, Ctx::Music}) CHECK(button(c, Act::Options) == Btn::View && button(c, Act::Pause) == Btn::Menu);
  // Comentários ao lado do vídeo: LB RB = ordem (Principais / Mais recentes), A escolhe, B volta; o resto do controle fica livre
  CHECK(act(Ctx::Comments, Btn::LB) == Act::PrevTab && act(Ctx::Comments, Btn::RB) == Act::NextTab && act(Ctx::Comments, Btn::A) == Act::Open && act(Ctx::Comments, Btn::B) == Act::Back);
  CHECK(act(Ctx::Comments, Btn::X) == Act::None && act(Ctx::Comments, Btn::Y) == Act::None && act(Ctx::Comments, Btn::View) == Act::None && act(Ctx::Comments, Btn::Menu) == Act::None);
  // Tocando agora: LB RB = faixa anterior/próxima (como no player e nos Shorts); LT RT = abas A seguir, Letra, Relacionados (decisão 22 do Pedro)
  CHECK(button(Ctx::MusicNow, Act::PrevItem) == Btn::LB && button(Ctx::MusicNow, Act::NextItem) == Btn::RB);
  CHECK(act(Ctx::MusicNow, Btn::LT) == Act::PrevTab && act(Ctx::MusicNow, Btn::RT) == Act::NextTab && act(Ctx::Music, Btn::LT) == Act::None && act(Ctx::Music, Btn::RT) == Act::None);
  for (Ctx c : {Ctx::Player, Ctx::Shorts, Ctx::Music, Ctx::MusicNow}) CHECK(act(c, Btn::LB) == Act::PrevItem && act(c, Btn::RB) == Act::NextItem);
  CHECK(act(Ctx::Home, Btn::X) == Act::WatchLater && act(Ctx::Music, Btn::X) == Act::AddQueue);
  CHECK(act(Ctx::Player, Btn::Y) == Act::Quality && act(Ctx::Home, Btn::Y) == Act::Search);
  CHECK(act(Ctx::Player, Btn::LT) == Act::SeekBack && act(Ctx::Collection, Btn::LT) == Act::PageUp);
  CHECK(act(Ctx::Player, Btn::LB) == Act::PrevItem && act(Ctx::Home, Btn::LB) == Act::PrevTab);
  CHECK(button(Ctx::MusicNow, Act::SongVideo) == Btn::View && !has(Ctx::Home, Act::SongVideo) && !has(Ctx::Music, Act::SongVideo));
  CHECK(act(Ctx::Settings, Btn::Y) == Act::None && act(Ctx::Settings, Btn::LT) == Act::None);  // o que a tela não faz sai do mapa
  CHECK(button(Ctx::Update, Act::Refresh) == Btn::Menu && !has(Ctx::Panel, Act::Refresh) && act(Ctx::Settings, Btn::LB) == Act::PrevTab);
  CHECK(act(Ctx::Shorts, Btn::LT) == Act::VolumeDown && act(Ctx::Shorts, Btn::RT) == Act::VolumeUp && pairSecond(Act::VolumeUp));  // volume nos Shorts
  CHECK(act(Ctx::PlayerShelf, Btn::LB) == Act::PrevTab && act(Ctx::PlayerShelf, Btn::X) == Act::WatchLater);  // abas da fileira do player
  CHECK(button(Ctx::MusicNow, Act::PrevTab) == Btn::LT && button(Ctx::MusicNow, Act::NextTab) == Btn::RT);  // abas do Tocando agora nos gatilhos, também pelas setas
  CHECK(!has(Ctx::MusicNow, Act::VolumeDown) && !has(Ctx::MusicNow, Act::VolumeUp) && act(Ctx::MusicNow, Btn::View) == Act::SongVideo);  // o volume sai dos gatilhos
  CHECK(act(Ctx::MusicPage, Btn::X) == Act::AddQueue && act(Ctx::MusicPage, Btn::LB) == Act::PrevTab && act(Ctx::Music, Btn::LB) == Act::PrevItem);  // páginas de Música x Tocando agora
  // Start pausa e View abre as opções no player, na fileira e nos Shorts; o Menu do Início e das coleções continua sendo as opções
  for (Ctx c : {Ctx::Player, Ctx::PlayerShelf, Ctx::Shorts}) CHECK(button(c, Act::Pause) == Btn::Menu && button(c, Act::Options) == Btn::View && act(c, Btn::A) != Act::Pause);
  CHECK(button(Ctx::Music, Act::Options) == Btn::View && button(Ctx::MusicNow, Act::Pause) == Btn::Menu && !has(Ctx::Home, Act::Pause) && !has(Ctx::Collection, Act::Pause));
  CHECK(label(Act::Pause) == label(Act::PlayPause) && !pairSecond(Act::Pause));
  FakeInput in; in.fired[FakeInput::START] = true;
  CHECK(!hit(in, Ctx::Home, Act::SongVideo));
  CHECK(!hit(in, Ctx::Home, Act::Options) && in.fired[FakeInput::START]);  // Menu não abre as opções nas listas e não é consumido
  in.fired[FakeInput::START] = false; in.fired[FakeInput::BACK] = true;
  CHECK(hit(in, Ctx::Home, Act::Options) && !hit(in, Ctx::Home, Act::Options));  // View abre
  in.fired[FakeInput::START] = true; CHECK(hit(in, Ctx::Player, Act::Pause) && !hit(in, Ctx::Player, Act::Options) && !hit(in, Ctx::Player, Act::Pause));
  in.fired[FakeInput::BACK] = true; CHECK(hit(in, Ctx::Player, Act::Options) && !hit(in, Ctx::Player, Act::Pause));
  in.fired[FakeInput::BACK] = true; CHECK(hit(in, Ctx::MusicNow, Act::SongVideo));
  in.fired[FakeInput::RT] = true; CHECK(!hit(in, Ctx::MusicNow, Act::NextItem) && hit(in, Ctx::MusicNow, Act::NextTab));  // RT troca a aba, não a faixa
  in.fired[FakeInput::RB] = true; CHECK(!hit(in, Ctx::MusicNow, Act::NextTab) && hit(in, Ctx::MusicNow, Act::NextItem));
  // Ícones dos botões (Configurações → Ícones dos botões): todo botão do mapa tem uma peça própria no desenho do 360, nunca a pílula genérica
  for (int b = 0; b < (int)Btn::Count; ++b) {
    const std::string label = glyphLabel(Btn(b));
    const GlyphKind kind = glyphKind(label);
    CHECK(kind != GlyphKind::Pill);
    CHECK((kind == GlyphKind::Face) == (b <= (int)Btn::Y) && (kind == GlyphKind::Center) == (Btn(b) == Btn::Menu || Btn(b) == Btn::View));
    CHECK((kind == GlyphKind::Bumpers) == (Btn(b) == Btn::LB) && (kind == GlyphKind::Triggers) == (Btn(b) == Btn::LT));
    CHECK((kind == GlyphKind::Bumper) == (Btn(b) == Btn::RB) && (kind == GlyphKind::Trigger) == (Btn(b) == Btn::RT));
  }
  CHECK(glyphKind(i18n::get(i18n::Lang::EN, i18n::Key::BtnHorizontal)) == GlyphKind::Horizontal && glyphKind(i18n::get(i18n::Lang::EN, i18n::Key::BtnVertical)) == GlyphKind::Vertical);
  CHECK(glyphKind("Qualquer outra coisa") == GlyphKind::Pill && glyphKind("") == GlyphKind::Pill);
  CHECK(pairPart("LB RB", 0) == "LB" && pairPart("LB RB", 1) == "RB" && pairPart("LT RT", 0) == "LT" && pairPart("LT RT", 1) == "RT" && pairPart("RB", 0) == "RB");
  // Back e Start: no estilo 360 o texto que cita "Menu" passa a dizer Start, nas quatro línguas; no padrão não muda nada
  for (int l = 0; l < (int)i18n::Lang::Count; ++l)
    for (auto k : {i18n::Key::UpdateCurrent, i18n::Key::UpdateCheckFailed}) {
      const std::string text = i18n::get(i18n::Lang(l), k);
      CHECK(text.find("Menu") != std::string::npos);
      CHECK(buttonNames(text, false) == text);
      const std::string t360 = buttonNames(text, true);
      CHECK(t360.find("Menu") == std::string::npos && t360.find("Start") != std::string::npos);
    }
  CHECK(buttonNames("Menu e Menu", true) == "Start e Start" && buttonNames("sem botão", true) == "sem botão");
  // Teclado da busca: o RB alterna entre o teclado do idioma e o árabe; com o app em árabe, entre árabe e latino
  using i18n::Lang;
  for (Lang l : {Lang::EN, Lang::PT, Lang::ES}) CHECK(i18n::keyboardLanguage(l, false) == l && i18n::keyboardLanguage(l, true) == Lang::AR);
  CHECK(i18n::keyboardLanguage(Lang::AR, false) == Lang::AR && i18n::keyboardLanguage(Lang::AR, true) == Lang::EN);
  for (Lang l : {Lang::EN, Lang::PT, Lang::ES, Lang::AR}) {  // a dica diz o destino, em todo idioma, e as teclas existem nos dois lados
    CHECK(std::string(i18n::get(l, i18n::Key::KeyboardArabic)) != i18n::get(l, i18n::Key::KeyboardLatin));
    for (bool other : {false, true}) CHECK(*i18n::get(i18n::keyboardLanguage(l, other), i18n::Key::Keyboard1) != 0);
  }
  CHECK(std::string(i18n::get(Lang::AR, i18n::Key::Keyboard1)) != i18n::get(Lang::EN, i18n::Key::Keyboard1));
  CHECK(i18n::keyboardToggleLabel(Lang::AR) == i18n::Key::KeyboardLatin && i18n::keyboardToggleLabel(Lang::EN) == i18n::Key::KeyboardArabic);  // a dica nomeia o destino
  std::printf(fails ? "%d falhas\n" : "controls: ok\n", fails);
  return fails != 0;
}
