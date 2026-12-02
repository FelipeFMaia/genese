// =============================================================================
// brain.cpp — O cérebro em execução e as operações sobre os genes (ver brain.hpp)
// -----------------------------------------------------------------------------
// O cérebro é o controle de NÍVEL 2 (PROJETO_TECNICO §7): uma rede pequena com pesos
// COMPARTILHADOS por todos os voxels, que lê sentidos (tato, estiramento, velocidade,
// altura, equilíbrio, rumo, visão do terreno à frente), conversa com os vizinhos de face
// por mensagens e devolve, para cada músculo, um desvio δ na fase do ritmo.
//   • BrainRuntime::think: uma decisão (a cada `period` quadros). A matemática vem de
//     brain_math.hpp, a MESMA que o kernel da GPU executa (gpu/brain_gpu.cuh).
//   • brainInit / brainMutate / brainRelease / brainMedian: as operações do algoritmo
//     evolutivo sobre os pesos (sorteio, mutação, liberação de sentidos entre etapas
//     da evolução incremental e consenso da predação por síntese).
// Determinismo: soma em ordem fixa, sem libm (det::exp/det::log) e PCG32 com fluxo próprio.
// =============================================================================
#include "brain.hpp"

#include <algorithm>
#include <cmath>

#include "../math/detmath.hpp"

namespace genese {

// Monta o cérebro em execução de UM bicho: guarda os pesos e a topologia estática e PRÉ-ALOCA todos os
// buffers (estado de mensagens em 2 cópias, δ antigo e novo por músculo, faixa de visão, áreas de trabalho),
// para que think() nunca aloque memória (regra do laço de simulação).
BrainRuntime::BrainRuntime(const BrainSpec& spec, std::vector<double> weights, BrainStatic st, double frequency)
    : spec_(spec), off_(spec.offsets()), w_(std::move(weights)), st_(std::move(st)), freq_(frequency) {
    const size_t stride = static_cast<size_t>(spec_.stateStride());
    state_.assign(2 * static_cast<size_t>(st_.nv) * stride, 0.0);
    deltaOld_.assign(st_.nm, 0.0);
    deltaNew_.assign(st_.nm, 0.0);
    strip_.assign(spec_.visionSamples, 0.0);
    scratch_.assign(bm::visionScratchSize(spec_), 0.0);
    latent_.assign(spec_.latent, 0.0);
    G_.assign(spec_.hidden, 0.0);
    gAll_.assign(spec_.numGlobals(), 0.0);
}

// Converte o δ por MÚSCULO em δ por VOXEL (0 nos voxels que não são músculo); só para o visualizador.
std::vector<double> BrainRuntime::deltaPerVoxel() const {
    std::vector<double> d(st_.nv, 0.0);
    for (int v = 0; v < st_.nv; ++v)
        if (st_.muscleRef[v] >= 0) d[v] = deltaNew_[st_.muscleRef[v]];
    return d;
}

// Uma DECISÃO do cérebro (a cada `period` quadros): (1) reduções de ordem fixa e referencial do corpo;
// (2) faixa de visão e rede de visão, uma vez por bicho; (3) a MLP de cada voxel, em ordem crescente,
// lendo as mensagens que os vizinhos de face escreveram na decisão ANTERIOR (buffer duplo, por isso
// a ordem dos voxels não importa) e escrevendo as novas + o desvio de fase δ dos músculos (2·z).
// O mesmo cálculo roda na GPU (gpu/brain_gpu.cuh), com as mesmas funções de brain_math.hpp.
void BrainRuntime::think(const SoftBody& body, const Terrain* terrain) {
    const TerrainHeight H{terrain};
    const std::vector<Vec3>& x = body.positions();
    const std::vector<Vec3>& v = body.velocities();
    const int M = spec_.msgChannels, S = spec_.stateStride(), mem = spec_.memory;
    const int cur = decisions_ & 1;  // buffer lido (decisão anterior); o outro recebe as saídas desta
    double* stCur = &state_[static_cast<size_t>(cur) * st_.nv * S];
    double* stNew = &state_[static_cast<size_t>(1 - cur) * st_.nv * S];

    // (1) Reduções de ordem fixa e referencial do corpo.
    double red[bm::kBrainReductions];
    reduceFixed(st_, x.data(), v.data(), red, partial_);
    bm::computeFrame(spec_, red, st_.totalMass, H, frame_);

    // (2) Faixa de visão e rede de visão (uma vez por bicho). Lesão "pista falsa": a faixa da pista plana (zeros).
    for (int j = 0; j < spec_.visionSamples; ++j) strip_[j] = lesion_.flatVision ? 0.0 : bm::visionSample(spec_, frame_, H, j);
    if (spec_.maskSenses) std::fill(strip_.begin(), strip_.end(), 0.0);
    bm::visionForward(spec_, off_, w_.data(), strip_.data(), scratch_.data(), latent_.data(), 0, 1, bm::NoSync());
    for (int i = 0; i < kBrainGlobalSenses; ++i) gAll_[i] = frame_.g[i];
    for (int i = 0; i < spec_.latent; ++i) gAll_[kBrainGlobalSenses + i] = (spec_.maskVision || spec_.maskSenses) ? 0.0 : latent_[i];
    for (int h = 0; h < spec_.hidden; ++h) G_[h] = bm::globalPart(spec_, off_, w_.data(), gAll_.data(), h);

    // (3) A rede de cada voxel, em ordem crescente (cada voxel só escreve o seu próprio estado: sem dependência de ordem).
    const double t = body.time();
    double P[8][3], V[8][3], sides[kBrainMaxIn], out[kBrainMaxOut];
    for (int vx = 0; vx < st_.nv; ++vx) {
        for (int c = 0; c < 8; ++c) {
            const int p = st_.corners[static_cast<size_t>(vx) * 8 + c];
            P[c][0] = x[p].x; P[c][1] = x[p].y; P[c][2] = x[p].z;
            V[c][0] = v[p].x; V[c][1] = v[p].y; V[c][2] = v[p].z;
        }
        // Mensagens que chegam pelo lado d: a saída do vizinho n(vx, d) pelo lado OPOSTO (d^1), canal por canal.
        for (int d = 0; d < kBrainSides; ++d) {
            const int nb = st_.neigh[static_cast<size_t>(vx) * 6 + d];
            for (int c = 0; c < M; ++c)
                sides[d * M + c] = (nb < 0 || lesion_.zeroMessages) ? 0.0 : stCur[static_cast<size_t>(nb) * S + (d ^ 1) * M + c];
        }
        const double* memIn = stCur + static_cast<size_t>(vx) * S + kBrainSides * M;
        bm::voxelDecide(spec_, off_, w_.data(), G_.data(), &st_.ident[static_cast<size_t>(vx) * kBrainIdentity], st_.phase[vx], freq_,
                        t, P, V, st_.volRest0[vx], frame_, sides, memIn, lesion_.zeroTouch ? 1 : 0, H, out);
        // Saídas: [0] = z; [1 .. 6M] = mensagens (lado d, canal c em 1 + d·M + c); depois a memória.
        double* mine = stNew + static_cast<size_t>(vx) * S;
        for (int i = 0; i < kBrainSides * M; ++i) mine[i] = out[1 + i];
        for (int i = 0; i < mem; ++i) mine[kBrainSides * M + i] = out[1 + kBrainSides * M + i];
        const int mr = st_.muscleRef[vx];
        if (mr >= 0) {
            deltaOld_[mr] = deltaNew_[mr];
            deltaNew_[mr] = lesion_.zeroDelta ? 0.0 : 2.0 * out[0];
        }
    }
    ++decisions_;
}

// -----------------------------------------------------------------------------
// Genes do cérebro
// -----------------------------------------------------------------------------
void brainInit(const BrainSpec& spec, std::vector<double>& w, uint64_t runSeed, uint64_t streamId) {
    const BrainLayout L = spec.layout();
    w.assign(static_cast<size_t>(L.total), 0.0);
    Rng rng(runSeed * 0x9E3779B97F4A7C15ULL ^ 0x4252414E494E4954ULL /* "BRANINIT" */, streamId);
    for (const BrainLayer& l : L.layers) {
        if (l.isOutput) continue;  // a camada de saída começa em ZERO: cérebro mudo = bicho cego
        const double g = std::sqrt(3.0 / static_cast<double>(l.fanIn));
        for (int i = 0; i < l.nW; ++i) w[l.offW + i] = rng.uniform(-g, g);
        for (int i = 0; i < l.nB; ++i) w[l.offB + i] = rng.uniform(-g, g);
    }
}

// Mutação do cérebro: soma ruído gaussiano em TODOS os pesos, com um σ por chamada sorteado
// log-uniforme em [0,01; 0,3] e escalado por √(3/fan_in) de cada camada. Só det::log/det::exp (libm proibida).
void brainMutate(const BrainSpec& spec, std::vector<double>& w, Rng& rng) {
    const BrainLayout L = spec.layout();
    // σ log-uniforme em [0,01; 0,3]: alguns filhos ajustam fino, outros saltam (cobre a incerteza sobre o σ certo).
    const double lnLo = det::log(0.01), lnHi = det::log(0.3);
    const double sigma = det::exp(lnLo + (lnHi - lnLo) * rng.uniform());
    for (const BrainLayer& l : L.layers) {
        const double sd = sigma * std::sqrt(3.0 / static_cast<double>(l.fanIn));
        for (int i = 0; i < l.nW; ++i) w[l.offW + i] += rng.normal(0.0, sd);
        for (int i = 0; i < l.nB; ++i) w[l.offB + i] += rng.normal(0.0, sd);
    }
}

// Liberação de sentidos na troca de etapa da evolução incremental: ver o contrato em brain.hpp.
// As colunas das entradas liberadas começam em zero exato, então a nota não muda no instante da troca.
std::string brainRelease(const BrainSpec& from, const BrainSpec& to, std::vector<double>& w, uint64_t runSeed, uint64_t streamId) {
    BrainSpec a = from, b = to;  // o formato (tamanhos, escalas, período) tem de ser o mesmo; só as máscaras podem mudar
    a.maskVision = b.maskVision = 0;
    a.maskSenses = b.maskSenses = 0;
    if (a != b) return "o formato do cérebro difere entre a origem e a etapa (só as máscaras podem mudar)";
    const int lf = brainMaskLevel(from), lt = brainMaskLevel(to);
    if (lt > lf) return std::string("mascarar de novo um sentido já liberado não é permitido (") + brainMaskName(lf) + "->" + brainMaskName(lt) + ")";
    const BrainLayout L = to.layout();
    if (w.size() != static_cast<size_t>(L.total)) return "o cérebro do genoma tem um número de genes diferente do formato";
    if (lt == lf) return "";
    const int nIn = to.numInputs(), nLocal = to.numLocalInputs();
    const int hidW = L.layers[L.hidLayer].offW;
    // Zera as colunas [c0, c0 + n) da camada oculta (W1[h][j], linha = neurônio): são as entradas recém-liberadas.
    auto zeroColumns = [&](int c0, int n) {
        for (int h = 0; h < to.hidden; ++h)
            for (int j = 0; j < n; ++j) w[static_cast<size_t>(hidW + h * nIn + c0 + j)] = 0.0;
    };
    if (lf == 2) {                                 // os sentidos foram liberados
        zeroColumns(0, kBrainLocalSenses);          // tato, estiramento, velocidade (3), altura: as entradas 0..5
        zeroColumns(nLocal, kBrainGlobalSenses);    // equilíbrio (6) e rumo (2): os 8 primeiros globais
    }
    if (lt == 0) {                                 // a visão foi liberada
        zeroColumns(nLocal + kBrainGlobalSenses, to.latent);
        // Rede de visão (convoluções + densa): Xavier, como em brainInit, num fluxo PCG32 próprio ("BRAINVIS") por indivíduo.
        Rng rng(runSeed * 0x9E3779B97F4A7C15ULL ^ 0x425241494E564953ULL /* "BRAINVIS" */, streamId);
        for (int li = 0; li < L.numVisionLayers; ++li) {
            const BrainLayer& l = L.layers[li];
            const double g = std::sqrt(3.0 / static_cast<double>(l.fanIn));
            for (int i = 0; i < l.nW; ++i) w[static_cast<size_t>(l.offW + i)] = rng.uniform(-g, g);
            for (int i = 0; i < l.nB; ++i) w[static_cast<size_t>(l.offB + i)] = rng.uniform(-g, g);
        }
    }
    return "";
}

// Mediana elemento a elemento (nº par: média dos dois centrais), para a predação por síntese. Ordena cada
// coluna com std::sort; o vetor ordenado é único, então o resultado não depende da ordem de entrada dos pesos iguais.
std::vector<double> brainMedian(const std::vector<const std::vector<double>*>& brains) {
    std::vector<double> out;
    if (brains.empty()) return out;
    const size_t n = brains[0]->size();
    out.resize(n);
    std::vector<double> col(brains.size());
    for (size_t i = 0; i < n; ++i) {
        for (size_t k = 0; k < brains.size(); ++k) col[k] = (*brains[k])[i];
        std::sort(col.begin(), col.end());
        const size_t m = col.size();
        out[i] = m % 2 ? col[m / 2] : 0.5 * (col[m / 2 - 1] + col[m / 2]);
    }
    return out;
}

}  // namespace genese
