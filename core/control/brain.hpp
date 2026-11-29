// =============================================================================
// brain.hpp — O CÉREBRO em execução (CPU/WASM) e as operações sobre os seus genes
// -----------------------------------------------------------------------------
// Controle de NÍVEL 2 (docs/PLANO_SENTIDOS_2026-11-27.md): a cada `period` quadros (4 → 15 Hz) o cérebro
//   1. lê o corpo (posições e velocidades dos pontos) e o terreno;
//   2. calcula o referencial do corpo e os sentidos globais (brain_math.hpp: computeFrame), a faixa de visão e a
//      rede de visão (12 números);
//   3. roda a rede por voxel em TODOS os voxels (pesos compartilhados): tato, estiramento, velocidade, altura,
//      identidade, relógio, mensagens dos 6 vizinhos (Pigozzi et al. 2022, §4.1.1: um valor por vizinho, 0 sem vizinho)
//      e memória recorrente (Nadizar et al. 2023: redes recorrentes foram as mais eficazes);
//   4. guarda a nova correção de atuação δ de cada músculo (δ = 2·tanh(z), em [−2, 2]); o músculo a aplica com
//      interpolação linear entre as decisões (OpenLoopController::scaleWithDelta; SoftBody::setMuscleDelta).
// Cérebro MUDO (pesos de saída = 0) → δ = +0 → o bicho é BIT A BIT o cego (teste T3).
//
// Este arquivo traz também as operações sobre o vetor de genes: inicialização (camada de saída em zero, o resto
// uniforme em ±√(3/fan_in), de um fluxo PCG32 separado), mutação gaussiana em todos os pesos (σ log-uniforme em
// [0,01; 0,3] × √(3/fan_in) da camada) e mediana elemento a elemento (predação por síntese).
//
// A mesma conta roda na GPU (gpu/brain_gpu.cuh), a partir de brain_math.hpp.
// =============================================================================
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "../math/rng.hpp"
#include "brain_spec.hpp"
#include "senses.hpp"

namespace genese {

/// Lesões para a análise (plano §5.6): alteram o que o cérebro recebe, sem tocar nos genes. Só valem na CPU
/// (a GPU recusa um cérebro com lesão). O padrão é "intacto".
struct BrainLesion {
    bool flatVision = false;    ///< a visão recebe a faixa de uma pista PLANA (zeros) enquanto o corpo anda na pista real
    bool zeroTouch = false;     ///< o tato entra zerado
    bool zeroMessages = false;  ///< as mensagens dos vizinhos entram zeradas
    bool zeroDelta = false;     ///< δ = 0: o cérebro desligado (o bicho vira o cego)
    bool any() const { return flatVision || zeroTouch || zeroMessages || zeroDelta; }
};

class BrainRuntime {
public:
    /// `weights` = Genome::brain; `st` = BrainStatic::build(body.exportTopology()) no repouso; `frequency` = a do ritmo.
    BrainRuntime(const BrainSpec& spec, std::vector<double> weights, BrainStatic st, double frequency);

    const BrainSpec& spec() const { return spec_; }
    int period() const { return spec_.period; }
    void setLesion(const BrainLesion& l) { lesion_ = l; }
    const BrainLesion& lesion() const { return lesion_; }

    /// UMA decisão (chamada no início de cada período, antes do quadro): lê o estado do corpo e do terreno
    /// (nullptr = chão plano) e atualiza δ_antigo ← δ_novo, δ_novo, mensagens e memória.
    void think(const SoftBody& body, const Terrain* terrain);

    /// O protocolo de UM quadro (o mesmo da Evaluation e dos testes): `frameIndex` = quadros já feitos. No início de cada período
    /// o cérebro decide (think); em todo quadro, o corpo recebe o δ para interpolar (SoftBody::setMuscleDelta). Chamar ANTES de body.stepFrame.
    void beforeFrame(SoftBody& body, const Terrain* terrain, int frameIndex, int substeps) {
        if (frameIndex % spec_.period == 0) think(body, terrain);
        body.setMuscleDelta(deltaOld_.data(), deltaNew_.data(), (frameIndex % spec_.period) * substeps, spec_.period * substeps);
    }

    const std::vector<double>& deltaOld() const { return deltaOld_; }
    const std::vector<double>& deltaNew() const { return deltaNew_; }
    /// Para o visualizador e os testes: a faixa de visão e o referencial da última decisão.
    const std::vector<double>& strip() const { return strip_; }
    const bm::BrainFrame& frame() const { return frame_; }
    const std::vector<double>& latent() const { return latent_; }
    const BrainStatic& statics() const { return st_; }
    const std::vector<double>& weights() const { return w_; }
    int decisions() const { return decisions_; }
    /// δ novo de cada VOXEL (0 nos que não são músculo), para o visualizador acender o músculo pelo desvio do ritmo.
    std::vector<double> deltaPerVoxel() const;

private:
    BrainSpec spec_;
    BrainOffsets off_;
    std::vector<double> w_;
    BrainStatic st_;
    double freq_;
    BrainLesion lesion_;
    int decisions_ = 0;                   ///< decisões já tomadas (a paridade escolhe o buffer de mensagens)
    std::vector<double> state_;           ///< 2 buffers × nv × stateStride: mensagens de saída (6·M) e memória, por voxel
    std::vector<double> deltaOld_, deltaNew_;  ///< um por músculo
    // áreas de trabalho (alocadas uma vez)
    std::vector<double> partial_, strip_, scratch_, latent_, G_;
    std::vector<double> gAll_;            ///< os globais: 8 sentidos + visão
    bm::BrainFrame frame_;
    std::vector<Vec3> xs_;                ///< (reservado) posições globais
};

// ----- Genes do cérebro -----

/// Sorteia os pesos iniciais: camada de saída = 0, as outras U(−g, +g) com g = √(3/fan_in), de um PCG32 SEPARADO
/// (semente da rodada e fluxo = id do indivíduo), sem gastar números do gerador principal da evolução.
void brainInit(const BrainSpec& spec, std::vector<double>& w, uint64_t runSeed, uint64_t streamId);

/// Mutação gaussiana em TODOS os pesos: σ sorteado log-uniforme em [0,01; 0,3] (um por chamada), e cada peso da camada l
/// recebe + N(0, (σ·g_l)²) com g_l = √(3/fan_in_l) (a perturbação relativa é a mesma em todas as camadas).
void brainMutate(const BrainSpec& spec, std::vector<double>& w, Rng& rng);

/// NÍVEL DE MÁSCARA de um BrainSpec (evolução incremental, docs/PLANO_INCREMENTAL_2026-11-29.md §2.3): 0 = aberto (nenhum sentido mascarado),
/// 1 = só a visão mascarada (`maskVision`), 2 = os sentidos mascarados (`maskSenses`: tato, estiramento, velocidade, altura, equilíbrio, rumo
/// e a visão; ficam o relógio, a identidade, as mensagens e a memória). Quanto maior o nível, mais entradas zeradas.
inline int brainMaskLevel(const BrainSpec& s) { return s.maskSenses ? 2 : (s.maskVision ? 1 : 0); }
/// Rótulo do nível, para o config.txt e as mensagens: "open", "vision" ou "senses".
inline const char* brainMaskName(int level) { return level >= 2 ? "senses" : (level == 1 ? "vision" : "open"); }

/// TRANSIÇÃO DE ETAPA: passa os pesos `w` de um cérebro com as máscaras de `from` para as de `to` (LIBERAR sentidos). Só as máscaras podem
/// diferir (o formato da rede é o mesmo) e não se pode mascarar de novo (to > from é erro). As colunas das entradas RECÉM-LIBERADAS da camada
/// oculta (W1[h][j]) vão a ZERO exato, para a liberação não mudar nenhuma nota (a "troca brusca" de Bongard 2011 derrubaria a nota):
///   • sentidos liberados (nível 2 → menos): as 6 colunas dos sentidos locais (tato, estiramento, velocidade ×3, altura) e as 8 dos sentidos
///     globais (equilíbrio ×6, rumo ×2);
///   • visão liberada (nível ≥ 1 → 0): as `latent` colunas dos números da visão, e a rede de visão (convoluções + densa) é REINICIALIZADA
///     (Xavier, mesma regra de brainInit) num fluxo próprio: Rng(runSeed·K ^ "BRAINVIS", streamId), para a visão começar como a do braço de
///     controle que recebe tudo de uma vez (as colunas dela, a oculta, começam em zero, e a primeira mutação já tem efeito).
/// Uma entrada x finita vezes um peso +0 dá ±0, e somar ±0 a um acumulador não nulo não muda nada (IEEE 754): a nota, a validade e o hash das
/// posições ficam iguais bit a bit (testado). Devolve "" se deu certo, senão a causa do erro (os pesos não são tocados).
std::string brainRelease(const BrainSpec& from, const BrainSpec& to, std::vector<double>& w, uint64_t runSeed, uint64_t streamId);

/// Mediana elemento a elemento dos cérebros (predação por síntese). Todos devem ter o mesmo tamanho.
std::vector<double> brainMedian(const std::vector<const std::vector<double>*>& brains);

}  // namespace genese
