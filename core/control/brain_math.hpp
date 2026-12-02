// =============================================================================
// brain_math.hpp — A matemática do cérebro, escrita UMA VEZ para a CPU, o WASM e a GPU
// -----------------------------------------------------------------------------
// Este arquivo é compilado três vezes: pelo compilador do C++ (nativo), pelo Emscripten (site) e
// pelo nvcc (kernel `brainKernel`, gpu/brain_gpu.cuh). `GENESE_HD` vira `__host__ __device__` no nvcc
// e some nos outros. A garantia de determinismo do projeto (a mesma criatura anda igual no treino e
// no site) depende de os DOIS lados executarem as MESMAS contas na MESMA ordem:
//   • `exp`/`tanh`/`sin` aqui são cópias LITERAIS de det::exp/det::tanh/det::sin (core/math/detmath.hpp,
//     que não é tocado); só `floor` e `ldexp` (operações exatas em IEEE) vêm da biblioteca;
//   • toda soma é um laço de índice crescente, sem reordenar (o CUDA compila com --fmad=false e o C++
//     com -ffp-contract=off: sem FMA);
//   • as REDUÇÕES que alimentam o cérebro (centro de massa, velocidade do centro de massa, eixos do
//     corpo) usam `kBrainLanes` = 256 somas parciais (o ponto i vai para a faixa i mod 256, somado em
//     ordem crescente de i) e depois uma árvore binária fixa (w = 128, 64, ..., 1: parcial[k] += parcial[k+w]).
//     É exatamente o que um bloco de 256 threads faz na GPU; a CPU o emula. Não reaproveita a soma
//     sequencial de SoftBody::centerOfMass (que não é igual à da GPU).
//
// O que há aqui (docs/PLANO_SENTIDOS_2026-11-27.md §3):
//   • primitivas: convolução 1D com zeros na borda, max-pooling sem sobreposição, camada densa;
//   • `visionForward`: a rede de visão (convoluções + densa) sobre a faixa de alturas;
//   • `computeFrame`: o "referencial do corpo" e os 8 sentidos globais a partir das reduções;
//   • `localSenses` e `voxelDecide`: os sentidos de um voxel e a rede por voxel (uma passagem).
// =============================================================================
#pragma once

#include <cmath>

#include "brain_spec.hpp"

namespace genese::bm {

// -----------------------------------------------------------------------------
// Funções determinísticas (cópias literais de core/math/detmath.hpp)
// -----------------------------------------------------------------------------
GENESE_HD inline double bsin(double x) {
    const double PI = 3.14159265358979323846, TWO_PI = 6.28318530717958647692, HALF_PI = 1.57079632679489661923;
    const double k = ::floor(x / TWO_PI + 0.5);
    double r = x - k * TWO_PI;
    if (r > HALF_PI) r = PI - r;
    else if (r < -HALF_PI) r = -PI - r;
    const double r2 = r * r;
    double p = 1.0 / 355687428096000.0;
    p = p * r2 - 1.0 / 1307674368000.0;
    p = p * r2 + 1.0 / 6227020800.0;
    p = p * r2 - 1.0 / 39916800.0;
    p = p * r2 + 1.0 / 362880.0;
    p = p * r2 - 1.0 / 5040.0;
    p = p * r2 + 1.0 / 120.0;
    p = p * r2 - 1.0 / 6.0;
    return r + r * r2 * p;
}

// exp(x) = 2^k · e^r, com k = round(x / ln 2) e r = x − k·ln 2 (|r| ≤ ln2/2), e e^r por polinômio de Taylor;
// 2^k entra por ldexp (exato). Cópia literal de det::exp; satura em x > 709 e devolve 0 abaixo de −745.
GENESE_HD inline double bexp(double x) {
    const double LN2 = 0.69314718055994530942;
    if (x > 709.0) x = 709.0;
    if (x < -745.0) return 0.0;
    const double k = ::floor(x / LN2 + 0.5);
    const double r = x - k * LN2;
    double p = 1.0 / 6227020800.0;
    p = p * r + 1.0 / 479001600.0;
    p = p * r + 1.0 / 39916800.0;
    p = p * r + 1.0 / 3628800.0;
    p = p * r + 1.0 / 362880.0;
    p = p * r + 1.0 / 40320.0;
    p = p * r + 1.0 / 5040.0;
    p = p * r + 1.0 / 720.0;
    p = p * r + 1.0 / 120.0;
    p = p * r + 1.0 / 24.0;
    p = p * r + 1.0 / 6.0;
    p = p * r + 0.5;
    p = p * r + 1.0;
    p = p * r + 1.0;
    return ::ldexp(p, static_cast<int>(k));
}

/// tanh(x) = (e^{2x} − 1)/(e^{2x} + 1), saturando em ±1 (cópia de det::tanh).
GENESE_HD inline double btanh(double x) {
    if (x > 20.0) return 1.0;
    if (x < -20.0) return -1.0;
    const double e2 = bexp(2.0 * x);
    return (e2 - 1.0) / (e2 + 1.0);
}

/// Corta x em [lo, hi] (NaN passa, e o detector de NaN da física invalida a avaliação).
GENESE_HD inline double clip(double x, double lo, double hi) { return x < lo ? lo : (x > hi ? hi : x); }

// -----------------------------------------------------------------------------
// Camadas (um neurônio de saída por chamada; a soma é um laço de índice crescente)
// -----------------------------------------------------------------------------

/// Saída (filtro f, posição pos) de uma convolução 1D com `cin` canais de entrada de comprimento L, núcleo K (ímpar),
/// zeros na borda ("same") e tanh. W[f][c][k] (linhas de cin·K), b[f]. Entrada em formato [canal][posição].
GENESE_HD inline double convOut(const double* W, const double* b, const double* in, int cin, int L, int K, int f, int pos) {
    double acc = b[f];
    const int pad = K / 2;
    for (int c = 0; c < cin; ++c)
        for (int k = 0; k < K; ++k) {
            const int idx = pos + k - pad;
            if (idx >= 0 && idx < L) acc += W[(f * cin + c) * K + k] * in[c * L + idx];
        }
    return btanh(acc);
}

/// Max-pooling sem sobreposição: máximo de `pool` valores consecutivos do canal c, janela p.
GENESE_HD inline double poolOut(const double* in, int L, int pool, int c, int p) {
    double m = in[c * L + p * pool];
    for (int j = 1; j < pool; ++j) {
        const double v = in[c * L + p * pool + j];
        if (v > m) m = v;
    }
    return m;
}

/// Neurônio de uma camada densa com tanh: b[o] + Σ_j W[o·nIn + j]·in[j].
GENESE_HD inline double denseOut(const double* W, const double* b, const double* in, int nIn, int o) {
    double acc = b[o];
    for (int j = 0; j < nIn; ++j) acc += W[o * nIn + j] * in[j];
    return btanh(acc);
}

// -----------------------------------------------------------------------------
// Rede de visão
// -----------------------------------------------------------------------------

/// Sincronização "nenhuma" (CPU: uma thread só). Na GPU, o kernel passa um objeto cujo operator() é __syncthreads().
struct NoSync { GENESE_HD void operator()() const {} };

/// Tamanho (em doubles) da área de trabalho de visionForward.
GENESE_HD inline int visionScratchSize(const BrainSpec& sp) {
    int n = 0;
    for (int s = 0; s < sp.numConv; ++s) n += sp.convFilters[s] * (sp.stageLength(s) + sp.stageLength(s + 1));
    return n;
}

/// Rede de visão: faixa (visionSamples números em [−1, 1]) → convoluções (tanh) com max-pooling → densa (tanh) → `latent`.
/// `w` = vetor de genes inteiro. `scratch` = visionScratchSize(sp) doubles. Pode rodar em paralelo (tid/nt) com `sync`
/// entre as camadas; cada neurônio é calculado por inteiro por uma só thread, na mesma ordem, então o resultado
/// independe de tid/nt.
template <class Sync>
GENESE_HD inline void visionForward(const BrainSpec& sp, const BrainOffsets& off, const double* w, const double* strip,
                                    double* scratch, double* latent, int tid, int nt, Sync sync) {
    const double* cur = strip;
    int cin = 1;
    double* area = scratch;
    for (int s = 0; s < sp.numConv; ++s) {
        const int F = sp.convFilters[s], K = sp.convKernel[s], pool = sp.convPool[s];
        const int L = sp.stageLength(s), Lp = sp.stageLength(s + 1);
        double* act = area;
        double* pooled = area + F * L;
        area = pooled + F * Lp;
        for (int e = tid; e < F * L; e += nt) act[e] = convOut(w + off.convW[s], w + off.convB[s], cur, cin, L, K, e / L, e % L);
        sync();
        for (int e = tid; e < F * Lp; e += nt) pooled[e] = poolOut(act, L, pool, e / Lp, e % Lp);
        sync();
        cur = pooled;
        cin = F;
    }
    const int flat = sp.flatSize();
    for (int o = tid; o < sp.latent; o += nt) latent[o] = denseOut(w + off.denseW, w + off.denseB, cur, flat, o);
    sync();
}

// -----------------------------------------------------------------------------
// Referencial do corpo e sentidos globais
// -----------------------------------------------------------------------------

/// Número de quantidades somadas nas reduções de ordem fixa: Σ m·x (3), Σ m·v (3), Σ α·x (3), Σ β·x (3).
constexpr int kBrainReductions = 12;

/// Termos de UM ponto para as reduções: x e v em coordenadas GLOBAIS (double). α e β são os pesos do ajuste afim
/// (Müller et al. 2005, "shape matching": F·e_x = Σ α_i x_i e F·e_y = Σ β_i x_i; ver BrainStatic em senses.hpp).
GENESE_HD inline void pointTerms(double m, double alpha, double beta, double x0, double x1, double x2, double v0, double v1,
                                 double v2, double* t) {
    t[0] = m * x0; t[1] = m * x1; t[2] = m * x2;
    t[3] = m * v0; t[4] = m * v1; t[5] = m * v2;
    t[6] = alpha * x0; t[7] = alpha * x1; t[8] = alpha * x2;
    t[9] = beta * x0; t[10] = beta * x1; t[11] = beta * x2;
}

/// O referencial do corpo e os sentidos globais de uma decisão.
struct BrainFrame {
    double cmx = 0, cmy = 0, cmz = 0;   ///< centro de massa [m]
    double fx = 1, fz = 0;              ///< "frente" horizontal (ĥ, o eixo x do corpo deformado projetado no chão)
    double sx = 0, sz = -1;             ///< lado horizontal: s = (fz, 0, −fx)
    double groundCm = 0;                ///< altura do chão sob o centro de massa, H(x_cm)
    double g[kBrainGlobalSenses] = {};  ///< equilíbrio (6) e rumo (2), já mascarados
};

/// Monta o referencial e os 8 sentidos globais a partir das 12 reduções (`red`) e da massa total.
///   g[0], g[1]: o eixo "de cima" do corpo (F·e_y, normalizado) projetado na frente e no lado (equilíbrio);
///   g[2], g[3], g[4]: velocidade do centro de massa na frente, para cima e no lado, ÷ speedScale, em [−1, 1];
///   g[5]: altura do centro de massa sobre o chão ÷ cmHeightScale, em [0, 1];
///   g[6], g[7]: rumo ĥ = (hx, hz)/|(hx, hz)|, com h = F·e_x = Σ α_i x_i.
template <class HFn>
GENESE_HD inline void computeFrame(const BrainSpec& sp, const double* red, double totalMass, HFn H, BrainFrame& fr) {
    fr.cmx = red[0] / totalMass; fr.cmy = red[1] / totalMass; fr.cmz = red[2] / totalMass;
    const double vcx = red[3] / totalMass, vcy = red[4] / totalMass, vcz = red[5] / totalMass;
    const double hx = red[6], hz = red[8];
    const double ux = red[9], uy = red[10], uz = red[11];
    double nh = ::sqrt(hx * hx + hz * hz);
    if (nh < 1e-6) nh = 1e-6;
    fr.fx = hx / nh; fr.fz = hz / nh;
    fr.sx = fr.fz; fr.sz = -fr.fx;
    fr.groundCm = H(fr.cmx);
    double nu = ::sqrt(ux * ux + uy * uy + uz * uz);
    if (nu < 1e-6) nu = 1e-6;
    const double unx = ux / nu, unz = uz / nu;
    (void)uy;
    const double vf = vcx * fr.fx + vcz * fr.fz, vs = vcx * fr.sx + vcz * fr.sz;
    fr.g[0] = unx * fr.fx + unz * fr.fz;
    fr.g[1] = unx * fr.sx + unz * fr.sz;
    fr.g[2] = clip(vf / sp.speedScale, -1.0, 1.0);
    fr.g[3] = clip(vcy / sp.speedScale, -1.0, 1.0);
    fr.g[4] = clip(vs / sp.speedScale, -1.0, 1.0);
    fr.g[5] = clip((fr.cmy - fr.groundCm) / sp.cmHeightScale, 0.0, 1.0);
    fr.g[6] = fr.fx;
    fr.g[7] = fr.fz;
    if (sp.maskSenses)
        for (int i = 0; i < kBrainGlobalSenses; ++i) fr.g[i] = 0.0;
}

/// Amostra j da faixa de visão: altura do chão em x_cm + ĥx·offset, relativa à do chão sob o corpo, ÷ visionScale, em [−1, 1].
/// O offset vai de −(S−1)/2 a +(S−1)/2 passos (simétrico: o bicho anda nos dois sentidos na pista espelhada).
template <class HFn>
GENESE_HD inline double visionSample(const BrainSpec& sp, const BrainFrame& fr, HFn H, int j) {
    const double offset = static_cast<double>(j - (sp.visionSamples - 1) / 2) * sp.visionStep;
    return clip((H(fr.cmx + fr.fx * offset) - fr.groundCm) / sp.visionScale, -1.0, 1.0);
}

// -----------------------------------------------------------------------------
// O voxel
// -----------------------------------------------------------------------------

/// Volume do voxel pela integração reduzida de 1 ponto (det J no centro), a mesma conta da física (soft_body.cpp, centerVolume).
GENESE_HD inline double voxelVolume(const double (*P)[3]) {
    double Ju[3], Jv[3], Jw[3];
    for (int a = 0; a < 3; ++a) {
        Ju[a] = (P[1][a] - P[0][a] + P[3][a] - P[2][a] + P[5][a] - P[4][a] + P[7][a] - P[6][a]) * 0.25;
        Jv[a] = (P[2][a] - P[0][a] + P[3][a] - P[1][a] + P[6][a] - P[4][a] + P[7][a] - P[5][a]) * 0.25;
        Jw[a] = (P[4][a] - P[0][a] + P[5][a] - P[1][a] + P[6][a] - P[2][a] + P[7][a] - P[3][a]) * 0.25;
    }
    const double A0 = Jv[1] * Jw[2] - Jv[2] * Jw[1];
    const double A1 = Jv[2] * Jw[0] - Jv[0] * Jw[2];
    const double A2 = Jv[0] * Jw[1] - Jv[1] * Jw[0];
    return Ju[0] * A0 + Ju[1] * A1 + Ju[2] * A2;
}

/// Os 6 sentidos locais de um voxel (P, V = posição e velocidade dos 8 cantos, em coordenadas globais):
///   [0] tato: média nos 8 cantos de clip(1 − (y − H(x))/touchScale, 0, 1);
///   [1] estiramento (fuso muscular): clip(V/V0 − 1, −1, 1), Pigozzi 2022 (área ÷ repouso);
///   [2..4] velocidade média dos cantos na frente, para cima e no lado, ÷ speedScale, em [−1, 1];
///   [5] altura do centro do voxel sobre o chão, clip(h/heightScale, 0, 1) (o "bigode" local).
template <class HFn>
GENESE_HD inline void localSenses(const BrainSpec& sp, const double (*P)[3], const double (*V)[3], double volRest0,
                                  const BrainFrame& fr, HFn H, double* out) {
    double touch = 0.0, vx = 0.0, vy = 0.0, vz = 0.0, cx = 0.0, cy = 0.0;
    for (int c = 0; c < 8; ++c) {
        touch += clip(1.0 - (P[c][1] - H(P[c][0])) / sp.touchScale, 0.0, 1.0);
        vx += V[c][0]; vy += V[c][1]; vz += V[c][2];
        cx += P[c][0]; cy += P[c][1];
    }
    out[0] = touch * 0.125;
    out[1] = clip(voxelVolume(P) / volRest0 - 1.0, -1.0, 1.0);
    vx *= 0.125; vy *= 0.125; vz *= 0.125;
    out[2] = clip((vx * fr.fx + vz * fr.fz) / sp.speedScale, -1.0, 1.0);
    out[3] = clip(vy / sp.speedScale, -1.0, 1.0);
    out[4] = clip((vx * fr.sx + vz * fr.sz) / sp.speedScale, -1.0, 1.0);
    cx *= 0.125; cy *= 0.125;
    out[5] = clip((cy - H(cx)) / sp.heightScale, 0.0, 1.0);
}

/// Parte da primeira camada da rede do voxel que vem dos sentidos GLOBAIS (uma por bicho): Σ_j W1[h][nLocal + j]·g[j].
/// `g` = os 8 globais seguidos dos `latent` números da visão. Somada DEPOIS da parte local (ver voxelDecide).
GENESE_HD inline double globalPart(const BrainSpec& sp, const BrainOffsets& off, const double* w, const double* g, int h) {
    const int nIn = sp.numInputs(), nLocal = sp.numLocalInputs(), nG = sp.numGlobals();
    const double* W1 = w + off.hidW + h * nIn + nLocal;
    double acc = 0.0;
    for (int j = 0; j < nG; ++j) acc += W1[j] * g[j];
    return acc;
}

/// UMA decisão de UM voxel: monta as entradas, calcula a camada oculta e as saídas.
///   Entradas (nLocal = 14 + 6M + mem, depois os globais, somados à parte via `G`):
///     [6 locais][6 identidade][sen, cos do relógio][6 lados × M canais][memória]  (+ globais: 8 + visão)
///   oculta[h] = tanh( (b[h] + Σ_{j<nLocal} W[h][j]·in[j]) + G[h] ), com G[h] = globalPart(...)
///   saída[o]  = tanh( b[o] + Σ_h W[o][h]·oculta[h] ):   out[0] = atuação z (δ = 2·out[0]); depois as 6·M mensagens e a memória.
/// `sidesIn` (6·M) = o que os vizinhos mandaram no passo anterior (0 sem vizinho); `memIn` = a memória do próprio voxel.
/// `zeroTouch`: lesão do tato (só a análise na CPU). O relógio usa a fase do voxel e o tempo `t` do início do período.
template <class HFn>
GENESE_HD inline void voxelDecide(const BrainSpec& sp, const BrainOffsets& off, const double* w, const double* G,
                                  const double* ident, double phase, double freq, double t, const double (*P)[3],
                                  const double (*V)[3], double volRest0, const BrainFrame& fr, const double* sidesIn,
                                  const double* memIn, int zeroTouch, HFn H, double* out) {
    double in[kBrainMaxIn];
    double hid[kBrainMaxHidden];
    int n = 0;
    localSenses(sp, P, V, volRest0, fr, H, in);
    if (zeroTouch) in[0] = 0.0;
    if (sp.maskSenses)
        for (int i = 0; i < kBrainLocalSenses; ++i) in[i] = 0.0;
    n = kBrainLocalSenses;
    for (int i = 0; i < kBrainIdentity; ++i) in[n++] = ident[i];
    const double TWO_PI = 6.28318530717958647692, HALF_PI = 1.57079632679489661923;
    const double arg = TWO_PI * freq * t + phase;
    in[n++] = bsin(arg);
    in[n++] = bsin(arg + HALF_PI);
    const int nSides = kBrainSides * sp.msgChannels;
    for (int i = 0; i < nSides; ++i) in[n++] = sidesIn[i];
    for (int i = 0; i < sp.memory; ++i) in[n++] = memIn[i];
    const int nIn = sp.numInputs(), nLocal = sp.numLocalInputs();
    const double* W1 = w + off.hidW;
    const double* B1 = w + off.hidB;
    for (int h = 0; h < sp.hidden; ++h) {
        double acc = B1[h];
        for (int j = 0; j < nLocal; ++j) acc += W1[h * nIn + j] * in[j];
        acc = acc + G[h];
        hid[h] = btanh(acc);
    }
    const double* W2 = w + off.outW;
    const double* B2 = w + off.outB;
    const int nOut = sp.numOutputs();
    for (int o = 0; o < nOut; ++o) {
        double acc = B2[o];
        for (int h = 0; h < sp.hidden; ++h) acc += W2[o * sp.hidden + h] * hid[h];
        out[o] = btanh(acc);
    }
}

}  // namespace genese::bm
