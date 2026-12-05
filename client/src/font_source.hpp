#pragma once
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// Cópia embutida das fontes (client/fonts.cmake). Fraca: bancadas que incluem gfx.hpp sem o arquivo gerado seguem sem reserva.
extern "C" const unsigned char* tube360_embedded_font(const char* name, size_t* size) __attribute__((weak));

namespace fontsrc {
inline bool validHeader(const unsigned char h[4]) {
  return (!h[0] && h[1] == 1 && !h[2] && !h[3]) || !std::memcmp(h, "OTTO", 4);
}
// A reserva só existe se foi linkada; XT_NO_EMBEDDED_FONTS=1 (só no PC) a desliga para provar a tela de erro de fontes.
inline const unsigned char* embedded(const char* name, size_t* size) {
#ifndef __XSDK__
  if (const char* off = std::getenv("XT_NO_EMBEDDED_FONTS")) if (off[0] == '1') return nullptr;
#endif
  size_t unused = 0;
  return tube360_embedded_font ? tube360_embedded_font(name, size ? size : &unused) : nullptr;
}
// O arquivo ao lado do xex tem prioridade; ausente, ilegível ou com cabeçalho inválido, vale a cópia embutida. false se nenhuma serve.
inline bool load(const std::string& dir, const char* name, std::vector<unsigned char>& data, bool* fromEmbedded = nullptr) {
  if (fromEmbedded) *fromEmbedded = false;
  if (FILE* f = std::fopen((dir + name).c_str(), "rb")) {
    std::fseek(f, 0, SEEK_END); long n = std::ftell(f); std::fseek(f, 0, SEEK_SET);
    if (n >= 12 && n <= 16 * 1024 * 1024) {
      data.resize((size_t)n);
      bool ok = std::fread(data.data(), 1, data.size(), f) == data.size() && validHeader(data.data());
      std::fclose(f);
      if (ok) return true;
    } else std::fclose(f);
  }
  size_t size = 0;
  const unsigned char* bytes = embedded(name, &size);
  if (!bytes) { data.clear(); return false; }
  data.assign(bytes, bytes + size);
  if (fromEmbedded) *fromEmbedded = true;
  return true;
}
}
