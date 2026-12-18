// Volume estável (Configurações → Som, ligado por padrão): o YouTube diz quanto o áudio de cada formato passa do alvo de −14 LUFS (`loudnessDb`);
// o ganho só ATENUA o que é mais alto (nunca amplifica o baixo, que clipa no mix float). Vale por vídeo/faixa, não por degrau de qualidade.
#pragma once
#include <algorithm>
#include <cmath>
#include <string>

namespace stablevol {
constexpr double maxCutDb = 24;      // teto do corte; valores reais vão de −16 a +7 dB (R.md §6 da 0.4.4)
constexpr double rampDbPerTick = 0.1;  // mudança com som tocando (ligar/desligar a opção): o SDL aplica o ganho por bloco, sem interpolar; 0,1 dB = degrau de ~1,2% de amplitude

// Ganho linear para um conteúdo `loudnessDb` acima do alvo. Sem o campo, desligado ou valor inválido: 1.
inline double gainFor(bool enabled, bool known, double loudnessDb) {
  if (!enabled || !known || !std::isfinite(loudnessDb) || loudnessDb <= 0) return 1;
  return std::pow(10.0, -std::min(loudnessDb, maxCutDb) / 20.0);
}
inline double cutDb(double gain) { return gain > 0 ? -20.0 * std::log10(gain) : 0; }
// Corte para o log, com sinal: -6.0 para ganho 0,5 e 0.0 (nunca "-0.0") para ganho 1.
inline double loggedDb(double gain) { const double cut = cutDb(gain); return cut > 0 ? -cut : 0.0; }
// Chave `stable_volume` das configurações: só "off" desliga; ausente ou qualquer outra coisa = ligado.
inline bool parse(const std::string& value) { return value != "off"; }

// Leva o ganho aplicado até o alvo em passos de rampDbPerTick (em dB), um por quadro da interface. `jump` (mídia nova, fila de áudio vazia) vai direto.
struct Slew {
  double target = 1, current = 1;
  void set(double gain, bool jump) { target = gain; if (jump) current = gain; }
  bool tick() {  // true se o ganho mudou
    if (current == target) return false;
    const double step = std::pow(10.0, rampDbPerTick / 20.0);
    current = target > current ? std::min(target, current * step) : std::max(target, current / step);
    return true;
  }
};
}  // namespace stablevol
