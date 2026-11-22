// =============================================================================
// terrain_probe.hpp — Sonda de terreno: simula UMA criatura numa pista e devolve o que
// aconteceu em cada instante (não só a nota final)
// -----------------------------------------------------------------------------
// Usada pela calibração dos obstáculos (`genese-trackcal`) e pelo teste de abuso da parede
// (docs/PLANO_TERRENO_2026-11-22.md, etapas 1 e 2). Roda a MESMA `Evaluation` da evolução
// (mesma física, mesmo anti-trapaça), quadro a quadro, e acompanha, por quadro, o centro
// de massa e o ponto mais baixo do corpo. Só CPU, em double; nada aqui entra na evolução.
// =============================================================================
#pragma once

#include "control/open_loop.hpp"
#include "eval/evaluate.hpp"

namespace genese {

/// O que a sonda mediu numa simulação.
struct TrackProbe {
    EvalResult result;         ///< a nota e a ficha de sempre (inclui maxComX e obstaclesPassed)
    double maxComX = -1e300;   ///< maior x do centro de massa em todo o percurso [m]
    double minComY = 1e300;    ///< menor altura do centro de massa [m]
    double maxComY = -1e300;   ///< maior altura do centro de massa [m]
    double finalComX = 0.0, finalComY = 0.0;
    double maxComYLate = -1e300;  ///< maior altura do CM depois de t = 3 s (o corpo que caiu num poço já pousou)
    /// Segundos em que o ponto MAIS BAIXO do corpo ficou acima de `liftThreshold` metros do chão
    /// de base (y = 0) enquanto o centro de massa ainda estava ANTES de `liftLimitX`: o corpo
    /// "pendurado" numa parede, e não apoiado nos pés (abuso do atrito de parede).
    double liftedSeconds = 0.0;
    double maxLowestY = -1e300;  ///< maior altura do ponto mais baixo enquanto o x do CM < liftLimitX
};

/// Simula `duration` segundos o corpo `grid` com o controle `ctrl` no mundo `world` (que traz o
/// terreno). `liftLimitX`/`liftThreshold`: ver `liftedSeconds`; com o padrão (−1e300), não mede.
TrackProbe probeOnTerrain(const VoxelGrid& grid, const OpenLoopController& ctrl, const SimParams& params,
                          const WorldParams& world, double duration, double liftLimitX = -1e300,
                          double liftThreshold = 0.05);

}  // namespace genese
