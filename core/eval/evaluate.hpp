// =============================================================================
// evaluate.hpp — Avaliação de uma criatura: simulação + fitness + anti-trapaça
// -----------------------------------------------------------------------------
// É a função que o algoritmo evolutivo chama milhões de vezes:
//
//    grade de voxels + controle  →  simula T segundos  →  nota (fitness)
//
// FITNESS (padrão): distância horizontal (plano xz) percorrida pelo centro de
// massa entre o fim do assentamento (settleTime) e o fim da simulação.
// Qualquer direção vale: o AG não precisa "saber" para onde é a frente.
//
// MÉTRICAS DE COMPORTAMENTO: além do fitness, medimos COMO a criatura se move
// (retidão, tempo no ar, rotação do corpo, energia e custo de transporte). São
// elas que distinguem uma "esfera que rola" de um "cavalo que galopa", mesmo
// quando os dois chegam igualmente longe.
//
// ANTI-TRAPAÇA: algoritmos evolutivos exploram qualquer falha do simulador
// (as criaturas de Karl Sims aprenderam a ganhar energia de erros numéricos).
// A avaliação é anulada (valid = false, fitness = 0) se:
//   • algum valor virou NaN ou infinito;
//   • algum ponto passou de maxSpeed (velocidade fisicamente absurda);
//   • algum voxel ficou com volume < minVolumeRatio do repouso (corpo "invertido").
// =============================================================================
#pragma once

#include <string>
#include <vector>

#include "../body/voxel_grid.hpp"
#include "../control/open_loop.hpp"
#include "../physics/params.hpp"
#include "../physics/soft_body.hpp"

namespace genese {

/// Gravador opcional de trajetória (para o visualizador e os vídeos).
struct Recorder {
    int everyNFrames = 2;                  ///< grava 1 a cada N quadros (2 → 30 fps)
    std::vector<double> times;             ///< instante de cada quadro gravado [s]
    std::vector<std::vector<float>> frames;///< posições x,y,z de todos os pontos, por quadro
    std::vector<Vec3> com;                 ///< centro de massa por quadro gravado
};

struct EvalResult {
    double fitness = 0.0;      ///< deslocamento líquido [m] (0 se inválido)
    bool valid = true;
    std::string reason;        ///< motivo da desclassificação, se houver
    double distanceX = 0.0;    ///< deslocamento só no eixo x [m] (útil em mundos com direção)
    double maxSpeedSeen = 0.0; ///< maior velocidade de ponto observada [m/s]
    double minVolumeSeen = 1.0;///< menor razão de volume observada
    int frames = 0;            ///< quadros simulados
    Vec3 comStart, comEnd;

    // ----- Métricas de comportamento ("ficha biológica"), medidas após o assentamento -----
    double pathLength = 0.0;   ///< caminho percorrido pelo centro de massa no plano xz [m]
    double straightness = 0.0; ///< deslocamento ÷ caminho (1 = linha reta; perto de 0 = em círculos)
    double airborne = 0.0;     ///< fração do tempo sem NENHUM ponto tocando o chão (pulos)
    double rotationDeg = 0.0;  ///< rotação líquida acumulada em janelas de 0,5 s [graus] (rolar acumula; balançar não)
    double tilted = 0.0;       ///< fração do tempo com o corpo inclinado > 45° (capotado)
    double feet = 0.0;         ///< média de "pés" (regiões separadas) tocando o chão; 0 no ar
    double muscleWork = 0.0;   ///< trabalho mecânico positivo dos músculos [J]
    double costOfTransport = 0.0; ///< trabalho ÷ (peso × deslocamento): eficiência (menor = melhor)
    double speed = 0.0;        ///< velocidade média = deslocamento ÷ tempo [m/s]
};

/// Simula `duration` segundos (incluindo o assentamento) e devolve a avaliação.
/// Se `rec` não for nulo, grava a trajetória.
EvalResult evaluate(const VoxelGrid& grid, const OpenLoopController& ctrl, const SimParams& params,
                    const WorldParams& world, double duration, Recorder* rec = nullptr);

/// Variante que expõe o corpo simulado ao final (usada pelos testes e pelo replay).
EvalResult evaluate(SoftBody& body, const SimParams& params, const WorldParams& world, double duration,
                    Recorder* rec = nullptr);

/// Cria o controle de nível 1 a partir dos parâmetros globais de simulação.
inline OpenLoopController defaultController(const SimParams& p) {
    OpenLoopController c;
    c.frequency = p.muscleFrequency;
    c.amplitude = p.muscleAmplitude;
    c.settleTime = p.settleTime;
    c.rampTime = p.rampTime;
    return c;
}

}  // namespace genese
