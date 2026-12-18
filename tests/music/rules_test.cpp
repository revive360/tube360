// Regras da Música que a tela aplica (client/src/music_rules.hpp), com a mesma conta do app.   tests/music/run.py rules
// Cada bloco repete o cenário da revisão adversarial e confere o resultado; o "antes" é a regra que o app tinha e que errava.
#include <cstdio>
#include <string>
#include <vector>
#include "music_rules.hpp"
static int failures = 0;
#define CHECK(c, ...) do { if (!(c)) { ++failures; std::printf("FAIL %s:%d %s  ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::puts(""); } } while (0)
struct Ep { std::string type, id, channel; };
int main() {
  // D1: velocidade da Música não vaza para o vídeo comum
  { double legacy = 1.5;   // antes: `else if (!videoSpeed(pl.speed)) pl.speed = 1`, e 1,5x é degrau das duas escadas
    if (!audio::videoSpeed(legacy)) legacy = 1;
    CHECK(legacy == 1.5, "o app antigo levava o 1,5x do podcast para o vídeo (%.2f)", legacy);
    musicrules::SpeedMemory m; double speed = 1;
    speed = m.at(false, speed, 1.5); CHECK(speed == 1, "vídeo abre a 1x (%.2f)", speed);
    speed = 1.25;                                   // a pessoa escolhe 1,25x no painel do vídeo
    speed = m.at(true, speed, 1.5); CHECK(speed == 1.5, "podcast abre a 1,5x (%.2f)", speed);
    speed = m.at(true, speed, 2.0); CHECK(speed == 2.0, "outra faixa a 2x (%.2f)", speed);
    speed = m.at(false, speed, 2.0); CHECK(speed == 1.25, "o vídeo volta à velocidade que tinha antes da Música (%.2f)", speed);
    speed = m.at(false, speed, 2.0); CHECK(speed == 1.25, "e fica nela entre vídeos (%.2f)", speed);
    musicrules::SpeedMemory n; speed = n.at(true, 3.0, 2.5); speed = n.at(false, speed, 2.5); CHECK(speed == 1, "degrau fora do vídeo cai em 1x (%.2f)", speed);
  }
  // D2: a opção Alta não existe e uma Alta guardada vale Automática
  { auto c = musicrules::qualityChoices();
    CHECK(c == std::vector<int>({0, 1}), "só Automática e Baixa (%zu opções)", c.size());
    CHECK(musicrules::effectiveQuality(2) == 0 && musicrules::effectiveQuality(1) == 1 && musicrules::effectiveQuality(0) == 0, "Alta guardada = Automática"); }
  // D3: com conta, o podcast não entra no histórico local
  { CHECK(musicrules::recordsPodcastLocally(true, true, false, 12), "sem conta guarda onde parou");
    CHECK(!musicrules::recordsPodcastLocally(true, true, true, 12), "com conta não guarda (antes guardava)");
    CHECK(!musicrules::recordsPodcastLocally(false, true, false, 12) && !musicrules::recordsPodcastLocally(true, false, false, 12) && !musicrules::recordsPodcastLocally(true, true, false, .5), "música, vídeo e primeiro segundo não guardam"); }
  // M2: "anterior" não retoma do meio; abrir o episódio retoma
  { CHECK(musicrules::podcastStart(true, true, true, false, 0, 600) == 600, "abrir o episódio retoma de onde parou");
    CHECK(musicrules::podcastStart(true, true, true, true, -1, 600) == 0, "anterior começa do zero (antes: 600)");
    CHECK(musicrules::podcastStart(true, true, false, false, 0, 600) == 0, "reinício na mesma faixa não retoma");
    CHECK(musicrules::podcastStart(true, true, true, false, 30, 600) == 30, "posição pedida vence");
    CHECK(musicrules::podcastStart(false, true, true, false, 0, 600) == 0, "música não retoma"); }
  // Pergunta 3: a fila do episódio é a do mesmo programa
  { std::vector<Ep> shelf = {{"video", "e1", "Programa A"}, {"video", "e2", "Programa B"}, {"video", "e3", "Programa A"}, {"album", "MPSPP1", "Programa A"}, {"video", "e4", "Programa A"}};
    size_t at = 99; auto q = musicrules::programQueue(shelf, shelf[2], at);
    CHECK(q.size() == 3 && at == 1 && q[0].id == "e1" && q[2].id == "e4", "3 episódios do programa A, escolhido na posição 1 (%zu, %zu)", q.size(), at);
    for (auto& e : q) CHECK(e.channel == "Programa A" && e.type == "video", "só episódios do mesmo programa (%s)", e.id.c_str());
    q = musicrules::programQueue(std::vector<Ep>{}, shelf[1], at); CHECK(q.size() == 1 && at == 0 && q[0].id == "e2", "prateleira vazia: só o escolhido"); }
  std::puts(failures ? "FAIL rules" : "PASS rules: velocidade separada, qualidade sem Alta, histórico do podcast, anterior, fila por programa");
  return failures ? 1 : 0;
}
