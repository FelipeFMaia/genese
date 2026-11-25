// =============================================================================
// params.hpp — Parâmetros físicos da simulação e definição dos MUNDOS
// -----------------------------------------------------------------------------
// SimParams: propriedades dos materiais e do integrador (iguais em todos os mundos).
// WorldParams: o que muda de um mundo para outro (gravidade, atrito...).
//
// Unidades SI: metro, quilograma, segundo, newton.
// Escala: 1 voxel = 10 cm e 1 kg (densidade da água). Uma criatura de 10 voxels
// tem 1 m: grande o bastante para movimentos visíveis e estável numericamente.
// =============================================================================
#pragma once

#include <memory>
#include <string>

#include "terrain.hpp"

namespace genese {

/// Método de solução das restrições (ver soft_body.cpp, passo (3)).
enum class SolverMode { Jacobi, GaussSeidel };

/// Regra do detector de velocidade (ver SimParams::speedRule).
enum class SpeedRule : uint8_t { Legacy = 0, V2 = 1 };

struct SimParams {
    // ----- Geometria e massa -----
    double voxelSize = 0.1;     ///< aresta do voxel [m]
    double density = 1000.0;    ///< [kg/m³]; massa por voxel = densidade · aresta³

    // ----- Rigidez dos materiais (constante de mola equivalente, em N/m) -----
    double stiffSoft = 4.0e3;
    double stiffMuscle = 8.0e3;
    double stiffRigid = 1.5e5;
    /// Molas nas 4 diagonais internas do cubo. Arestas + diagonais de face já
    /// formam um poliedro triangulado fechado, rígido pelo teorema de Cauchy, então
    /// as internas são redundantes e custam ~30% das molas.
    bool bodyDiagonals = true;
    /// Rigidez volumétrica k_vol [N/m⁵]: energia ½·k_vol·(V - V0)² por voxel.
    /// Gelatina e tecido biológico são quase incompressíveis (a maciez vem do
    /// cisalhamento). Módulo volumétrico K = k_vol·V0 = 3·10⁵ Pa, contra um módulo
    /// de Young ≈ 4·10⁴ Pa do tecido mole: coeficiente de Poisson ≈ 0,48, típico
    /// de gelatina. Valores maiores dominam a diagonal do Jacobi e amolecem as molas.
    double stiffVolume = 3.0e8;
    /// true = volume exato (Gauss 2×2×2); false = integração reduzida (1 ponto, ~8× mais barato).
    bool exactVolume = false;

    // ----- Músculo -----
    /// Amplitude da variação de tamanho do músculo: escala ∈ [1-A, 1+A].
    double muscleAmplitude = 0.20;
    /// Frequência padrão do ritmo [Hz]. A partir da fase 2, ela vem do genoma.
    double muscleFrequency = 2.0;

    // ----- Integrador -----
    double frameDt = 1.0 / 60.0;  ///< passo de um quadro [s]
    /// Sub-passos por quadro (Macklin et al. 2019). Era 20 até 2026-11-05; com 40 × 2
    /// iterações e ω = 1,0, o osso fica 19× mais duro que o mole (a verdade é 43×;
    /// antes, 5×), com o mole na rigidez certa. Custo ~3× (ver DIARIO, teste do osso).
    int substeps = 40;
    double damping = 0.8;         ///< amortecimento global da velocidade [1/s]
    SolverMode solver = SolverMode::Jacobi;
    /// Sobre-relaxação do Jacobi. Era 1,5: com 1 iteração, ela multiplica a força do
    /// material mole por ω (o mole ficava 1,5× duro demais, o que por acaso compensava
    /// o teto de rigidez). Com 2 iterações, 1,5 amolece demais; 1,0 é o fiel.
    double jacobiOmega = 1.0;
    /// Iterações de Jacobi por sub-passo. Com 1 (padrão), a rigidez efetiva de
    /// QUALQUER material fica limitada a ~massa/h² (o osso "bate no teto"); mais
    /// iterações aproximam a solução implícita exata. Ver docs/DIARIO.md (teste do osso).
    int jacobiIterations = 2;

    // ----- Protocolo de avaliação -----
    double settleTime = 0.5;   ///< tempo inicial sem músculo (o corpo assenta no chão) [s]
    double rampTime = 0.25;    ///< rampa suave para ligar os músculos [s]

    // ----- Detectores de trapaça / instabilidade -----
    /// Regra do detector de velocidade (docs/AUDITORIA_TERRENO_2026-11-23.md, §3 e §4):
    ///   Legacy (padrão, TODAS as rodadas até 22/11): um ponto acima de `maxSpeed` invalida a avaliação.
    ///   V2: o limite de `maxSpeed` vira só uma MÉTRICA (`EvalResult::spikeFrames`); invalida
    ///       (a) NaN/inf e voxel invertido, como antes; (b) um ponto acima de `explosionSpeed` (explosão
    ///       numérica de verdade); (c) velocidade horizontal do centro de massa, em janelas de `comWindow`
    ///       segundos depois do assentamento, acima de `comMaxSpeed` (ganho de distância impossível: o que
    ///       importa para a nota). Motivo: os corpos vibram a 15 a 19 m/s mesmo na planície e, ao bater num
    ///       obstáculo, um pico de 2 a 3 ms cruzava 25 m/s sem mexer no centro de massa (falso positivo).
    SpeedRule speedRule = SpeedRule::Legacy;
    /// Legacy: acima disso é explosão numérica. V2: limiar do "pico" contado como métrica. Os campeões
    /// vibram a 15 a 19 m/s na planície (medido em 19 e 23/11; o comentário antigo dizia ~10 m/s).
    double maxSpeed = 25.0;       ///< [m/s]
    /// V2: acima disso é explosão numérica [m/s]. 100 m/s (era 60 até 24/11): a recalibração V2 (3.480 simulações, 22
    /// corpos) mediu picos de ponto de até 83,5 m/s em simulações VÁLIDAS e que passaram o obstáculo (7 delas entre 60 e 84),
    /// então 60 invalidava corpos bons; os picos das inválidas por outro motivo chegam a 70 e as explosões de verdade
    /// vão a 1e27 ou NaN. A 100 m/s um ponto anda 4,2 cm por sub-passo, ainda abaixo de uma célula do terreno (5 cm),
    /// o que é o limite físico para não atravessar o chão. Só afeta a regra V2.
    double explosionSpeed = 100.0;
    double comWindow = 0.5;       ///< V2: janela da velocidade média do centro de massa [s]
    double comMaxSpeed = 5.0;     ///< V2: velocidade horizontal média do centro de massa acima disso é impossível [m/s]
    double minVolumeRatio = 0.15; ///< voxel com volume < 15% do de repouso está "invertido"
};

/// Mundo = ambiente físico. Na fase 1 só existem mundos de chão plano.
/// (Oceano, colinas, escadas e obstáculos entram na fase 3.)
struct WorldParams {
    std::string name = "plains";
    double gravity = 9.81;        ///< [m/s²]
    double frictionStatic = 1.0;  ///< coeficiente de atrito estático μs
    double frictionDynamic = 0.8; ///< coeficiente de atrito dinâmico μk
    /// Fator sobre μs e μk SÓ no contato de LADO com o terreno (parede de degrau, cerca ou borda de buraco; o atrito no plano da
    /// parede). 1,0 (padrão) = o de sempre, bit a bit (x · 1,0 é exato). Serve à checagem de robustez "o corpo sobe agarrando a
    /// parede?" (docs/AUDITORIA_TERRENO_2_2026-11-25.md §4.1; régua S7, μ de parede = 0,5). Não afeta o chão plano nem o contato de cima.
    double wallFrictionScale = 1.0;
    /// Terreno com obstáculos (fase 3). Vazio = o plano y = 0 de sempre, com o código
    /// antigo de contato (resultados idênticos bit a bit aos das fases 1 e 2).
    std::shared_ptr<const Terrain> terrain;
};

/// Mundos disponíveis na fase 1. Devolve "plains" para nomes desconhecidos.
inline WorldParams worldByName(const std::string& name) {
    WorldParams w;
    w.name = name;
    if (name == "ice") { w.frictionStatic = 0.08; w.frictionDynamic = 0.05; }
    else if (name == "moon") { w.gravity = 1.62; }
    else if (name == "track") { w.terrain = std::make_shared<Terrain>(makeTrack(1)); }  // pista da semente 1
    else w.name = "plains";
    return w;
}

/// Pista com obstáculos gerada pela semente dada (gravidade e atrito da planície).
inline WorldParams trackWorld(uint64_t seed, const TrackSpec& spec = TrackSpec(), double wallFrictionScale = 1.0) {
    WorldParams w;
    w.wallFrictionScale = wallFrictionScale;
    w.name = "track";
    w.terrain = std::make_shared<Terrain>(makeTrack(seed, spec));
    return w;
}

}  // namespace genese
