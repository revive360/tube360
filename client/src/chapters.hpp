// C1: capítulos no player. Lógica pura da lista (capítulo atual, foco, janela rolada e destino do salto); o desenho mora em player_c123.hpp.
#pragma once
#include <algorithm>
#include <string>
#include <vector>
#include "yt/chapters.hpp"

namespace chapters {
// Índice do capítulo que contém `position`; -1 sem capítulos. Os capítulos vêm em ordem crescente.
inline int at(const std::vector<yt::ChapterMark>& list, double position) {
  int found = -1;
  for (int i = 0; i < (int)list.size(); ++i) { if (list[(size_t)i].start <= position + 0.05) found = i; else break; }
  return found;
}
struct List {
  std::vector<yt::ChapterMark> marks;
  std::string video;
  int sel = 0, top = 0;
  static constexpr int kRows = 6;  // linhas visíveis do painel
  bool available() const { return marks.size() >= 3; }
  void set(const std::string& id, const std::vector<yt::ChapterMark>& list) { if (id != video || list.size() != marks.size()) { video = id; marks = list; sel = top = 0; } }
  void clear() { marks.clear(); video.clear(); sel = top = 0; }
  // Abre o painel com o foco no capítulo em que o vídeo está.
  void open(double position) { sel = std::max(0, at(marks, position)); scroll(); }
  void move(int step) { if (marks.empty()) return; sel = std::clamp(sel + step, 0, (int)marks.size() - 1); scroll(); }
  void scroll() { top = std::clamp(sel - kRows / 2, 0, std::max(0, (int)marks.size() - kRows)); }
  // Segundos de início do capítulo em foco (o salto cai ao fim da duração se o capítulo for o último e o vídeo curto).
  double target(double duration) const {
    if (marks.empty()) return 0;
    double to = marks[(size_t)std::clamp(sel, 0, (int)marks.size() - 1)].start;
    return duration > 3 ? std::min(to, duration - 3) : to;
  }
};
}  // namespace chapters
