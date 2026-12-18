// Poda de preenchimento (client/src/fill_cull.hpp): só sai da lista o que um retângulo opaco de alfa 1 desenhado depois cobre por inteiro.
// Bancada pura: tipos de vértice e comando falsos com os mesmos campos de gfx::Vtx e gfx::Cmd. O app de verdade (pixel a pixel) é o tests/fill/run.py.
#include "fill_cull.hpp"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <iostream>

struct Vtx { float x, y, u, v, r, g, b, a; };
enum Pipe { SHAPE, IMAGE, TEXT, VIDEO, ISLAND };
struct Cmd { Pipe pipe; unsigned long long set; float params[4]; uint32_t first, count; uint32_t sc[4]; };
struct List { std::vector<Vtx> v; std::vector<Cmd> c; };
const unsigned long long WHITE = 7, TEX = 9;
int checks = 0;
void check(bool ok, const char* what) { ++checks; if (!ok) { std::cerr << "FAIL " << what << '\n'; std::exit(1); } }

// O mesmo que gfx::quad() com a transformação escala/inset já aplicada: params em unidades de desenho, vértices em pixels.
void quad(List& l, Pipe p, unsigned long long set, float pw, float ph, float rad, float feather, float x, float y, float w, float h, float r, float g, float b, float a,
          float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1) {
  Vtx q[6] = {{x, y, u0, v0, r, g, b, a}, {x + w, y, u1, v0, r, g, b, a}, {x + w, y + h, u1, v1, r, g, b, a}, {x, y, u0, v0, r, g, b, a}, {x + w, y + h, u1, v1, r, g, b, a}, {x, y + h, u0, v1, r, g, b, a}};
  const float prm[4] = {pw, ph, rad, feather};
  bool merge = !l.c.empty() && l.c.back().pipe == p && l.c.back().set == set && !std::memcmp(l.c.back().params, prm, 16) && l.c.back().first + l.c.back().count == l.v.size();
  if (!merge) l.c.push_back({p, set, {pw, ph, rad, feather}, (uint32_t)l.v.size(), 0, {0, 0, 0, 0}});
  for (auto& vt : q) l.v.push_back(vt);
  l.c.back().count += 6;
}
// Retângulo de gfx::rect() em tela de `fw` x `fh` com `px` pixels por unidade de desenho.
void rect(List& l, float px, float x, float y, float w, float h, float r, float g, float b, float a, float rad = 0, float feather = 1) {
  quad(l, SHAPE, WHITE, w, h, rad, feather, x * px, y * px, w * px, h * px, r, g, b, a);
}
void text(List& l, float x, float y, float w, float h) { quad(l, TEXT, TEX, 1, 0, 0, 0, x, y, w, h, 1, 1, 1, 1); }
unsigned live(const List& l) { unsigned n = 0; for (auto& c : l.c) n += c.count; return n; }
fillcull::Result run(List& l, float fw, float fh) { return fillcull::run(l.c, l.v, (int)SHAPE, WHITE, fw, fh); }

int main() {
  // 1. Player em 720p: fundo, preto na tela (unidade) e preto em pixel cru: tudo antes do último que cobre a tela sai, ele vira a limpeza.
  {
    List l;
    rect(l, 1, 0, 0, 1280, 720, .043f, .043f, .055f, 1);
    rect(l, 1, 0, 0, 1280, 720, 0, 0, 0, 1);
    rect(l, 1, 0, 0, 1280, 720, 0, 0, 0, 1);
    text(l, 100, 100, 50, 20);   // depois da cobertura: fica
    auto r = run(l, 1280, 720);
    check(r.cover && r.clear[0] == 0 && r.clear[2] == 0, "cobertura vira limpeza preta");
    check(live(l) == 6, "só o texto depois da cobertura sobra");
    check(l.c.size() == 1 && l.c[0].pipe == TEXT, "o draw que sobra é o do texto");
  }
  // 2. Em 1080p o retângulo em unidades (1,5 px por unidade) tem borda esfumada: NÃO é cobertura (o pixel da borda mistura com o que havia).
  {
    List l;
    rect(l, 1.5f, 0, 0, 1280, 720, .043f, .043f, .055f, 1);
    text(l, 100, 100, 50, 20);
    auto r = run(l, 1920, 1080);
    check(!r.cover, "1080p em unidades não é cobertura");
    check(live(l) == 12, "nada some");
  }
  // 3. Mesmo retângulo em pixel cru em 1080p (1 px por unidade): cobre.
  {
    List l;
    rect(l, 1.5f, 0, 0, 1280, 720, .043f, .043f, .055f, 1);
    rect(l, 1, 0, 0, 1920, 1080, 0, 0, 0, 1);
    auto r = run(l, 1920, 1080);
    check(r.cover && live(l) == 6 && l.c.size() == 1 && l.v[l.c[0].first].r == 0, "pixel cru cobre e leva o fundo junto; sem nada depois, ela fica (render pass nunca vazio)");
  }
  // 4. Painel opaco grande (60% da tela): esconde o texto e a imagem que ficam dentro; o que passa da borda, ou toca a faixa de 1 px, fica.
  {
    List l;
    text(l, 500, 100, 100, 30);       // dentro
    text(l, 1200, 100, 100, 30);      // passa da borda direita do painel (x 150..1230)
    text(l, 150, 100, 40, 30);        // encosta na borda esquerda: dentro da folga, fica
    text(l, 160, 100, 40, 30);        // 10 px da borda: some
    text(l, 500, 665, 100, 18);       // 4 px além da caixa interna embaixo (a folga é de 1,5 px): fica
    quad(l, IMAGE, TEX, 1, 0, 0, 1, 700, 300, 200, 120, 1, 1, 1, 1);   // dentro
    rect(l, 1, 150, 40, 1080, 640, .09f, .09f, .11f, 1);
    auto r = run(l, 1280, 720);
    check(!r.cover && r.occluders == 1, "painel é oclusor, não cobertura");
    unsigned t = 0, im = 0;
    for (auto& c : l.c) { if (c.pipe == TEXT) t += c.count; if (c.pipe == IMAGE) im += c.count; }
    check(im == 0, "imagem dentro do painel some");
    check(t == 18, "dos 5 textos sobram os 3 que passam da borda, encostam ou saem da caixa interna");
  }
  // 5. O painel precisa ser opaco E esfumado <= 1: com alfa 0,9 ou sombra (esfumado 24) nada some.
  {
    for (int variant = 0; variant < 2; ++variant) {
      List l;
      text(l, 500, 300, 100, 30);
      if (variant == 0) rect(l, 1, 100, 40, 1000, 640, 0, 0, 0, .9f);
      else rect(l, 1, 100, 40, 1000, 640, 0, 0, 0, 1, 0, 24);
      run(l, 1280, 720);
      check(live(l) == 12, variant == 0 ? "alfa 0,9 não esconde" : "esfumado 24 não esconde");
    }
  }
  // 6. Só esconde o que veio ANTES: o texto desenhado depois do painel fica.
  {
    List l;
    rect(l, 1, 100, 40, 1000, 640, 0, 0, 0, 1);
    text(l, 500, 300, 100, 30);
    run(l, 1280, 720);
    check(live(l) == 12, "o que vem depois do painel fica");
  }
  // 7. Canto arredondado: a caixa interna recua pelo raio; um texto que cabe na caixa cheia mas cai no canto vazio do arco fica.
  {
    List l;
    text(l, 105, 45, 20, 20);   // canto de cima à esquerda do painel, junto do arco de raio 60
    rect(l, 1, 100, 40, 1000, 640, 0, 0, 0, 1, 60);
    run(l, 1280, 720);
    check(live(l) == 12, "canto do arco fica");
  }
  // 8. Pequeno não vale como oclusor (custaria mais que esconde).
  {
    List l;
    text(l, 110, 110, 20, 20);
    rect(l, 1, 100, 100, 100, 100, 0, 0, 0, 1);
    auto r = run(l, 1280, 720);
    check(r.occluders == 0 && live(l) == 12, "retângulo pequeno não poda");
  }
  // 9. Faixa SD com margem: o retângulo em unidades que não toca a borda da tela não é cobertura.
  {
    List l;
    rect(l, .5f, 0, 0, 1280, 720, .043f, .043f, .055f, 1);   // 640x360 numa tela 640x480
    auto r = run(l, 640, 480);
    check(!r.cover, "retângulo menor que a tela não cobre");
  }
  // 10. Medida: pixels e draws somam a área recortada à tela, por pipeline.
  {
    List l;
    rect(l, 1, -100, -100, 200, 200, 0, 0, 0, 1);   // metade de 100x100 dentro da tela de 1280x720 = 10.000 px
    text(l, 0, 0, 10, 10);
    auto s = fillcull::measure(l.c, l.v, 1280, 720);
    check(std::abs(s.px - 10100) < 1, "área recortada à tela");
    check(s.draws == 2 && std::abs(s.byPipe[SHAPE] - 10000) < 1 && std::abs(s.byPipe[TEXT] - 100) < 1, "draws e pixels por pipeline");
  }
  // 11. Comando recortado (a faixa de borda do fundo): não vale como oclusor, e a medida só conta o recorte.
  {
    List l;
    text(l, 500, 300, 100, 30);
    rect(l, 1, 100, 40, 1000, 640, 0, 0, 0, 1);
    l.c.back().sc[0] = 100; l.c.back().sc[1] = 40; l.c.back().sc[2] = 10; l.c.back().sc[3] = 20;
    auto r = run(l, 1280, 720);
    check(r.occluders == 0 && live(l) == 12, "oclusor recortado não poda");
    auto s = fillcull::measure(l.c, l.v, 1280, 720);
    check(std::abs(s.byPipe[SHAPE] - 200) < 1, "a medida do comando recortado é a do recorte");
  }
  // 12. Só shape.frag com a textura branca é opaco por construção: imagem grande (params de gfx::image, uv 0..1, tinta de alfa 1) pode ter texel
  // transparente, e SHAPE com outra textura também; nenhum dos dois esconde nada.
  {
    for (int variant = 0; variant < 3; ++variant) {
      List l;
      text(l, 500, 300, 100, 30);
      if (variant == 0) quad(l, IMAGE, TEX, 1000, 640, 0, 1, 100, 40, 1000, 640, 1, 1, 1, 1);
      else if (variant == 1) quad(l, IMAGE, WHITE, 1000, 640, 0, 1, 100, 40, 1000, 640, 1, 1, 1, 1);   // image.frag, não shape.frag
      else quad(l, SHAPE, TEX, 1000, 640, 0, 1, 100, 40, 1000, 640, 0, 0, 0, 1);
      auto r = run(l, 1280, 720);
      check(r.occluders == 0 && live(l) == 12, variant == 0 ? "imagem grande não esconde" : variant == 1 ? "IMAGE com a textura branca não esconde" : "SHAPE com outra textura não esconde");
    }
  }
  // 13. Escala diferente em x e y (Formato da tela esticado, ex. 1280x1024: 1 px por unidade em x, 1,42 em y): a borda de cima e de baixo
  // esfuma, então não é cobertura; e a folga da caixa interna usa a escala MAIOR (2 px por unidade em y: 0,5 x 2 + 1 = 2 px).
  {
    List l;
    quad(l, SHAPE, WHITE, 1280, 720, 0, 1, 0, 0, 1280, 1024, 0, 0, 0, 1);
    auto r = run(l, 1280, 1024);
    check(!r.cover, "esticado só em y não é cobertura");
    List m;
    text(m, 101.75f, 300, 100, 20);   // 1,75 px da borda esquerda: dentro da folga de 2 px, fica
    text(m, 500, 300, 100, 20);       // no miolo: some
    quad(m, SHAPE, WHITE, 1000, 300, 0, 1, 100, 40, 1000, 600, 0, 0, 0, 1);
    run(m, 1280, 720);
    check(live(m) == 12, "folga pela escala maior");
  }
  // 14. Esfumado entre 1 e 2 (borda de 1,25 unidade) não é opaco.
  {
    List l;
    text(l, 500, 300, 100, 30);
    rect(l, 1, 100, 40, 1000, 640, 0, 0, 0, 1, 0, 1.25f);
    run(l, 1280, 720);
    check(live(l) == 12, "esfumado 1,25 não esconde");
  }
  std::cout << "fill-cull-test " << checks << " checks passed\n";
}
