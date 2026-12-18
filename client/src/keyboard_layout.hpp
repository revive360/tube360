#pragma once
// As fileiras do teclado da tela (busca): quatro de dez teclas, no idioma do teclado e no layout escolhido nas Configurações.
// ABC é o padrão de sempre (i18n Keyboard1..4); QWERTY põe as letras onde o teclado do computador as tem. O árabe só tem um layout.
#include <array>
#include <string>
#include "i18n.hpp"

namespace keyboard {
enum class Layout { ABC, QWERTY };
inline const char* name(Layout layout) { return layout == Layout::QWERTY ? "qwerty" : "abc"; }
inline Layout parse(const std::string& value) { return value == "qwerty" ? Layout::QWERTY : Layout::ABC; }  // ausente ou inválido: ABC

// `lang` é o idioma do TECLADO (i18n::keyboardLanguage), não o da interface. QWERTY mantém o conjunto de teclas do ABC
// (letras, dígitos, & - ' . e o ç ou ñ do idioma), só em outra ordem; os dígitos sobem para a primeira fileira, como no computador.
inline std::array<const char*, 4> rows(i18n::Lang lang, Layout layout) {
  using K = i18n::Key;
  if (layout == Layout::QWERTY && lang != i18n::Lang::AR) {
    static const std::array<const char*, 4> latin = {"1234567890", "qwertyuiop", "asdfghjkl&", "zxcvbnm-'."};
    static const std::array<const char*, 4> portuguese = {"1234567890", "qwertyuiop", "asdfghjklç", "zxcvbnm-'."};
    static const std::array<const char*, 4> spanish = {"1234567890", "qwertyuiop", "asdfghjklñ", "zxcvbnm-'."};
    return lang == i18n::Lang::PT ? portuguese : lang == i18n::Lang::ES ? spanish : latin;
  }
  return {i18n::get(lang, K::Keyboard1), i18n::get(lang, K::Keyboard2), i18n::get(lang, K::Keyboard3), i18n::get(lang, K::Keyboard4)};
}
}  // namespace keyboard
