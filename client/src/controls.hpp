// Mapa único do controle (issue #40: um papel por botão). Cada tela pergunta aqui o que cada botão faz no seu contexto e
// qual o rótulo da dica; mudar um papel é mudar uma linha da tabela, e o comportamento e a dica mudam juntos.
// Parte pura (sem desenho): as funções de dica ficam em ui_cards.hpp (`ctlHint`, `ctlFooter`).
// Regras que valem entre contextos (tests/controls): Opções é sempre o View; Menu só pausa (onde algo toca) ou fica livre;
// anterior/próximo (item) é sempre LB/RB.
#pragma once
#include <initializer_list>
#include <string>
#include "i18n.hpp"

namespace ctl {
using K = i18n::Key;

// Onde o usuário está. Painel = qualquer janela por cima (conta, timer, caixa de som, confirmações, menu de vídeo).
enum class Ctx { Home, Collection, Channel, Search, Player, Shorts, Music, Settings, Panel, Update, PlayerShelf, MusicPage, MusicNow, Comments, Count };
enum class Btn { A, B, X, Y, LB, RB, LT, RT, Menu, View, Count };
// O que o botão faz. Pares (PrevTab/NextTab...) têm uma dica só, "LB RB" ou "LT RT".
enum class Act {
  None, Open, PlayPause, Back, WatchLater, AddQueue, Search, Quality, Options, SongVideo,
  PrevTab, NextTab, PrevItem, NextItem, PageUp, PageDown, SeekBack, SeekForward, VolumeDown, VolumeUp, Refresh,
  Pause,  // Menu (Start) no player, nos Shorts e no Tocando agora: pausa e retoma de qualquer ponto da tela (A só age no botão de play)
  Count
};

struct Table { Act a[(int)Btn::Count]; };
//                       A               B          X                Y              LB             RB             LT               RT                 Menu           View
static constexpr Table kMap[(int)Ctx::Count] = {
  /* Home       */ {{Act::Open,      Act::Back, Act::WatchLater, Act::Search,  Act::PrevTab,  Act::NextTab,  Act::PageUp,   Act::PageDown,    Act::None,    Act::Options}},
  /* Collection */ {{Act::Open,      Act::Back, Act::WatchLater, Act::Search,  Act::PrevTab,  Act::NextTab,  Act::PageUp,   Act::PageDown,    Act::None,    Act::Options}},
  /* Channel    */ {{Act::Open,      Act::Back, Act::WatchLater, Act::Search,  Act::PrevTab,  Act::NextTab,  Act::PageUp,   Act::PageDown,    Act::None,    Act::Options}},
  /* Search     */ {{Act::Open,      Act::Back, Act::WatchLater, Act::Search,  Act::PrevTab,  Act::NextTab,  Act::PageUp,   Act::PageDown,    Act::None,    Act::Options}},
  /* Player     */ {{Act::PlayPause, Act::Back, Act::WatchLater, Act::Quality, Act::PrevItem, Act::NextItem, Act::SeekBack, Act::SeekForward, Act::Pause,   Act::Options}},
  /* Shorts     */ {{Act::PlayPause, Act::Back, Act::WatchLater, Act::None,    Act::PrevItem, Act::NextItem, Act::VolumeDown, Act::VolumeUp,   Act::Pause,   Act::Options}},
  /* Music      */ {{Act::Open,      Act::Back, Act::AddQueue,   Act::Search,  Act::PrevItem, Act::NextItem, Act::None,     Act::None,        Act::Pause,   Act::Options}},  // View = mover faixa (só na fila local; fora dela vale a View do MusicNow)
  /* Settings   */ {{Act::Open,      Act::Back, Act::None,       Act::None,    Act::PrevTab,  Act::NextTab,  Act::None,     Act::None,        Act::None,    Act::None}},
  /* Panel      */ {{Act::Open,      Act::Back, Act::None,       Act::Search,  Act::None,     Act::None,     Act::None,     Act::None,        Act::None,    Act::None}},
  /* Update     */ {{Act::Open,      Act::Back, Act::None,       Act::None,    Act::None,     Act::None,     Act::None,     Act::None,        Act::Refresh, Act::None}},
  /* PlayerShelf*/ {{Act::Open,      Act::Back, Act::WatchLater, Act::None,    Act::PrevTab,  Act::NextTab,  Act::None,     Act::None,        Act::Pause,   Act::Options}},
  /* MusicPage  */ {{Act::Open,      Act::Back, Act::AddQueue,   Act::Search,  Act::PrevTab,  Act::NextTab,  Act::PageUp,   Act::PageDown,    Act::None,    Act::Options}},
  /* MusicNow   */ {{Act::Open,      Act::Back, Act::AddQueue,   Act::Search,  Act::PrevItem, Act::NextItem, Act::PrevTab,  Act::NextTab,     Act::Pause,   Act::SongVideo}},  // Tocando agora: LB RB = faixa anterior/próxima (como no player); LT RT = abas A seguir, Letra, Relacionados (decisão 22); View = Música/Vídeo
  /* Comments   */ {{Act::Open,      Act::Back, Act::None,       Act::None,    Act::PrevTab,  Act::NextTab,  Act::None,     Act::None,        Act::None,    Act::None}},  // Comentários (painel ao lado do vídeo): LB RB = ordem Principais / Mais recentes; o vídeo segue tocando
};

constexpr Act act(Ctx c, Btn b) { return kMap[(int)c].a[(int)b]; }
// Qual botão faz a ação neste contexto (Count se nenhum).
constexpr Btn button(Ctx c, Act a) {
  for (int i = 0; i < (int)Btn::Count; ++i) if (kMap[(int)c].a[i] == a) return (Btn)i;
  return Btn::Count;
}
constexpr bool has(Ctx c, Act a) { return button(c, a) != Btn::Count; }

// Segunda metade de um par: não tem dica própria (a da primeira mostra "LB RB" ou "LT RT").
constexpr bool pairSecond(Act a) { return a == Act::NextTab || a == Act::NextItem || a == Act::PageDown || a == Act::SeekForward || a == Act::VolumeUp; }

// Rótulo da dica (texto do app; K::None se a ação não tem dica).
constexpr K label(Act a) {
  switch (a) {
    case Act::Open: return K::Open;
    case Act::PlayPause: case Act::Pause: return K::CtlPlayPause;
    case Act::Back: return K::Back;
    case Act::WatchLater: return K::WatchLater;
    case Act::AddQueue: return K::CtlAddQueue;
    case Act::Search: return K::Search;
    case Act::Quality: return K::PlayerQuality;
    case Act::Options: return K::PlayerOptions;
    case Act::SongVideo: return K::CtlSongVideo;
    case Act::PrevTab: case Act::NextTab: return K::CtlSwitchTab;
    case Act::PrevItem: case Act::NextItem: return K::CtlPrevNext;
    case Act::PageUp: case Act::PageDown: return K::CtlPage;
    case Act::SeekBack: case Act::SeekForward: return K::CtlSeek;
    case Act::VolumeDown: case Act::VolumeUp: return K::CtlVolume;
    case Act::Refresh: return K::CtlCheckAgain;
    default: return K::None;
  }
}

// Rótulo do botão nas dicas, o texto que `buttonGlyph` (ui_cards.hpp) desenha: A B X Y, LB RB LT RT, View e Menu, e "LB RB" / "LT RT" para o par
// (a primeira metade leva o par, a segunda não tem dica própria). Setas ("< >", "↑ ↓") não são botões do mapa e vêm direto do i18n.
inline const char* glyphLabel(Btn b) {
  switch (b) {
    case Btn::A: return "A"; case Btn::B: return "B"; case Btn::X: return "X"; case Btn::Y: return "Y";
    case Btn::LB: return i18n::get(i18n::Lang::EN, K::BtnShoulders); case Btn::LT: return i18n::get(i18n::Lang::EN, K::BtnTriggers);
    case Btn::Menu: return "Menu"; case Btn::View: return "View"; case Btn::RB: return "RB"; default: return "RT";
  }
}
// O que o rótulo é, independente do estilo dos ícones (Configurações → Ícones dos botões): cada tipo tem desenho próprio no estilo 360.
enum class GlyphKind { Face, Center, Horizontal, Vertical, Bumper, Trigger, Bumpers, Triggers, Pill };
inline GlyphKind glyphKind(const std::string& l) {
  using i18n::Lang; using i18n::get;
  if (l == "A" || l == "B" || l == "X" || l == "Y") return GlyphKind::Face;
  if (l == "View" || l == "Menu") return GlyphKind::Center;
  if (l == get(Lang::EN, K::BtnHorizontal)) return GlyphKind::Horizontal;
  if (l == get(Lang::EN, K::BtnVertical)) return GlyphKind::Vertical;
  if (l == "LB" || l == "RB") return GlyphKind::Bumper;
  if (l == "LT" || l == "RT") return GlyphKind::Trigger;
  if (l == get(Lang::EN, K::BtnShoulders)) return GlyphKind::Bumpers;
  if (l == get(Lang::EN, K::BtnTriggers)) return GlyphKind::Triggers;
  return GlyphKind::Pill;
}
// Uma metade de "LB RB" / "LT RT" (0 a primeira, 1 a segunda); rótulo sem espaço volta inteiro.
inline std::string pairPart(const std::string& l, int index) { size_t space = l.find(' '); return space == std::string::npos ? l : index ? l.substr(space + 1) : l.substr(0, space); }
// Texto que cita o botão pelo nome ("Menu verifica de novo"): no estilo 360 o botão se chama Start.
inline std::string buttonNames(std::string s, bool xbox360) {
  if (xbox360) for (size_t at = 0; (at = s.find("Menu", at)) != std::string::npos; at += 5) s.replace(at, 4, "Start");
  return s;
}

// Botão do mapa -> índice do `Input` do main.cpp (Menu = START, View = BACK).
template <class I> constexpr int inputIndex(Btn b) {
  switch (b) {
    case Btn::A: return I::A; case Btn::B: return I::B; case Btn::X: return I::X; case Btn::Y: return I::Y;
    case Btn::LB: return I::LB; case Btn::RB: return I::RB; case Btn::LT: return I::LT; case Btn::RT: return I::RT;
    case Btn::Menu: return I::START; default: return I::BACK;
  }
}
// O botão que faz `a` neste contexto acabou de ser apertado? (consome o aperto, como `in.hit`)
template <class I> bool hit(I& in, Ctx c, Act a) {
  Btn b = button(c, a);
  return b != Btn::Count && in.hit(inputIndex<I>(b));
}
// Quem aperta o botão `b` no contexto `c` e o que isso é.
template <class I> Act pressed(I& in, Ctx c, Btn b) { return in.hit(inputIndex<I>(b)) ? act(c, b) : Act::None; }
}  // namespace ctl
