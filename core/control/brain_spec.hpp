// =============================================================================
// brain_spec.hpp — Especificação do CÉREBRO (controle de nível 2): tamanhos, escalas e mapa dos pesos
// -----------------------------------------------------------------------------
// O que é o cérebro (docs/PLANO_SENTIDOS_2026-11-27.md, §3):
//   • UMA rede de visão, que roda uma vez por bicho: uma faixa 1D de alturas do chão (61 amostras de 5 cm,
//     de −1,5 m a +1,5 m ao longo do eixo do corpo) passa por convoluções 1D com max-pooling e uma camada
//     densa, e vira `latent` números (12) que todos os voxels recebem;
//   • UMA rede por voxel, com PESOS COMPARTILHADOS, que roda em TODOS os voxels (mole, osso e músculo):
//     entradas = sentidos locais + identidade + relógio + mensagens dos 6 lados + memória + sentidos
//     globais + visão; uma camada oculta (tanh); saídas = a correção de atuação δ (só o músculo a usa),
//     as mensagens para os 6 vizinhos (M canais por lado) e a memória (recorrência).
//
// O BrainSpec descreve o FORMATO dessas redes e as escalas dos sentidos. Ele vai INTEIRO no JSON do
// genoma (regra do projeto: tudo o que define a criatura vai gravado), porque muda o comportamento.
// Os pesos ("genes do cérebro") ficam em Genome::brain, um vetor de double cujo mapa é o de layout().
//
// Presets: `complete()` (a decisão do plano, 3.169 genes) e `medium()` (1.213 genes, só para o piloto
// escolher o tamanho por uma regra escrita antes). Contagens conferidas em tests/test_core.cpp (T1).
// =============================================================================
#pragma once

#include <cmath>
#include <vector>

// GENESE_HD: o mesmo código compila para a CPU, o WASM e a GPU (nvcc). Fora do nvcc é vazio.
#ifdef __CUDACC__
#define GENESE_HD __host__ __device__
#else
#define GENESE_HD
#endif

namespace genese {

/// Limites que dimensionam os arrays locais do código compartilhado CPU/GPU (brain_math.hpp).
constexpr int kBrainMaxIn = 80;      ///< entradas da rede do voxel
constexpr int kBrainMaxHidden = 64;  ///< neurônios ocultos
constexpr int kBrainMaxOut = 48;     ///< saídas da rede do voxel
constexpr int kBrainMaxConv = 3;     ///< camadas de convolução da visão
constexpr int kBrainLanes = 256;     ///< "faixas" das reduções de ordem fixa (= threads do bloco da GPU)
constexpr int kBrainSides = 6;       ///< faces do voxel: +x, −x, +y, −y, +z, −z (o lado oposto de d é d^1)
constexpr int kBrainGlobalSenses = 8;///< sentidos globais fora a visão: equilíbrio (6) + rumo (2)
constexpr int kBrainLocalSenses = 6; ///< por voxel: tato, estiramento, velocidade (3), altura sobre o chão
constexpr int kBrainIdentity = 6;    ///< por voxel: posição de repouso (3) e tecido (3)
constexpr int kBrainClock = 2;       ///< por voxel: sen e cos do relógio com a fase do voxel

/// Uma camada de pesos dentro do vetor de genes: W (nW números) seguido de b (nB números).
struct BrainLayer {
    int offW = 0, nW = 0, offB = 0, nB = 0;
    int fanIn = 1;          ///< nº de entradas de cada neurônio (escala da inicialização e da mutação: √(3/fanIn))
    bool isOutput = false;  ///< camada de saída da rede do voxel: começa em ZERO (cérebro "mudo")
    const char* name = "";
};

/// Deslocamentos dos pesos em forma de struct simples (sem std::vector), para passar ao kernel da GPU.
struct BrainOffsets {
    int convW[kBrainMaxConv] = {0, 0, 0}, convB[kBrainMaxConv] = {0, 0, 0};
    int denseW = 0, denseB = 0;
    int hidW = 0, hidB = 0, outW = 0, outB = 0;
    int visionTotal = 0, total = 0;
};

/// Mapa dos pesos: as camadas na ordem em que aparecem no vetor de genes.
struct BrainLayout {
    std::vector<BrainLayer> layers;
    int total = 0;
    int visionTotal = 0;     ///< genes da rede de visão (as camadas de visão vêm primeiro)
    int numVisionLayers = 0; ///< convoluções + a densa
    int hidLayer = 0;        ///< índice da camada oculta do voxel em `layers`
    int outLayer = 0;        ///< índice da camada de saída do voxel
};

struct BrainSpec {
    // ----- Visão (faixa 1D) -----
    int visionSamples = 61;      ///< amostras da faixa (ímpar: a do meio é o centro de massa)
    double visionStep = 0.05;    ///< distância entre amostras [m] (= a célula do terreno)
    double visionScale = 0.3;    ///< a altura relativa é dividida por isto e cortada em [−1, 1] [m]
    int numConv = 3;             ///< camadas de convolução (1 a 3)
    int convFilters[kBrainMaxConv] = {6, 8, 8};
    int convKernel[kBrainMaxConv] = {5, 5, 3};
    int convPool[kBrainMaxConv] = {2, 2, 3};   ///< max-pooling (sem sobreposição) depois de cada convolução
    int latent = 12;             ///< números que a visão entrega a cada voxel
    int columns = 1;             ///< colunas laterais da visão (a grade 2D fica para o terreno 2D: só 1 é aceito)

    // ----- Rede por voxel -----
    int hidden = 32;             ///< neurônios ocultos (tanh)
    int msgChannels = 2;         ///< canais de mensagem por lado
    int memory = 4;              ///< valores de memória recorrente por voxel
    int period = 4;              ///< o cérebro decide a cada `period` quadros (4 → 15 Hz), com interpolação linear do δ

    // ----- Escalas dos sentidos (todos contínuos: sem limiares duros) -----
    double touchScale = 0.01;    ///< tato: clip(1 − altura/touchScale, 0, 1) [m] (1 cm)
    double heightScale = 0.5;    ///< altura do voxel sobre o chão: clip(h/heightScale, 0, 1) [m]
    double speedScale = 2.0;     ///< velocidades (voxel e centro de massa) ÷ speedScale, cortadas em [−1, 1] [m/s]
    double cmHeightScale = 1.0;  ///< altura do centro de massa sobre o chão [m]

    // ----- Máscaras de ablação (plano §5.5): 0 = tudo ligado -----
    int maskVision = 0;          ///< 1 = os `latent` números da visão entram ZERADOS
    int maskSenses = 0;          ///< 1 = só relógio e identidade (+ mensagens e memória): tato, estiramento, velocidade, altura,
                                 ///<     equilíbrio, rumo e visão entram ZERADOS

    // ===== derivados =====
    GENESE_HD int numInputs() const { return kBrainLocalSenses + kBrainIdentity + kBrainClock + kBrainSides * msgChannels + memory + kBrainGlobalSenses + latent; }
    /// Entradas que vêm ANTES dos globais (a rede soma os globais à parte, uma vez por bicho).
    GENESE_HD int numLocalInputs() const { return numInputs() - kBrainGlobalSenses - latent; }
    GENESE_HD int numOutputs() const { return 1 + kBrainSides * msgChannels + memory; }
    GENESE_HD int numGlobals() const { return kBrainGlobalSenses + latent; }
    /// Estado recorrente por voxel: mensagens de saída (6·M) + memória.
    GENESE_HD int stateStride() const { return kBrainSides * msgChannels + memory; }

    /// Comprimento da faixa depois de cada convolução + pooling (índice 0 = a faixa de entrada).
    GENESE_HD int stageLength(int stage) const {
        int L = visionSamples;
        for (int s = 0; s < stage; ++s) L /= convPool[s];
        return L;
    }
    /// Números que saem do último pooling (entrada da camada densa da visão).
    GENESE_HD int flatSize() const { return convFilters[numConv - 1] * stageLength(numConv); }

    /// Valida os limites que o código compartilhado assume. Devolve texto vazio se estiver tudo certo.
    const char* check() const {
        if (columns != 1) return "BrainSpec: só columns = 1 é suportado (a grade 2D fica para o terreno 2D)";
        if (numConv < 1 || numConv > kBrainMaxConv) return "BrainSpec: numConv fora de 1..3";
        if (visionSamples < 3 || visionSamples % 2 == 0) return "BrainSpec: visionSamples deve ser ímpar e >= 3";
        for (int s = 0; s < numConv; ++s)
            if (convFilters[s] < 1 || convKernel[s] < 1 || convKernel[s] % 2 == 0 || convPool[s] < 1) return "BrainSpec: convolução inválida";
        if (stageLength(numConv) < 1) return "BrainSpec: a faixa some nos poolings";
        if (latent < 1 || hidden < 1 || hidden > kBrainMaxHidden) return "BrainSpec: latent/hidden fora dos limites";
        if (msgChannels < 1 || memory < 0) return "BrainSpec: canais/memória inválidos";
        if (numInputs() > kBrainMaxIn || numOutputs() > kBrainMaxOut) return "BrainSpec: entradas/saídas além do limite do código compartilhado";
        if (period < 1) return "BrainSpec: period deve ser >= 1";
        return "";
    }

    /// Mapa dos pesos. Cada camada: W (saída × entrada, linha = neurônio) e depois b. Convoluções: W[f][c][k].
    BrainLayout layout() const {
        BrainLayout L;
        auto add = [&](const char* name, int nOut, int fanIn, bool isOutput) {
            BrainLayer l;
            l.name = name;
            l.fanIn = fanIn;
            l.nW = nOut * fanIn;
            l.nB = nOut;
            l.offW = L.total;
            l.offB = L.total + l.nW;
            l.isOutput = isOutput;
            L.total += l.nW + l.nB;
            L.layers.push_back(l);
        };
        static const char* convNames[kBrainMaxConv] = {"conv1", "conv2", "conv3"};
        int cin = 1;
        for (int s = 0; s < numConv; ++s) {
            add(convNames[s], convFilters[s], cin * convKernel[s], false);
            cin = convFilters[s];
        }
        add("vision_dense", latent, flatSize(), false);
        L.numVisionLayers = static_cast<int>(L.layers.size());
        L.visionTotal = L.total;
        L.hidLayer = static_cast<int>(L.layers.size());
        add("hidden", hidden, numInputs(), false);
        L.outLayer = static_cast<int>(L.layers.size());
        add("output", numOutputs(), hidden, true);
        return L;
    }
    int numGenes() const { return layout().total; }
    /// O mesmo mapa em forma de struct simples (para o kernel da GPU).
    BrainOffsets offsets() const {
        const BrainLayout L = layout();
        BrainOffsets o;
        for (int s = 0; s < numConv; ++s) { o.convW[s] = L.layers[s].offW; o.convB[s] = L.layers[s].offB; }
        const BrainLayer& d = L.layers[numConv];
        o.denseW = d.offW; o.denseB = d.offB;
        o.hidW = L.layers[L.hidLayer].offW; o.hidB = L.layers[L.hidLayer].offB;
        o.outW = L.layers[L.outLayer].offW; o.outB = L.layers[L.outLayer].offB;
        o.visionTotal = L.visionTotal; o.total = L.total;
        return o;
    }

    /// O plano (§3.4): 976 + 2.193 = 3.169 genes.
    static BrainSpec complete() { return BrainSpec(); }
    /// A "média" do plano (§3.7), só para o piloto: 436 + 777 = 1.213 genes.
    static BrainSpec medium() {
        BrainSpec s;
        s.numConv = 2;
        s.convFilters[0] = 4; s.convFilters[1] = 4; s.convFilters[2] = 0;
        s.convKernel[0] = 5; s.convKernel[1] = 5; s.convKernel[2] = 1;
        s.convPool[0] = 2; s.convPool[1] = 3; s.convPool[2] = 1;
        s.latent = 8;
        s.hidden = 16;
        s.msgChannels = 1;
        s.memory = 2;
        return s;
    }

    bool operator==(const BrainSpec& o) const {
        if (visionSamples != o.visionSamples || visionStep != o.visionStep || visionScale != o.visionScale || numConv != o.numConv ||
            latent != o.latent || columns != o.columns || hidden != o.hidden || msgChannels != o.msgChannels || memory != o.memory ||
            period != o.period || touchScale != o.touchScale || heightScale != o.heightScale || speedScale != o.speedScale ||
            cmHeightScale != o.cmHeightScale || maskVision != o.maskVision || maskSenses != o.maskSenses)
            return false;
        for (int s = 0; s < numConv; ++s)
            if (convFilters[s] != o.convFilters[s] || convKernel[s] != o.convKernel[s] || convPool[s] != o.convPool[s]) return false;
        return true;
    }
    bool operator!=(const BrainSpec& o) const { return !(*this == o); }
};

}  // namespace genese
