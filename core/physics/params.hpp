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

#include <string>

namespace genese {

/// Método de solução das restrições (ver soft_body.cpp, passo (3)).
enum class SolverMode { Jacobi, GaussSeidel };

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
    int substeps = 20;            ///< sub-passos por quadro (Macklin et al. 2019)
    double damping = 0.8;         ///< amortecimento global da velocidade [1/s]
    SolverMode solver = SolverMode::Jacobi;
    double jacobiOmega = 1.5;     ///< sobre-relaxação do Jacobi (acelera a convergência das partes rígidas)

    // ----- Protocolo de avaliação -----
    double settleTime = 0.5;   ///< tempo inicial sem músculo (o corpo assenta no chão) [s]
    double rampTime = 0.25;    ///< rampa suave para ligar os músculos [s]

    // ----- Detectores de trapaça / instabilidade -----
    double maxSpeed = 25.0;       ///< acima disso é explosão numérica (chicotes legítimos chegam a ~10 m/s) [m/s]
    double minVolumeRatio = 0.15; ///< voxel com volume < 15% do de repouso está "invertido"
};

/// Mundo = ambiente físico. Na fase 1 só existem mundos de chão plano.
/// (Oceano, colinas, escadas e obstáculos entram na fase 3.)
struct WorldParams {
    std::string name = "plains";
    double gravity = 9.81;        ///< [m/s²]
    double frictionStatic = 1.0;  ///< coeficiente de atrito estático μs
    double frictionDynamic = 0.8; ///< coeficiente de atrito dinâmico μk
};

/// Mundos disponíveis na fase 1. Devolve "plains" para nomes desconhecidos.
inline WorldParams worldByName(const std::string& name) {
    WorldParams w;
    w.name = name;
    if (name == "ice") { w.frictionStatic = 0.08; w.frictionDynamic = 0.05; }
    else if (name == "moon") { w.gravity = 1.62; }
    else w.name = "plains";
    return w;
}

}  // namespace genese
