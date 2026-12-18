#pragma once
// Entrada de texto físico na busca: a fila de teclas do XAM (chatpad do controle, teclado USB; lida por input_xam.hpp) e o texto do SDL (teclado do PC)
// viram eventos de edição da consulta. Puro (sem SDL nem xsdk): tests/keyboard compila este arquivo sozinho.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace textinput {

// Espelho de INPUT_KEYSTROKE (xsdk/kernel.h): `unicode` é uma unidade UTF-16; já vem com Shift/acento aplicados pelo XAM.
struct Keystroke { uint16_t virtualKey = 0, unicode = 0, flags = 0; uint8_t user = 0, hid = 0; };
constexpr uint16_t KEYUP = 0x0002;  // XINPUT_KEYSTROKE_KEYUP (KEYDOWN 0x1 e REPEAT 0x4 valem como tecla pressionada)
constexpr uint16_t VK_BACK = 0x08, VK_RETURN = 0x0D, VK_ESCAPE = 0x1B, VK_SPACE = 0x20;
constexpr size_t MAX_QUERY = 256;  // bytes; o mesmo teto da consulta no teclado da tela

enum class Kind { Insert, Backspace, Submit, Back };
struct Key { Kind kind = Kind::Insert; std::string text; };

// Caractere que pode ir à caixa de busca: sem controle, sem substituto UTF-16, sem uso privado (teclas especiais do chatpad).
inline bool printable(uint32_t cp) {
  return cp >= 0x20 && cp != 0x7F && !(cp >= 0x80 && cp <= 0x9F) && !(cp >= 0xD800 && cp <= 0xF8FF) && cp != 0xFFFE && cp != 0xFFFF && cp <= 0x10FFFF;
}

inline std::string utf8(uint32_t cp) {
  std::string out;
  if (cp < 0x80) out += char(cp);
  else if (cp < 0x800) { out += char(0xC0 | cp >> 6); out += char(0x80 | (cp & 0x3F)); }
  else if (cp < 0x10000) { out += char(0xE0 | cp >> 12); out += char(0x80 | ((cp >> 6) & 0x3F)); out += char(0x80 | (cp & 0x3F)); }
  else { out += char(0xF0 | cp >> 18); out += char(0x80 | ((cp >> 12) & 0x3F)); out += char(0x80 | ((cp >> 6) & 0x3F)); out += char(0x80 | (cp & 0x3F)); }
  return out;
}

// Uma tecla do XAM. Letras, números, símbolos e acentos vêm do `unicode`; Backspace, Enter e Esc, do `virtual_key`.
// Soltar a tecla, botão do controle (VK_PAD_*, 0x58xx) e qualquer outra tecla não são texto: nullopt.
inline std::optional<Key> fromKeystroke(const Keystroke& k) {
  if (k.flags & KEYUP) return std::nullopt;
  if (printable(k.unicode)) return Key{Kind::Insert, utf8(k.unicode)};
  if (k.virtualKey == VK_BACK) return Key{Kind::Backspace, {}};
  if (k.virtualKey == VK_RETURN) return Key{Kind::Submit, {}};
  if (k.virtualKey == VK_ESCAPE) return Key{Kind::Back, {}};
  if (k.virtualKey == VK_SPACE) return Key{Kind::Insert, " "};
  return std::nullopt;
}

// Anexa texto à consulta: sem caractere de controle e sem passar de MAX_QUERY bytes (o que não cabe inteiro não entra).
inline bool insert(std::string& query, const std::string& text) {
  std::string clean;
  for (unsigned char c : text) if (c >= 0x20 && c != 0x7F) clean += char(c);
  if (clean.empty() || query.size() + clean.size() > MAX_QUERY) return false;
  query += clean;
  return true;
}

// Apaga o último caractere (UTF-8: volta até o primeiro byte dele).
inline bool backspace(std::string& query) {
  if (query.empty()) return false;
  size_t i = query.size() - 1;
  while (i && ((unsigned char)query[i] & 0xC0) == 0x80) --i;
  query.resize(i);
  return true;
}

class Queue {
 public:
  void push(Key key) { if (keys_.size() < 64) keys_.push_back(std::move(key)); }
  bool any() const { return !keys_.empty(); }
  std::vector<Key> take() { return std::exchange(keys_, {}); }
  void clear() { keys_.clear(); }
 private:
  std::vector<Key> keys_;
};

struct Result {
  bool edited = false, submit = false, back = false;  // submit/back: o resto da fila ficou sem efeito (a tela vai mudar)
};

// Aplica a fila à consulta. Com a busca inativa (`active` falso) nada é tocado e a fila é descartada: teclas do chatpad que
// chegam na Home, no player ou com um painel aberto não podem fazer nada.
inline Result apply(const std::vector<Key>& keys, std::string& query, bool active) {
  Result r;
  if (!active) return r;
  for (const Key& key : keys) {
    switch (key.kind) {
      case Kind::Insert: r.edited |= insert(query, key.text); break;
      case Kind::Backspace: r.edited |= backspace(query); break;
      case Kind::Submit: r.submit = true; return r;
      case Kind::Back: r.back = true; return r;
    }
  }
  return r;
}

// A leitura da fila do XAM (qual chamada, log, remote) mora em input_xam.hpp.

}  // namespace textinput
