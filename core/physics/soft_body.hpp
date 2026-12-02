// =============================================================================
// soft_body.hpp — Corpo mole de voxels (molas + volume + músculo), integrado por Euler implícito com Jacobi
// -----------------------------------------------------------------------------
// MODELO
//   • PONTOS: cada canto de voxel vira um ponto com massa. Voxels vizinhos
//     COMPARTILHAM cantos, então o corpo é uma peça contínua.
//   • RESTRIÇÕES DE DISTÂNCIA: entre TODOS os 28 pares de cantos de cada voxel
//     (12 arestas, 12 diagonais de face e 4 diagonais internas). As arestas
//     resistem a esticar e as diagonais resistem a cisalhar. Um par compartilhado
//     por vários voxels vira UMA restrição, cuja rigidez é a SOMA das contribuições
//     (são molas em paralelo).
//   • RESTRIÇÃO DE VOLUME: cada voxel tenta manter o seu volume. É ela que dá o
//     comportamento de gelatina: apertou de um lado, estufa do outro.
//   • MÚSCULO: muda o tamanho de repouso do voxel ao longo do tempo (escala s):
//     as distâncias de repouso multiplicam por s e o volume por s³.
//
// INTEGRADOR: muitos sub-passos por quadro ("pequenos passos", Macklin et al.
// 2019). Em cada um: predição inercial, iterações de Jacobi do passo implícito de
// Euler (SimParams::jacobiIterations, hoje 2; estável e independente de ordem, portanto
// simétrico) e projeção do contato com o chão no estilo PBD. Detalhes em soft_body.cpp (solveJacobi).
//
// DETERMINISMO: a ordem de tudo (pontos, restrições, laços) é fixa e só usamos
// operações IEEE exatas e as funções de detmath.hpp.
// =============================================================================
#pragma once

#include <array>
#include <vector>

#include "../body/voxel_grid.hpp"
#include "../control/open_loop.hpp"
#include "../math/vec3.hpp"
#include "params.hpp"

namespace genese {

class SoftBody {
public:
    /// Dados de cada voxel simulado (também exportados para o visualizador).
    struct Voxel {
        std::array<int, 8> corner;  ///< índices globais dos 8 cantos (bit0 = +x, bit1 = +y, bit2 = +z)
        Material material;
        double phase;
        int gx, gy, gz;             ///< posição na grade original
    };

    SoftBody(const VoxelGrid& grid, const SimParams& params, const OpenLoopController& ctrl);

    /// Cópia "achatada" de toda a estrutura interna (pontos, molas, voxels, músculos e
    /// as listas CSR), no estado atual. Serve para outra implementação da MESMA física
    /// (o protótipo em CUDA, gpu/) montar exatamente as mesmas restrições, na mesma
    /// ordem. Só leitura: não muda nada na simulação da CPU.
    struct Topology {
        // Pontos
        std::vector<Vec3> x, v;
        std::vector<double> mass, jacobiNorm, inertiaNorm;
        double totalMass = 0.0;
        // Molas (mesma ordem de springs_)
        std::vector<int> springA, springB;
        std::vector<double> springK, springRest, springInvLen, springA0, springA1;
        std::vector<int> springMuscleBegin, springMuscleEnd, springMuscleRefs, muscleSprings;
        std::vector<int> pointSpringBegin, pointSprings;  ///< CSR ponto → (mola·2 + 1 se "b")
        // Voxels (mesma ordem de voxels_)
        std::vector<int> voxelCorners;      ///< 8 por voxel
        std::vector<double> volRest0;
        std::vector<int> volMuscleRef;      ///< índice do músculo ou -1
        // Posição e identidade de cada voxel na grade (para o cérebro: vizinhos de face, identidade, fase de TODO voxel).
        std::vector<int> voxelGx, voxelGy, voxelGz, voxelMaterial;  ///< posição na grade e Material (como int)
        std::vector<double> voxelPhase;     ///< fase da CPPN de cada voxel (só a dos músculos age na física)
        int gridNx = 0, gridNy = 0, gridNz = 0;  ///< dimensões da grade de origem
        std::vector<double> voxelK;         ///< rigidez das molas do PRÓPRIO voxel (pelo material)
        std::vector<int> pointVoxelBegin, pointVoxels;  ///< CSR ponto → (voxel·8 + canto), voxel crescente
        // Músculos
        std::vector<int> muscleVoxels;
        std::vector<double> musclePhase;    ///< fase de cada músculo (mesma ordem de muscleVoxels)
        std::vector<double> muscleScale;
    };
    Topology exportTopology() const;

    /// Translação RÍGIDA do corpo inteiro (só em x e z), aplicada ANTES de simular: desloca
    /// as posições atuais e as do passo anterior, sem mexer nas velocidades (nulas) nem em
    /// nenhuma mola. Física idêntica, mas os arredondamentos em ponto flutuante mudam: é
    /// a "perturbação mínima" da nota robusta do recorde (EvoConfig::robustRecordK; a
    /// dinâmica é caótica, e a nota de uma mesma criatura varia com a ordem de 1e-3 m
    /// no início). Não use durante a simulação.
    void translateXZ(double dx, double dz);

    /// Avança UM quadro (frameDt), executando params.substeps sub-passos.
    void stepFrame(const WorldParams& world);

    // ----- Consultas -----
    double time() const { return time_; }
    int numPoints() const { return static_cast<int>(x_.size()); }
    int numVoxels() const { return static_cast<int>(voxels_.size()); }
    const std::vector<Vec3>& positions() const { return x_; }
    const std::vector<Vec3>& velocities() const { return v_; }
    const std::vector<Voxel>& voxels() const { return voxels_; }
    const OpenLoopController& controller() const { return ctrl_; }

    /// CORREÇÃO DE ATUAÇÃO DO CÉREBRO (controle de nível 2; docs/PLANO_SENTIDOS_2026-11-27.md §3.1). Com `dNew` não nulo, o
    /// músculo k usa  s = 1 + A·rampa·clip(sen + δ_k, min(−1, sen), max(1, sen)),  com δ_k interpolado LINEARMENTE entre `dOld[k]` e
    /// `dNew[k]` ao longo dos `total` sub-passos do período do cérebro: no sub-passo j do quadro (0-based), a fração é
    /// (sub0 + j + 1)/total. `sub0` = índice do 1º sub-passo do quadro dentro do período. Com `dNew` nulo (o padrão) o músculo é o
    /// de sempre, o mesmo código de antes, bit a bit. Os vetores têm um valor por músculo (mesma ordem de muscleVoxels). Ficam
    /// guardados POR PONTEIRO: quem chama (BrainRuntime) mantém os vetores vivos e os atualiza a cada decisão.
    void setMuscleDelta(const double* dOld, const double* dNew, int sub0, int total) {
        deltaOld_ = dOld; deltaNew_ = dNew; deltaSub0_ = sub0; deltaTotal_ = total;
    }

    Vec3 centerOfMass() const;
    double maxSpeed() const;          ///< maior velocidade entre os pontos [m/s]
    double kineticEnergy() const;     ///< [J]
    /// Energia elástica armazenada [J]: Σ_molas ½·k·(|xa−xb| − repouso)² + Σ_voxels ½·k_vol·(V − V0·s³)².
    /// Só para os testes de energia (docs/AUDITORIA_TERRENO_2026-11-23.md, §4.3): não entra na simulação.
    double elasticEnergy() const;
    /// Soma `dv` à velocidade de todos os pontos (um impulso rígido; só para testes).
    void addVelocity(const Vec3& dv);
    /// Estado de "repouso" do corpo (o que os músculos mexem): comprimento de repouso de cada mola e escala de cada músculo.
    struct RestState { std::vector<double> springRest, muscleScale; };
    RestState restState() const;
    /// Energia elástica com os repousos e escalas de `rs` e as POSIÇÕES ATUAIS. A diferença
    /// elasticEnergyAt(estado novo) − elasticEnergyAt(estado antigo), nas mesmas posições, é o trabalho líquido exato
    /// que os músculos fizeram entre os dois estados (usada só pelos testes de balanço de energia).
    double elasticEnergyAt(const RestState& rs) const;
    /// Liga a contabilidade do trabalho LÍQUIDO EXATO dos músculos, sub-passo a sub-passo: ao mudar o repouso, o trabalho é
    /// a variação da energia elástica NAS POSIÇÕES CONVERGIDAS do sub-passo anterior (xPrev), com sinal (e não nas
    /// posições previstas pela inércia, que já andaram v·h). Padrão desligado: custo zero e nenhuma mudança no resultado
    /// (só os testes de energia ligam). Balanço: E(t) − E(0) = W_líquido(t) − dissipação, com dissipação ≥ 0.
    void enableNetWorkAccounting() { trackNetWork_ = true; }
    double muscleNetWork() const { return muscleNetWork_; }
    bool allFinite() const;           ///< false se algum ponto virou NaN/inf
    /// Menor razão volume_atual / volume_de_repouso entre os voxels
    /// (< 0 indica voxel invertido, ou seja, física quebrada).
    double minVolumeRatio() const;
    /// Número de "PÉS" no chão agora: regiões SEPARADAS do corpo que tocam o chão.
    /// Dois pontos de contato pertencem ao mesmo pé se estão ligados por uma mola
    /// (fazem parte de um mesmo voxel). Adaptação do "duty factor" de Cully et al.
    /// (2015) para corpos sem patas pré-definidas.
    int countContactRegions(double contactHeight, const Terrain* terrain = nullptr) const;
    /// Trabalho mecânico positivo acumulado pelos músculos desde o início [J].
    double muscleWork() const { return muscleWork_; }
    double totalMass() const { return totalMass_; }
    const std::vector<double>& masses() const { return mass_; }

private:
    void updateMuscleScales(double t);
    void solveJacobi(double h);
    void jacobiIteration(bool withInertia);  ///< uma iteração (ver solveJacobi)
    void solveGaussSeidel(double h, bool reverse);
    void solveGround(const WorldParams& world);
    void solveTerrain(const WorldParams& world, const Terrain& t);
    double voxelVolume(const Voxel& v) const;

    SimParams p_;
    OpenLoopController ctrl_;
    double time_ = 0.0;
    int gridNx_ = 0, gridNy_ = 0, gridNz_ = 0;                  ///< dimensões da grade de origem (exportTopology)
    const double *deltaOld_ = nullptr, *deltaNew_ = nullptr;    ///< ver setMuscleDelta (nullptr = músculo de sempre)
    int deltaSub0_ = 0, deltaTotal_ = 1;
    int curSub_ = 0;                                            ///< índice do sub-passo atual dentro do quadro (só para o δ)

    // ----- Pontos (estrutura de arrays, boa para cache) -----
    std::vector<Vec3> x_, xPrev_, v_;
    std::vector<double> w_;      ///< massa inversa 1/m
    std::vector<double> mass_;
    double totalMass_ = 0.0;
    double muscleWork_ = 0.0;
    bool trackNetWork_ = false;   ///< ver enableNetWorkAccounting()
    double muscleNetWork_ = 0.0;

    std::vector<Voxel> voxels_;
    std::vector<int> muscleVoxels_;     ///< índices (em voxels_) dos voxels de músculo
    std::vector<double> muscleScale_;   ///< escala atual de cada músculo (mesma ordem)

    // ----- Restrições de distância (molas) -----
    // Os dados são separados em "quentes" (lidos a cada sub-passo, 32 bytes por
    // mola) e "frios" (usados só na montagem e na atualização dos músculos). Com
    // ~8 mil molas, a versão compacta (32 bytes) cabe no cache L2.
    struct Spring {
        int a, b;           ///< pontos ligados
        double rest;        ///< comprimento de repouso atual (muda com os músculos)
        double k;           ///< rigidez total (soma das contribuições dos voxels)
        double invLen;      ///< estimativa de 1/|xa - xb|, refinada por Newton a cada sub-passo
    };
    struct SpringInfo {
        double rest0;       ///< comprimento de repouso sem músculo
        double kPassive;    ///< parte da rigidez vinda de voxels que NÃO são músculo
        double a0, a1;      ///< rest = a0 + a1·Σ(escalas dos músculos adjacentes)
        int muscleBegin, muscleEnd;  ///< intervalo em springMuscleRefs_ (músculos adjacentes)
    };
    std::vector<Spring> springs_;
    std::vector<SpringInfo> springInfo_;
    std::vector<int> springMuscleRefs_; ///< índices em muscleScale_
    std::vector<int> muscleSprings_;    ///< molas que encostam em algum músculo
    std::vector<Vec3> springForce_;     ///< força de cada mola no sub-passo atual
    std::vector<int> pointSpringBegin_; ///< CSR: molas do ponto i em [begin[i], begin[i+1])
    std::vector<int> pointSprings_;     ///< índice da mola·2 + (1 se o ponto é o "b")

    // ----- Restrições de volume (uma por voxel, mesma ordem de voxels_) -----
    std::vector<double> volRest0_;      ///< volume de repouso sem músculo
    std::vector<int> volMuscleRef_;     ///< índice em muscleScale_ ou -1 se não for músculo

    // ----- Jacobi -----
    std::vector<Vec3> dx_;              ///< forças acumuladas no sub-passo
    std::vector<Vec3> xPred_;           ///< posição prevista pela inércia (x̃), usada com jacobiIterations > 1
    std::vector<double> inertiaNorm_;   ///< ω / (1 + h²·w·D): peso do termo inercial nas iterações extras
    std::vector<double> jacobiNorm_;    ///< fator ω·h²·w / (1 + h²·w·D) de cada ponto (constante)
};

}  // namespace genese
