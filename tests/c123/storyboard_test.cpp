// C2 prévia ao buscar: parsing do spec do storyboard, conta do quadrinho e cache/pedidos. Dados sintéticos, sem SDL.
#include "../../client/src/yt/storyboard.hpp"
#include "../../client/src/storyboard_preview.hpp"
#include <cassert>
#include <cstdio>

static int checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { std::printf("FALHOU %s:%d: %s\n", __FILE__, __LINE__, #x); return 1; } } while (0)

static int testStoryboard() {
  const std::string spec = "https://i.ytimg.com/sb/ABC/storyboard3_L$L/$N.jpg?sqp=XYZ"
      "|48#27#100#10#10#0#default#rs$A1|80#45#100#10#10#0#M$M#rs$B2|160#90#120#5#5#10000#M$M#rs$C3|320#180#120#5#5#10000#M$M#rs$D4";
  yt::Storyboard b;
  CHECK(yt::parseStoryboard(spec, 1200, b));
  CHECK(b.levels.size() == 4);
  CHECK(b.levels[2].width == 160 && b.levels[2].perSheet() == 25 && b.levels[2].sheets() == 5);
  CHECK(b.pick(160) == 2 && b.pick(1) == 0 && b.pick(5000) == 3 && b.pick(100) == 2);
  // interval 0 reparte a duração pelos quadros (nível 0: 100 quadros em 1200 s = 12 s cada)
  auto t0 = b.locate(0, 0); CHECK(t0.index == 0 && t0.sheet == 0 && t0.col == 0 && t0.row == 0);
  auto t1 = b.locate(0, 125); CHECK(t1.index == 10 && t1.sheet == 0 && t1.row == 1 && t1.col == 0);
  auto t2 = b.locate(0, 99999); CHECK(t2.index == 99 && t2.col == 9 && t2.row == 9);
  // com intervalo explícito: 10 s por quadro; 25 quadros por folha = 250 s
  auto t3 = b.locate(2, 260); CHECK(t3.index == 26 && t3.sheet == 1 && t3.col == 1 && t3.row == 0);
  auto t4 = b.locate(2, -5); CHECK(t4.index == 0);
  auto t5 = b.locate(2, 5000); CHECK(t5.index == 119 && t5.sheet == 4);
  CHECK(b.sheetUrl(2, 3) == "https://i.ytimg.com/sb/ABC/storyboard3_L2/M3.jpg?sqp=XYZ&sigh=rs$C3");
  CHECK(b.sheetUrl(0, 0) == "https://i.ytimg.com/sb/ABC/storyboard3_L0/default.jpg?sqp=XYZ&sigh=rs$A1");
  // spec inválido
  yt::Storyboard bad;
  CHECK(!yt::parseStoryboard("", 100, bad));
  CHECK(!yt::parseStoryboard("http://i.ytimg.com/sb/x/$L/$N.jpg|160#90#10#5#5#1000#default#s", 100, bad));
  CHECK(!yt::parseStoryboard("https://evil.example/sb/x/$L/$N.jpg|160#90#10#5#5#1000#default#s", 100, bad));
  CHECK(!yt::parseStoryboard("https://i.ytimg.com.evil.example/sb/x/$L/$N.jpg|160#90#10#5#5#1000#default#s", 100, bad));
  CHECK(!yt::parseStoryboard("https://user@i.ytimg.com/sb/x/$L/$N.jpg|160#90#10#5#5#1000#default#s", 100, bad));
  CHECK(!yt::parseStoryboard("https://i.ytimg.com/sb/x/$L/$N.jpg|160#90#0#5#5#1000#default#s", 100, bad));
  CHECK(!yt::parseStoryboard("https://i.ytimg.com/sb/x/$L/$N.jpg|160#90#10#0#5#1000#default#s", 100, bad));
  CHECK(!yt::parseStoryboard("https://i.ytimg.com/sb/x/$L/$N.jpg|abc#90#10#5#5#1000#default#s", 100, bad));
  CHECK(!yt::parseStoryboard("https://i.ytimg.com/sb/x/$L/$N.jpg|160#90#10#5#5", 100, bad));
  // o host vale na URL final: $N vem do spec e não pode trazer o host para dentro do que a base já aprovou
  CHECK(!yt::parseStoryboard("https://$N/sb/x.jpg|160#90#10#5#5#1000#evil.example#s", 100, bad));
  CHECK(!yt::parseStoryboard("https://evil.example/steal?.ytimg.com/sb/$L/$N.jpg|160#90#10#5#5#1000#default#s", 100, bad));
  CHECK(!yt::parseStoryboard("https://$N.ytimg.com/sb/x.jpg|160#90#10#5#5#1000#evil.example/#s", 100, bad));
  CHECK(yt::parseStoryboard("https://$N.ytimg.com/sb/x.jpg|160#90#10#5#5#1000#i#s", 100, bad));
  // um nível ruim no meio não derruba os outros; o $L continua sendo o índice original
  yt::Storyboard mixed;
  CHECK(yt::parseStoryboard("https://i.ytimg.com/sb/x/L$L/$N.jpg|zzz|160#90#10#5#5#1000#default#s9", 100, mixed));
  CHECK(mixed.levels.size() == 1 && mixed.levels[0].url == "https://i.ytimg.com/sb/x/L1/default.jpg?sigh=s9");
  return 0;
}

static int testPreviewCache() {
  using namespace storyboard;
  SheetCache c;
  CHECK(c.find(4) < 0 && c.victim(100) == 0);
  c.put(0, 4, 10); c.put(1, 5, 11); c.put(2, 6, 12);
  CHECK(c.find(5) == 1);
  CHECK(c.victim(12) < 0);           // todas desenhadas há menos de 3 quadros: a GPU ainda pode estar lendo
  CHECK(c.victim(13) == 0);          // a menos usada que já pode sair
  c.touch(0, 20); CHECK(c.victim(20) == 1);
  CHECK(c.victim(40) == 1);
  Requests r;
  const uint64_t g0 = r.generation;
  CHECK(r.want(7, false, 1000));       // pede
  CHECK(!r.want(7, false, 1010));      // já em andamento: não repete
  CHECK(!r.want(8, true, 1020) && r.wanted == 8);  // folha já na GPU: não baixa
  CHECK(r.want(9, false, 1030));       // o pedido mais novo substitui
  r.arrived(9); CHECK(r.want(9, false, 1040));     // chegou e não está residente (descartada): pede de novo
  r.failed(9, 2000); CHECK(!r.want(9, false, 4000) && r.want(9, false, 5001));  // falha espera 3 s
  r.cancel();                           // o usuário soltou o botão
  CHECK(!r.current(g0) && r.current(r.generation) && r.wanted < 0 && r.inFlight < 0);
  return 0;
}

int main() {
  if (int e = testStoryboard()) return e;
  if (int e = testPreviewCache()) return e;
  std::printf("c2 storyboard: %d verificacoes ok\n", checks);
  return 0;
}
