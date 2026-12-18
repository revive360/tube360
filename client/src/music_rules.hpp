#pragma once
// Regras pequenas da Música e dos podcasts que a tela (main.cpp, ui_*.hpp) aplica; ficam aqui para os testes de tests/music/rules_test.cpp
// exercitarem a mesma conta que o app.
#include "audio_tempo.hpp"
#include <string>
#include <vector>

namespace musicrules {
// A velocidade da Música (nove degraus, `music_speed`) e a do vídeo comum (oito degraus, só a escolha da sessão) são estados separados:
// abrir um vídeo depois de um podcast a 2x devolve o vídeo à velocidade que ele tinha antes da Música.
struct SpeedMemory {
  double video = 1; bool onMusic = false;
  double at(bool audioOnly, double current, double musicChoice) {
    if (audioOnly) { if (!onMusic) video = current; onMusic = true; return musicChoice; }
    if (onMusic) { current = video; onMusic = false; }
    return audio::videoSpeed(current) ? current : 1;
  }
};
// Alta (itag 141) é Premium e o player da Música pede sem conta: ela nunca vem. A opção não existe; um `music_quality=high` antigo vale Automática.
inline std::vector<int> qualityChoices() { return {0, 1}; }
inline int effectiveQuality(int saved) { return saved == 1 ? 1 : 0; }
// Podcast guarda onde parou no histórico local só sem conta (com conta o YouTube guarda, e a lista "Neste console" não pode encher de episódios).
inline bool recordsPodcastLocally(bool podcastQueue, bool playingAudio, bool signedIn, double position) {
  return podcastQueue && playingAudio && !signedIn && position > 1;
}
// Onde o episódio abre: retoma de onde parou só ao abrir o episódio (não na busca, no reinício nem em "anterior", que vem com `fresh`).
inline double podcastStart(bool podcastQueue, bool musicSession, bool opening, bool fresh, double requested, double saved) {
  if (requested < 1 && !fresh && podcastQueue && musicSession && opening && saved > 10) return saved;
  return requested < 0 ? 0 : requested;
}
// A fila de um episódio tocado da aba Podcasts: os episódios do MESMO programa na prateleira, a partir do escolhido (acaba quando não há mais).
// `at` fica no índice do escolhido na fila nova.
template <class Item> std::vector<Item> programQueue(const std::vector<Item>& shelf, const Item& chosen, size_t& at) {
  std::vector<Item> out; at = 0;
  for (const auto& e : shelf) {
    if (e.type != "video" || (e.id != chosen.id && e.channel != chosen.channel)) continue;
    if (e.id == chosen.id) at = out.size();
    out.push_back(e);
  }
  if (out.empty()) { out.push_back(chosen); at = 0; }
  return out;
}
}
