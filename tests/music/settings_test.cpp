// Chaves novas da Música: ausente ou inválida cai no padrão; as válidas voltam do disco como foram salvas.   tests/music/run.py settings
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unistd.h>
#include "settings.hpp"
static int failures = 0;
#define CHECK(c, ...) do { if (!(c)) { ++failures; std::printf("FAIL %s:%d %s  ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::puts(""); } } while (0)
static Settings with(const std::string& dir, const std::string& text) {
  FILE* f = std::fopen((dir + "settings.txt").c_str(), "w"); std::fputs(text.c_str(), f); std::fclose(f);
  Settings s; s.load(dir); return s;
}
int main() {
  char tmpl[] = "/tmp/music-settings-XXXXXX"; std::string dir = std::string(mkdtemp(tmpl)) + "/";
  Settings none = with(dir, "lang=pt\n");
  CHECK(none.musicSpeed == 1 && none.crossfade == 0 && none.musicQuality == 0, "defaults: %.1f %d %d", none.musicSpeed, none.crossfade, none.musicQuality);
  for (double v : {.5, .8, 1.0, 1.2, 1.5, 1.8, 2.0, 2.5, 3.0}) {
    Settings s; s.musicSpeed = v; s.crossfade = 5; s.musicQuality = 1; CHECK(s.save(dir), "save");
    Settings back; back.load(dir);
    CHECK(back.musicSpeed == v && back.crossfade == 5 && back.musicQuality == 1, "roundtrip %.1f -> %.1f %d %d", v, back.musicSpeed, back.crossfade, back.musicQuality);
  }
  Settings high = with(dir, "music_quality=high\ncrossfade=8\nmusic_speed=0.5\n");
  CHECK(high.musicQuality == 2 && high.crossfade == 8 && high.musicSpeed == .5, "high/8/0.5");
  for (const char* bad : {"music_speed=1.1\n", "music_speed=4\n", "music_speed=abc\n", "music_speed=\n", "music_speed=2.5x\n", "music_speed=0\n", "music_speed=-1\n"})
    CHECK(with(dir, bad).musicSpeed == 1, "invalid speed '%s' falls back to 1x", bad);
  for (const char* bad : {"crossfade=9\n", "crossfade=-1\n", "crossfade=abc\n", "crossfade=\n", "crossfade=2.5\n", "crossfade=100\n"})
    CHECK(with(dir, bad).crossfade == 0, "invalid crossfade '%s' falls back to off", bad);
  for (const char* bad : {"music_quality=ultra\n", "music_quality=\n", "music_quality=1\n"})
    CHECK(with(dir, bad).musicQuality == 0, "invalid quality '%s' falls back to Automatic", bad);
  CHECK(with(dir, "music_quality=low\n").musicQuality == 1, "low");
  std::string cleanup = "rm -rf '" + dir + "'"; std::system(cleanup.c_str());
  std::puts(failures ? "FAIL settings" : "PASS settings: music_speed, crossfade e music_quality (padrão quando ausente ou inválida)");
  return failures ? 1 : 0;
}
