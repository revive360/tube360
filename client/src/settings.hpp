#pragma once
#include "storage_notice.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "display_layout.hpp"
#include "i18n.hpp"
#include "keyboard_layout.hpp"
#include "playback_mode.hpp"
#include "sponsorblock.hpp"
#include "stable_volume.hpp"
#include "audio_tempo.hpp"

struct Settings {
  i18n::Lang lang = i18n::Lang::EN;
  int cols = 4, quality = 720, syncMs = 0;
  int videoMode = playback::AUTO, outputHeight = 720;
  int sponsorBlock = sponsorblock::BUTTON;
  bool dearrow = false;  // títulos da comunidade (DeArrow) no lugar dos originais; desligado por padrão, ausente ou inválido = desligado
  bool originalAudio = true, videoFill = false;
  bool ambient = false;  // luz ambiente nas barras (0.4.5): custa pixels de GPU e acende a barra preta; desligada por padrão em todos os alvos
  bool cardPreview = true;  // prévia animada ao focar um cartão (0.4.5)
  int textSize = 0;  // tamanho do texto: 0 Normal, 1 Grande, 2 Maior (display::layout); a TV SD usa no mínimo Grande
  int buttonStyle = 0;  // ícones das dicas de botão: 0 Xbox One/Series (padrão), 1 Xbox 360
  keyboard::Layout keyboardLayout = keyboard::Layout::ABC;  // teclado da tela na busca: ABC (padrão) ou QWERTY; o árabe só tem um layout
  display::AspectMode displayAspect = display::AspectMode::Auto;  // formato da tela em SD: Auto (painel do console), 16:9 ou 4:3 (display_layout.hpp)
  bool h264FullFilter = false;
  bool nest = false, captions = false;
  bool hideShorts = false, errorReports = true;
  bool phoneRemote = false;     // celular como controle (F66); desligado por padrão
  bool liveLowLatency = false;  // live com atraso mínimo (só TV): começa perto do ao vivo e alcança a 1,05x
  bool syncedLyrics = true;     // Música: a aba Letra destaca a linha cantada (letra com tempo do próprio YouTube Music); desligada, texto parado
  bool stableVolume = true;  // volume estável (Som): atenua o que passa do alvo de loudness; ausente ou inválido = ligado
  int volume = 100;  // 0..100, passos de 5; aplicado por Player::setVolumePercent
  // Música e podcasts (0.4.5 M). Chave ausente ou inválida = o padrão de cada linha.
  double musicSpeed = 1;      // um dos nove degraus de audio::musicSpeeds (0,5x a 3x); a Música e os podcasts tocam nessa velocidade
  int crossfade = 0;          // segundos de transição entre faixas, 0 a 8; 0 = desligado (só sem pausa entre faixas)
  int musicQuality = 0;       // qualidade do áudio da Música: 0 Automática (a de sempre), 1 Baixa, 2 Alta (só vale quando o YouTube a entrega)
  std::string captionLang;

  void load(const std::string& dir) {
    *this = Settings{};
    if (FILE* f = std::fopen((dir + "settings.txt").c_str(), "r")) {
      char line[256]; bool legacyLarge = false, hasTextSize = false;
      while (std::fgets(line, sizeof(line), f)) {
        std::string s = line;
        while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ')) s.pop_back();
        size_t eq = s.find('='); if (eq == std::string::npos) continue;
        std::string key = s.substr(0, eq), val = s.substr(eq + 1);
        if (key == "lang") lang = i18n::language(val);
        else if (key == "sponsorblock") sponsorBlock = val == "off" ? sponsorblock::OFF : val == "auto" ? sponsorblock::AUTO : sponsorblock::BUTTON;
        else if (key == "dearrow") dearrow = val == "on";
        else if (key == "large_text") legacyLarge = val == "on";  // até a 0.4 era liga/desliga; vale como Grande se text_size não existir
        else if (key == "text_size" && (val == "0" || val == "1" || val == "2")) { textSize = val[0] - '0'; hasTextSize = true; }
        else if (key == "video_fit") videoFill = val == "fill";
        else if (key == "ambient_light") ambient = val != "off";
        else if (key == "card_preview") cardPreview = val != "off";
        else if (key == "button_icons") buttonStyle = val == "360" ? 1 : 0;
        else if (key == "keyboard_layout") keyboardLayout = keyboard::parse(val);
        else if (key == "display_aspect") displayAspect = val == "16:9" ? display::AspectMode::Wide : val == "4:3" ? display::AspectMode::Standard : display::AspectMode::Auto;
        else if (key == "h264_loop_filter") h264FullFilter = val == "full";
        else if (key == "shorts") hideShorts = val == "hide";
        else if (key == "phone_remote") phoneRemote = val == "on";
        else if (key == "error_reports") errorReports = val != "off";
        else if (key == "synced_lyrics") syncedLyrics = val != "off";
        else if (key == "stable_volume") stableVolume = stablevol::parse(val);
        else if (key == "music_quality") musicQuality = val == "low" ? 1 : val == "high" ? 2 : 0;
        else if (key == "music_speed") { char* stop = nullptr; double s = std::strtod(val.c_str(), &stop); if (!val.empty() && !*stop && audio::musicSpeedStep(s) >= 0) musicSpeed = audio::musicSpeeds[audio::musicSpeedStep(s)]; }
        else if (key == "video_mode") videoMode = playback::modeFromName(val.c_str());
        else if (key == "audio_preference") originalAudio = val != "interface";
        else if (key == "captions") captions = val == "on";
        else if (key == "caption_lang" && val.size() <= 32 && val.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") == std::string::npos) captionLang = val;
        else if (key == "sound") { if (val == "nest" || val == "tv") nest = val == "nest"; }
        else {
          char* end = nullptr; long n = std::strtol(val.c_str(), &end, 10);
          if (val.empty() || *end) continue;
          if (key == "cols" && (n == 3 || n == 4)) cols = (int)n;
          if (key == "quality" && (n == 720 || n == 480 || n == 360)) quality = (int)n;
          if (key == "sync_ms") syncMs = (int)std::clamp(n, -2000L, 2000L);
          if (key == "output_height" && (n == 480 || n == 720 || n == 1080)) outputHeight = (int)n;
          // Vazio ou inválido mantém o padrão (100): zero deixaria o app e a caixa mudos. Passos de 5.
          if (key == "live_low_latency") liveLowLatency = n == 1;
          if (key == "crossfade" && n >= 0 && n <= 8) crossfade = (int)n;
          if (key == "volume") volume = (int)((std::clamp(n, 0L, 100L) + 2) / 5 * 5);
        }
      }
      std::fclose(f);
      if (!hasTextSize && legacyLarge) textSize = 1;
      return;
    }
    // Arquivos legados identificam os consoles que já usavam português.
    if (FILE* f = std::fopen((dir + "quality.txt").c_str(), "r")) {
      lang = i18n::Lang::PT; int q = 0;
      if (std::fscanf(f, "%d", &q) == 1 && (q == 720 || q == 480 || q == 360)) quality = q;
      std::fclose(f);
    }
    if (FILE* f = std::fopen((dir + "audio.txt").c_str(), "r")) {
      lang = i18n::Lang::PT; char mode[16] = {}; int ms = 0;
      if (std::fscanf(f, "%15s %d", mode, &ms) >= 1) { nest = std::string(mode) == "nest"; syncMs = std::clamp(ms, -2000, 2000); }
      std::fclose(f);
    }
  }
  bool save(const std::string& dir) const {
    std::string tmp = dir + "settings.tmp", dest = dir + "settings.txt";
    FILE* f = std::fopen(tmp.c_str(), "w");
    if (!f) { storage::writeFailed(errno); return false; }
    errno = 0;
    bool ok = std::fprintf(f, "lang=%s\ncols=%d\nquality=%d\nsound=%s\nsync_ms=%d\nsleep_what=xbox\ncaptions=%s\ncaption_lang=%s\n", i18n::code(lang), cols, quality, nest ? "nest" : "tv", syncMs, captions ? "on" : "off", captionLang.c_str()) > 0;
    ok = ok && std::fprintf(f,"video_mode=%s\noutput_height=%d\naudio_preference=%s\n",playback::modeName(videoMode),outputHeight,originalAudio ? "original" : "interface") > 0;
    ok = ok && std::fprintf(f,"large_text=%s\ntext_size=%d\nvideo_fit=%s\n",textSize > 0 ? "on" : "off",textSize,videoFill ? "fill" : "fit") > 0;  // large_text: quem volta a uma versão antiga continua com o texto grande
    ok = ok && std::fprintf(f,"button_icons=%s\n",buttonStyle == 1 ? "360" : "series") > 0;
    ok = ok && std::fprintf(f,"keyboard_layout=%s\n",keyboard::name(keyboardLayout)) > 0;
    ok = ok && std::fprintf(f,"display_aspect=%s\n",displayAspect == display::AspectMode::Wide ? "16:9" : displayAspect == display::AspectMode::Standard ? "4:3" : "auto") > 0;
    ok = ok && std::fprintf(f,"sponsorblock=%s\n",sponsorBlock == sponsorblock::OFF ? "off" : sponsorBlock == sponsorblock::AUTO ? "auto" : "button") > 0;
    ok = ok && std::fprintf(f,"dearrow=%s\n",dearrow ? "on" : "off") > 0;
    ok = ok && std::fprintf(f,"h264_loop_filter=%s\n",h264FullFilter ? "full" : "auto") > 0;
    ok = ok && std::fprintf(f,"shorts=%s\nerror_reports=%s\n",hideShorts ? "hide" : "row",errorReports ? "on" : "off") > 0;
    ok = ok && std::fprintf(f,"volume=%d\nlive_low_latency=%d\nphone_remote=%s\n",volume,liveLowLatency ? 1 : 0,phoneRemote ? "on" : "off") > 0;
    ok = ok && std::fprintf(f,"synced_lyrics=%s\n",syncedLyrics ? "on" : "off") > 0;
    ok = ok && std::fprintf(f,"stable_volume=%s\n",stableVolume ? "on" : "off") > 0;
    ok = ok && std::fprintf(f,"ambient_light=%s\n",ambient ? "on" : "off") > 0;
    ok = ok && std::fprintf(f,"card_preview=%s\n",cardPreview ? "on" : "off") > 0;
    ok = ok && std::fprintf(f,"music_speed=%.1f\ncrossfade=%d\nmusic_quality=%s\n",musicSpeed,crossfade,musicQuality == 1 ? "low" : musicQuality == 2 ? "high" : "auto") > 0;
    int error = ok ? 0 : (errno ? errno : EIO);
    if (std::fclose(f) && !error) error = errno;
    if (!error && std::rename(tmp.c_str(), dest.c_str())) error = errno;
    if (error) { storage::writeFailed(error); std::remove(tmp.c_str()); }
    else storage::writeSucceeded();
    return !error;
  }
};
