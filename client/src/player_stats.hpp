// Estatísticas para nerds: as linhas do painel do player (Qualidade > Y) e as mesmas linhas para o tube360.log. Parte pura: recebe as medidas já
// lidas do player e devolve texto; o desenho e a coleta ficam em ui_player.hpp e main.cpp.
#pragma once
#include <cstdio>
#include <mutex>
#include <string>
#include <vector>
#include "i18n.hpp"

namespace stats {
struct Sample {
  int width = 0, height = 0;           // quadro decodificado
  int outputWidth = 0, outputHeight = 0;  // saída de vídeo do app
  double sourceFps = 0, shownFps = -1;  // da fonte e o medido na tela no último segundo (-1 até a primeira medida)
  int presentFps = 0;                  // alvo de apresentação
  long long shown = 0, dropped = 0;
  int videoItag = 0, audioItag = 0;
  std::string client;                  // cliente do YouTube que entregou o stream
  int bufferMs = -1;                   // áudio já decodificado e à espera (-1 sem medida)
  double mbps = -1;                    // rede até aqui, último segundo (-1 sem medida)
  double decodeMs = -1;                // ms por quadro no decode (-1 sem medida)
  std::string version;
};
struct Row { i18n::Key label; std::string value; };

// ms por quadro x10 do último segundo de decode; -1 (sem medida) quando nenhum quadro foi decodificado nele (fila cheia, pausa), em vez de "0,0 ms".
inline int decodeX10(int frames, double avgMs) { return frames > 0 ? int(avgMs * 10) : -1; }

// O que o painel mostra do stream (cliente e itags): escrito pela thread de decode, lido pela principal; o `media` do player é reatribuído
// na renovação e no fallback, então a leitura direta dele de outra thread é corrida de dados.
class MediaSnapshot {
public:
  struct Value { std::string client; int videoItag = 0, audioItag = 0; };
  void publish(Value v) { std::lock_guard<std::mutex> lock(mu); value = std::move(v); }
  Value read() const { std::lock_guard<std::mutex> lock(mu); return value; }
  void clear() { publish({}); }
private:
  mutable std::mutex mu; Value value;
};

inline std::string fixed(double v, int digits) { char b[32]; std::snprintf(b, sizeof b, "%.*f", digits, v); return b; }

// Codec pelo itag: o app só negocia H.264 (avc1) + AAC (mp4a), então o nome vem da família do itag.
inline const char* codecName(int itag) { return itag <= 0 ? "-" : "avc1"; }

inline std::vector<Row> rows(const Sample& s) {
  using K = i18n::Key;
  std::vector<Row> r;
  r.push_back({K::StatsResolution, s.width > 0 ? std::to_string(s.width) + "x" + std::to_string(s.height) + (s.outputHeight ? " -> " + std::to_string(s.outputWidth) + "x" + std::to_string(s.outputHeight) : "") : "-"});
  r.push_back({K::StatsCodec, std::string(codecName(s.videoItag)) + " / mp4a · itag " + std::to_string(s.videoItag) + " / " + std::to_string(s.audioItag)});
  r.push_back({K::StatsFps, fixed(s.sourceFps, s.sourceFps == (int)s.sourceFps ? 0 : 2) + " fps · " + std::to_string(s.presentFps) + " · " + (s.shownFps >= 0 ? fixed(s.shownFps, 1) : "-")});
  r.push_back({K::StatsDropped, std::to_string(s.dropped) + " / " + std::to_string(s.shown + s.dropped)});
  r.push_back({K::StatsBuffer, s.bufferMs >= 0 ? std::to_string(s.bufferMs) + " ms · " + (s.decodeMs >= 0 ? fixed(s.decodeMs, 1) + " ms" : "-") : "-"});
  r.push_back({K::StatsBandwidth, s.mbps >= 0 ? fixed(s.mbps, 2) + " Mbit/s" : "-"});
  r.push_back({K::StatsClient, s.client.empty() ? "-" : s.client});
  r.push_back({K::StatsVersion, s.version});
  return r;
}

// Mesmas linhas para o log, sempre em inglês (o relatório de erro não depende do idioma do painel).
inline std::vector<std::string> logLines(const Sample& s) {
  std::vector<std::string> out;
  for (const auto& row : rows(s)) out.push_back(std::string("stats: ") + i18n::get(i18n::Lang::EN, row.label) + " = " + row.value);
  return out;
}
}
