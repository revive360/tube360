// C1 capítulos: parsing da descrição e navegação da lista. Dados sintéticos, sem SDL.
#include "../../client/src/yt/chapters.hpp"
#include "../../client/src/chapters.hpp"
#include <cassert>
#include <cstdio>

static int checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { std::printf("FALHOU %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

static int testChapters() {
  using yt::chaptersFromDescription;
  { // forma comum
    auto c = chaptersFromDescription("Intro do video\n0:00 Abertura\n1:30 Primeiro tema\n05:45 - Segundo tema\n1:02:03 Final\nlink https://x.example", 4000);
    CHECK(c.size() == 4);
    CHECK(c[0].start == 0 && c[0].title == "Abertura");
    CHECK(c[1].start == 90 && c[1].title == "Primeiro tema");
    CHECK(c[2].start == 345 && c[2].title == "Segundo tema");
    CHECK(c[3].start == 3723 && c[3].title == "Final");
  }
  { // marcadores, parênteses e travessão
    auto c = chaptersFromDescription("- 00:00 Um\n* (01:00) Dois\n[02:00] \xE2\x80\x93 Tres\n", 300);
    CHECK(c.size() == 3 && c[1].title == "Dois" && c[2].title == "Tres");
  }
  { // regras do YouTube: começa em 0:00, mínimo de três, 10 s entre eles
    CHECK(chaptersFromDescription("0:05 A\n1:00 B\n2:00 C", 300).empty());
    CHECK(chaptersFromDescription("0:00 A\n1:00 B", 300).empty());
    CHECK(chaptersFromDescription("0:00 A\n0:05 B\n1:00 C", 300).empty());
    CHECK(chaptersFromDescription("0:00 A\n2:00 B\n1:00 C", 300).empty());  // fora de ordem
  }
  { // tempo grudado no texto, número solto e duração menor que o último capítulo
    CHECK(chaptersFromDescription("0:00A\n1:00 B\n2:00 C", 300).empty());
    CHECK(chaptersFromDescription("100 coisas\n2024 foi bom\n12:34", 0).empty());
    auto c = chaptersFromDescription("0:00 A\n1:00 B\n2:00 C\n9:00 D", 200);  // D passa do fim e sai
    CHECK(c.size() == 3);
    CHECK(chaptersFromDescription("0:00 A\n1:00 B\n1:55 C", 120).empty());   // C a menos de 10 s do fim sai e sobram dois
  }
  { // título longo cortado em fronteira de caractere UTF-8, linhas CRLF
    std::string longTitle; for (int i = 0; i < 80; ++i) longTitle += "\xC3\xA7\xC3\xA3";
    auto c = chaptersFromDescription("0:00 " + longTitle + "\r\n1:00 B\r\n2:00 C\r\n", 300);
    CHECK(c.size() == 3 && c[0].title.size() <= 94 && c[0].title.substr(c[0].title.size() - 3) == "...");
    for (size_t i = 0; i + 3 < c[0].title.size();) { unsigned char b = c[0].title[i]; CHECK(b < 0x80 || b >= 0xC0); i += b < 0x80 ? 1 : 2; }
  }
  { // NBSP depois do tempo, RLM e emoji antes, minutos acima de 59
    auto c = chaptersFromDescription("\xE2\x80\x8F" "0:00\xC2\xA0" "Abertura\n\xF0\x9F\x8E\xAC 1:00 Meio\n2:00 Fim\n", 0);
    CHECK(c.size() == 3 && c[0].title == "Abertura" && c[1].title == "Meio" && c[1].start == 60);
    auto d = chaptersFromDescription("0:00 A\n30:00 B\n75:30 C\n", 0);
    CHECK(d.size() == 3 && d[2].start == 4530);
    CHECK(chaptersFromDescription("0:00 A\n1:75:00 B\n2:00 C", 0).empty());
  }
  { // lista de navegação
    chapters::List l; l.set("v", {{0, "A"}, {60, "B"}, {120, "C"}, {180, "D"}, {240, "E"}, {300, "F"}, {360, "G"}, {420, "H"}});
    CHECK(l.available());
    CHECK(chapters::at(l.marks, 0) == 0 && chapters::at(l.marks, 119.9) == 1 && chapters::at(l.marks, 120) == 2 && chapters::at(l.marks, 9999) == 7);
    l.open(130); CHECK(l.sel == 2 && l.top == 0);
    l.move(1); l.move(1); l.move(1); l.move(1); CHECK(l.sel == 6 && l.top == 2);
    l.move(5); CHECK(l.sel == 7 && l.top == 2);
    l.move(-20); CHECK(l.sel == 0 && l.top == 0);
    l.sel = 7; CHECK(l.target(430) == 420 && l.target(422) == 419);  // nunca nos últimos 3 s
    chapters::List none; none.set("v", {{0, "A"}, {60, "B"}}); CHECK(!none.available());
  }
  return 0;
}

int main() {
  if (int e = testChapters()) return e;
  std::printf("c1 capitulos: %d verificacoes ok\n", checks);
  return 0;
}
