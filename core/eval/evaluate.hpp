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
//   • algum ponto passou de maxSpeed (velocidade fisicamente absurda; regra Legacy) ou, na regra V2,
//     de explosionSpeed, ou o centro de massa andou mais que comMaxSpeed numa janela (ver SimParams::speedRule);
//   • algum voxel ficou com volume < minVolumeRatio do repouso (corpo "invertido").
// =============================================================================
#pragma once

#include <string>
#include <vector>

#include "../body/voxel_grid.hpp"
#include "../control/brain.hpp"
#include "../control/open_loop.hpp"
#include "../physics/params.hpp"
#include "../math/rotation.hpp"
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
    int spikeFrames = 0;       ///< quadros com algum ponto acima de SimParams::maxSpeed (métrica; só invalida na regra Legacy)
    double maxComWindowSpeed = 0.0; ///< maior velocidade horizontal MÉDIA do centro de massa em janelas de SimParams::comWindow [m/s]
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
    // ----- Pista com obstáculos (só quando o mundo tem terreno) -----
    double maxComX = -1e300;   ///< maior x alcançado pelo centro de massa após o assentamento [m]. Em pista ESPELHADA, depois de finish(): o
                               ///< x mais longe do lado do deslocamento líquido, |x| (= maxAbsComX da auditoria de 25/11)
    double minComX = 1e300;    ///< menor x alcançado pelo centro de massa após o assentamento [m] (só para o espelho)
    int obstaclesPassed = 0;   ///< obstáculos cujo fim o centro de massa ultrapassou (em pista espelhada: os do lado do deslocamento líquido)
};

/// Avaliação incremental: um quadro por chamada de step(). É o que `evaluate()` usa
/// por dentro e o que o site usa para mostrar a criatura AO VIVO (WASM), com a
/// garantia de que a nota no navegador é exatamente a da evolução (mesmo código).
/// Uso: Evaluation ev(body, p, w, T); while (ev.step()) { ... }; EvalResult r = ev.finish();
/// Com `brain` (controle de nível 2), o cérebro decide no início de cada período de `period` quadros, ANTES do quadro, e o
/// músculo aplica a correção δ interpolada (SoftBody::setMuscleDelta). Sem `brain` (nullptr), nada muda: o caminho cego.
/// O cérebro é de quem chama (ver core/eval/creature.hpp, makeCreature) e precisa viver mais que a avaliação.
class Evaluation {
public:
    Evaluation(SoftBody& body, const SimParams& params, const WorldParams& world, double duration,
               Recorder* rec = nullptr, BrainRuntime* brain = nullptr);
    /// Avança um quadro. Devolve false quando a avaliação acabou (tempo esgotado ou
    /// criatura desclassificada pelo anti-trapaça).
    bool step();
    bool done() const { return done_; }
    int frame() const { return frame_; }
    /// Resultado final (pode ser chamado a qualquer momento; antes do fim, é parcial).
    EvalResult finish() const;
    /// Centro de massa no fim do assentamento (válido depois de settleFrames quadros).
    const Vec3& comStart() const { return r_.comStart; }
    bool settled() const { return frame_ >= settleFrames_; }

private:
    SoftBody& body_;
    const SimParams& params_;
    const WorldParams& world_;
    Recorder* rec_;
    BrainRuntime* brain_;
    EvalResult r_;
    bool done_ = false, emptyBody_ = false;
    int frame_ = 0, totalFrames_ = 0, settleFrames_ = 0;
    // Estado das métricas de comportamento (eram variáveis locais do laço).
    std::vector<Vec3> rest_;
    Vec3 restCom_, lastCom_;
    Quat q_, qWindow_, qStart_;  // orientação "média" do corpo (Müller et al. 2016)
    int tiltedFrames_ = 0, tiltMeasured_ = 0, airborneFrames_ = 0, measuredFrames_ = 0;
    double workAtStart_ = 0.0, feetSum_ = 0.0;
    Vec3 winCom_;  // centro de massa no início da janela atual (detector de ganho impossível, regra V2)
};

/// Simula `duration` segundos (incluindo o assentamento) e devolve a avaliação.
/// Se `rec` não for nulo, grava a trajetória.
EvalResult evaluate(const VoxelGrid& grid, const OpenLoopController& ctrl, const SimParams& params,
                    const WorldParams& world, double duration, Recorder* rec = nullptr);

/// Variante que expõe o corpo simulado ao final (usada pelos testes e pelo replay).
EvalResult evaluate(SoftBody& body, const SimParams& params, const WorldParams& world, double duration,
                    Recorder* rec = nullptr, BrainRuntime* brain = nullptr);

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
