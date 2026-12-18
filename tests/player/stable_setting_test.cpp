// Chave `stable_volume` do settings.txt: ausente, vazia ou inválida = ligado; "off" desliga; grava e relê.
#include "../../client/src/settings.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <string>
#include <sys/stat.h>
static Settings loadWith(const std::string& dir, const char* content) {
  std::ofstream(dir + "settings.txt", std::ios::trunc) << content;
  Settings s; s.load(dir); return s;
}
int main(int, char** argv) {
  std::string dir = std::string(argv[1]) + "/"; mkdir(argv[1], 0700);
  assert(Settings{}.stableVolume);                                          // padrão
  assert(loadWith(dir, "lang=pt\n").stableVolume);                          // chave ausente
  assert(loadWith(dir, "stable_volume=on\n").stableVolume);
  assert(!loadWith(dir, "stable_volume=off\n").stableVolume);
  assert(loadWith(dir, "stable_volume=\n").stableVolume);                   // vazia
  assert(loadWith(dir, "stable_volume=banana\n").stableVolume);             // inválida
  assert(loadWith(dir, "stable_volume=0\n").stableVolume);                  // só "off" desliga
  assert(loadWith(dir, "").stableVolume);                                   // arquivo vazio: padrão ligado
  Settings s; s.stableVolume = false; assert(s.save(dir));
  Settings back; back.load(dir); assert(!back.stableVolume);                // relê o que gravou
  s.stableVolume = true; assert(s.save(dir)); back.load(dir); assert(back.stableVolume);
  std::remove((dir + "settings.txt").c_str());
  std::puts("PASS stable volume setting");
}
