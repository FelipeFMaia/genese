// =============================================================================
// open_loop.hpp — Controle de NÍVEL 1: ritmo fixo (malha aberta)
// -----------------------------------------------------------------------------
// Todos os músculos seguem o mesmo relógio senoidal de frequência f; cada um
// tem a sua própria fase φ_i:
//
//      s_i(t) = sin(2π f t + φ_i)                 ∈ [-1, 1]
//      escala_i(t) = 1 + A · rampa(t) · s_i(t)    (tamanho de repouso do voxel)
//
// É o esquema dos Xenobots e de Cheney et al. (2013). O controle não "vê" o
// ambiente: o corpo e a distribuição de fases fazem todo o trabalho.
// A rampa liga os músculos suavemente depois que o corpo assenta no chão,
// para evitar um "tranco" inicial que poderia ser explorado como trapaça.
// =============================================================================
#pragma once

#include "../math/detmath.hpp"

namespace genese {

struct OpenLoopController {
    double frequency = 2.0;   ///< f [Hz]
    double amplitude = 0.2;   ///< A (fração do tamanho)
    double settleTime = 0.5;  ///< antes disso, músculos desligados [s]
    double rampTime = 0.25;   ///< duração da rampa de 0 → 1 [s]

    /// Fator de rampa em [0, 1]: 0 até settleTime, sobe suavemente (smoothstep) e fica em 1.
    double ramp(double t) const {
        if (t <= settleTime) return 0.0;
        const double u = (t - settleTime) / rampTime;
        if (u >= 1.0) return 1.0;
        return u * u * (3.0 - 2.0 * u);  // smoothstep: derivada zero nas pontas
    }

    /// Sinal de ativação s(t) do músculo de fase φ, em [-1, 1] (já multiplicado pela rampa).
    double activation(double t, double phase) const {
        return ramp(t) * det::sin(det::TWO_PI * frequency * t + phase);
    }

    /// Escala do tamanho de repouso do músculo: 1 + A·s.
    double scale(double t, double phase) const { return 1.0 + amplitude * activation(t, phase); }

    /// Escala com a correção do CÉREBRO (controle de nível 2, docs/PLANO_SENTIDOS_2026-11-27.md §3.1):
    ///      s = 1 + A · rampa(t) · clip( sen(2π f t + φ) + δ,  min(−1, sen),  max(1, sen) )
    /// Como |δ| ≤ 2, o cérebro alcança qualquer contração em [−A, +A] (autoridade total), mas NUNCA mais que o músculo do bicho
    /// cego (o clip mantém a deformação em ±A). Os limites usam o próprio seno para que, com δ = 0, o clip não altere o valor
    /// (nem por 1 ulp): com δ = +0, o resultado é bit a bit o de scale(). A rampa multiplica tudo (o cérebro não age no assentamento).
    double scaleWithDelta(double t, double phase, double delta) const {
        const double sn = det::sin(det::TWO_PI * frequency * t + phase);
        const double lo = sn < -1.0 ? sn : -1.0, hi = sn > 1.0 ? sn : 1.0;
        const double v = sn + delta;
        const double c = v < lo ? lo : (v > hi ? hi : v);
        return 1.0 + amplitude * (ramp(t) * c);
    }
};

}  // namespace genese
