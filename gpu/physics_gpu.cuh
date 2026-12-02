// =============================================================================
// physics_gpu.cuh — A física do corpo mole em CUDA (núcleo compartilhado)
// -----------------------------------------------------------------------------
// Usado por gpu/sim_batch.cu (validação e medições) e por gpu/gpu_eval.cu (o
// avaliador que a evolução usa). Contém:
//   • V3, seno determinístico e a escala do músculo (cópias das versões da CPU);
//   • Batch/Common: o lote de criaturas concatenadas e os parâmetros comuns;
//   • três formulações do mesmo quadro de simulação:
//       stepFrameKernel        por mola, como a CPU (em double: bit a bit igual)
//       stepFrameElementKernel por voxel (mesma física, ordem de soma diferente)
//       stepFrameGatherKernel  cada ponto calcula a sua força (a mais rápida;
//                              com coordenadas locais em float)
//   • DeviceBatch: monta o lote na GPU a partir de SoftBody::exportTopology().
// Histórico das medições: docs/NOITE_2026-11-05.md e docs/DIARIO.md.
// =============================================================================
#pragma once
#include <cuda_runtime.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "physics/params.hpp"
#include "physics/soft_body.hpp"
#include "control/open_loop.hpp"

namespace genese_gpu {
using namespace genese;

// Verificação de erro CUDA. O protótipo fecha o programa; o avaliador da evolução
// (gpu_eval.cu) define a sua versão antes de incluir este arquivo, que lança exceção.
#ifndef CUDA_OK
#define CUDA_OK(call)                                                                     \
    do {                                                                                  \
        cudaError_t e_ = (call);                                                          \
        if (e_ != cudaSuccess) {                                                          \
            std::fprintf(stderr, "CUDA: %s (%s:%d)\n", cudaGetErrorString(e_), __FILE__, __LINE__); \
            std::exit(2);                                                                 \
        }                                                                                 \
    } while (0)
#endif

// -----------------------------------------------------------------------------
// Vetor 3D no dispositivo. As operações são escritas como em core/math/vec3.hpp
// (mesma ordem de cada soma e produto), para o double bater bit a bit.
// -----------------------------------------------------------------------------
template <typename T>
struct V3 {
    T x, y, z;
};
template <typename T> __device__ __forceinline__ V3<T> operator+(V3<T> a, V3<T> b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
template <typename T> __device__ __forceinline__ V3<T> operator-(V3<T> a, V3<T> b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
template <typename T> __device__ __forceinline__ V3<T> operator-(V3<T> a) { return {-a.x, -a.y, -a.z}; }
template <typename T> __device__ __forceinline__ V3<T> operator*(V3<T> a, T s) { return {a.x * s, a.y * s, a.z * s}; }
template <typename T> __device__ __forceinline__ T dot(V3<T> a, V3<T> b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
// Produto vetorial a × b (como cross() de core/math/vec3.hpp), na GPU.
template <typename T> __device__ __forceinline__ V3<T> cross(V3<T> a, V3<T> b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

// -----------------------------------------------------------------------------
// Seno determinístico: cópia exata de det::sin (core/math/detmath.hpp), em double.
// -----------------------------------------------------------------------------
__device__ double detSin(double x) {
    const double PI = 3.14159265358979323846, TWO_PI = 6.28318530717958647692, HALF_PI = 1.57079632679489661923;
    const double k = floor(x / TWO_PI + 0.5);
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

/// Escala do músculo: cópia de OpenLoopController::scale (sempre em double: é só 1 conta por músculo).
__device__ double muscleScaleAt(double t, double phase, double freq, double amp, double settle, double rampT) {
    double ramp;
    if (t <= settle) ramp = 0.0;
    else {
        const double u = (t - settle) / rampT;
        ramp = (u >= 1.0) ? 1.0 : u * u * (3.0 - 2.0 * u);
    }
    const double TWO_PI = 6.28318530717958647692;
    return 1.0 + amp * (ramp * detSin(TWO_PI * freq * t + phase));
}

// -----------------------------------------------------------------------------
// O lote: todas as criaturas concatenadas. Índices dentro de cada criatura são
// LOCAIS (como na CPU); o kernel soma o deslocamento (offset) da criatura.
// -----------------------------------------------------------------------------
template <typename T>
struct Batch {
    int n;  // número de criaturas
    // Deslocamentos por criatura (tamanho n+1): pontos, molas, voxels, músculos,
    // molas-de-músculo, refs músculo-de-mola, CSR ponto→molas, CSR ponto→voxels.
    const int *pOff, *sOff, *vOff, *mOff, *msOff, *smrOff, *psOff, *pvOff;
    // Pontos
    V3<T>*x; V3<T>*xPrev; V3<T>*xPred; V3<T>*v;
    const T *jacobiNorm, *inertiaNorm;
    // Molas
    const int *springA, *springB;
    const T* springK;
    T* springRest;
    T* springInvLen;
    const double *springA0, *springA1;
    const int *springMuscleBegin, *springMuscleEnd, *springMuscleRefs, *muscleSprings;
    V3<T>* springForce;
    const int *pointSpringBegin, *pointSprings;  // CSR (begin tem pOff + criatura, ver kernel)
    // Voxels
    const int* voxelCorners;
    const T* volRest0;
    const int* volMuscleRef;
    const T* voxelK;    // rigidez das molas do próprio voxel (formulação por voxel)
    V3<T>* voxelForce;  // 8 por voxel
    const int *pointVoxelBegin, *pointVoxels;
    // Músculos
    const double* musclePhase;
    double* muscleScale;
    const double *freq, *amp;  // por criatura
    double* time;              // por criatura
    // CÉREBRO (controle de nível 2): correção de atuação δ de cada músculo (um por músculo, mesma indexação de muscleScale), a da decisão
    // anterior e a nova. nullptr = o músculo de sempre (o caminho cego, o mesmo código de antes). Escritos por brainKernel (brain_gpu.cuh).
    const double *deltaOld, *deltaNew;
    // COORDENADAS LOCAIS (só no kernel cada-ponto): a criatura é trazida de volta para
    // perto da origem a cada quadro, e o deslocamento acumulado fica aqui, em double.
    double *offX, *offZ;       // por criatura
    int recenter;              // 1 = ligado
    // ANTI-TRAPAÇA (como em evaluate.cpp), conferido ao fim de cada quadro. Bits:
    // 1 = velocidade impossível, 2 = voxel invertido, 4 = NaN/inf, 8 = ganho de distância impossível (V2). Um OR atômico não
    // depende da ordem das threads, então o resultado continua determinístico.
    unsigned int* flags;       // por criatura
    // MÉTRICAS DE COMPORTAMENTO (kernel cada-ponto; mesmas regras de evaluate.cpp).
    const T* mass;             // massa de cada ponto
    const double* totalMass;   // por criatura
    double *lastComX, *lastComZ, *pathLen, *feetSum;  // por criatura
    int *airFrames, *measFrames;                      // por criatura
    double* maxComX;                                  // por criatura: maior x global do centro de massa (pista)
    double* minComX;                                  // por criatura: menor x global (pista espelhada: o lado negativo)
    // DETECTOR DE VELOCIDADE V2 (SimParams::speedRule; ver evaluate.cpp). Por criatura: centro de massa
    // (x, z globais) no início da janela de 0,5 s, maior velocidade média de janela vista, e nº de quadros
    // com algum ponto acima de SimParams::maxSpeed (métrica "pico"; só invalida na regra Legacy).
    double *winComX, *winComZ, *maxWinSpeed;
    int* spikeFrames;
    // TERRENO (perfil de altura H(x), ver core/physics/terrain.hpp). Um perfil por CRIATURA:
    // terrOf[c] = índice do perfil (-1 = chão plano y = 0); os perfis ficam concatenados em
    // terrH, com terrOff/terrN/terrX0/terrCell por perfil. terrOf == nullptr = lote todo plano
    // (o caminho antigo, sem nenhuma conta nova).
    const int* terrOf;
    const int *terrOff, *terrN;
    const double *terrX0, *terrCell;
    const T* terrH;
};

/// Parâmetros comuns a todas as criaturas (os mesmos de SimParams/WorldParams).
struct Common {
    int substeps, iters;
    double h, dampOverH, gravity, muS, muK, stiffVolume, settle, rampT;
    double maxSpeed = 1e30;      ///< acima disso: velocidade impossível [m/s]
    double minVolumeRatio = -1e30;  ///< abaixo disso: voxel invertido
    int checkVolume = 0;         ///< 1 = conferir o volume neste quadro (a CPU confere a cada 6)
    int measureCom = 0;          ///< 1 = medir o centro de massa neste quadro (depois do assentamento)
    int startPath = 0;           ///< 1 = este é o quadro do fim do assentamento (início do caminho)
    int doFeet = 0;              ///< 1 = contar os pés neste quadro (a CPU conta a cada 2)
    // Detector V2 (ver SimParams): speedV2 = 1 liga o teto de explosão (maxSpeed já vem como explosionSpeed) e o
    // detector do centro de massa. spikeSpeed2 = (SimParams::maxSpeed)² conta os "picos" como métrica.
    int speedV2 = 0;
    double spikeSpeed2 = 1e60;
    int windowEnd = 0;           ///< 1 = este quadro fecha uma janela de velocidade do centro de massa
    double winSeconds = 0.5, comMaxSpeed = 1e30;
    int brainSub0 = 0;           ///< cérebro: índice do 1º sub-passo deste quadro dentro do período do cérebro
    int brainTotal = 1;          ///< cérebro: sub-passos do período inteiro (period × substeps)
    double wallScale = 1.0;      ///< WorldParams::wallFrictionScale: fator sobre μs e μk no contato de LADO com o terreno (1,0 = como sempre)
};

/// Escala do músculo com a correção δ do cérebro: cópia de OpenLoopController::scaleWithDelta (core/control/open_loop.hpp), em double.
__device__ double muscleScaleAtDelta(double t, double phase, double freq, double amp, double settle, double rampT, double delta) {
    double ramp;
    if (t <= settle) ramp = 0.0;
    else {
        const double u = (t - settle) / rampT;
        ramp = (u >= 1.0) ? 1.0 : u * u * (3.0 - 2.0 * u);
    }
    const double TWO_PI = 6.28318530717958647692;
    const double sn = detSin(TWO_PI * freq * t + phase);
    const double lo = sn < -1.0 ? sn : -1.0, hi = sn > 1.0 ? sn : 1.0;
    const double v = sn + delta;
    const double c = v < lo ? lo : (v > hi ? hi : v);
    return 1.0 + amp * (ramp * c);
}

/// Escala do músculo k da criatura b no sub-passo s do quadro: o músculo de sempre (sem cérebro) ou, com cérebro, com o δ interpolado
/// linearmente entre a decisão anterior e a nova (a mesma conta de SoftBody::updateMuscleScales: frac = (sub0 + s + 1)/total).
template <typename T>
__device__ __forceinline__ double muscleScaleB(const Batch<T>& B, const Common& P, int b, int m0, int k, double tEnd, int s) {
    if (!B.deltaNew) return muscleScaleAt(tEnd, B.musclePhase[m0 + k], B.freq[b], B.amp[b], P.settle, P.rampT);
    const double frac = static_cast<double>(P.brainSub0 + s + 1) / static_cast<double>(P.brainTotal);
    const double d = B.deltaOld[m0 + k] + (B.deltaNew[m0 + k] - B.deltaOld[m0 + k]) * frac;
    return muscleScaleAtDelta(tEnd, B.musclePhase[m0 + k], B.freq[b], B.amp[b], P.settle, P.rampT, d);
}

// -----------------------------------------------------------------------------
// CONTATO COM O CHÃO: plano y = 0 (como sempre) ou perfil de altura H(x) (terreno).
// O contato com terreno é uma cópia fiel de SoftBody::solveTerrain (core/physics/
// soft_body.cpp, mesma ordem de operações); em double e sem coordenadas locais
// (stepFrameKernel) bate bit a bit com a CPU. Ver docs/ESPEC_TERRENO.md §3.
// -----------------------------------------------------------------------------

/// Visão de um perfil na GPU (h == nullptr: criatura em chão plano).
template <typename T>
struct TerrView {
    const T* h;
    int n;
    double x0, cell;
};

template <typename T>
__device__ __forceinline__ TerrView<T> terrainOf(const Batch<T>& B, int b) {
    TerrView<T> tv{nullptr, 0, 0.0, 0.0};
    const int k = B.terrOf ? B.terrOf[b] : -1;
    if (k >= 0) {
        tv.h = B.terrH + B.terrOff[k];
        tv.n = B.terrN[k];
        tv.x0 = B.terrX0[k];
        tv.cell = B.terrCell[k];
    }
    return tv;
}

/// Índice da célula que contém o x GLOBAL (Terrain::cellOf). A conta é sempre em double.
template <typename T>
__device__ __forceinline__ long long tCellOf(const TerrView<T>& t, double xg) {
    return static_cast<long long>(floor((xg - t.x0) / t.cell));
}
/// Altura da célula i (0 fora do perfil, como Terrain::heightOfCell).
template <typename T>
__device__ __forceinline__ T tHeight(const TerrView<T>& t, long long i) {
    return (i >= 0 && i < t.n) ? t.h[i] : T(0.0);
}
/// x global da borda esquerda da célula i (Terrain::cellLeft).
template <typename T>
__device__ __forceinline__ double tCellLeft(const TerrView<T>& t, long long i) {
    return t.x0 + static_cast<double>(i) * t.cell;
}
/// Folga para deixar o ponto do lado certo da parede (a borda exata pertence à célula da
/// direita, pela convenção do floor). Em double é a mesma da CPU (kEps = 1e-7 m). Em float
/// NÃO pode ser tão pequena: o x local é arredondado para float (meio ulp de ~1,2e-7 m para
/// |x| entre 2 e 4 m, que é a faixa das coordenadas locais; ~4e-6 m se não houver
/// recentralização e x chegar a 100 m), e uma folga menor que isso deixaria o ponto cair na
/// célula errada depois do arredondamento. 10 µm cobre os dois casos com folga e é
/// desprezível fisicamente (1e-4 do voxel); o ponto encostado na parede é reposto no mesmo
/// lugar a cada sub-passo, então a folga não gera velocidade.
__device__ __forceinline__ double wallEps(float) { return 1e-5; }
__device__ __forceinline__ double wallEps(double) { return 1e-7; }

/// Atrito de Coulomb estilo PBD num plano (cópia de coulomb() em soft_body.cpp):
/// (a, b) = posição tangencial atual, (pa, pb) = a do sub-passo anterior, d = profundidade.
/// `scale` multiplica μs e μk em double ANTES de converter para T (1,0 = exato: P.muS · 1,0 = P.muS), como na CPU.
template <typename T>
__device__ __forceinline__ void coulombT(T& a, T& b, T pa, T pb, T d, const Common& P, double scale = 1.0) {
    const T ta = a - pa, tb = b - pb;
    const T tlen = sqrt(ta * ta + tb * tb);
    if (tlen < T(P.muS * scale) * d) {
        a = pa;
        b = pb;
    } else if (tlen > T(0.0)) {
        const T f = min(T(P.muK * scale) * d / tlen, T(1.0));
        a -= ta * f;
        b -= tb * f;
    }
}

/// Contato de UM ponto com o chão. q = posição depois das restrições (entra e sai),
/// p = posição do início do sub-passo, off = deslocamento x acumulado (x global = off + x local).
template <typename T>
__device__ __forceinline__ void groundContact(V3<T>& q, const V3<T>& p, const TerrView<T>& tv, double off,
                                              const Common& P) {
    if (tv.h == nullptr) {
        // Chão plano y = 0: o código de sempre (planície, gelo, lua), sem terreno.
        if (q.y < T(0.0)) {
            const T d = -q.y;
            q.y = T(0.0);
            const T tx = q.x - p.x, tz = q.z - p.z;
            const T tlen = sqrt(tx * tx + tz * tz);
            if (tlen < T(P.muS) * d) {
                q.x = p.x;
                q.z = p.z;
            } else if (tlen > T(0.0)) {
                const T f = min(T(P.muK) * d / tlen, T(1.0));
                q.x -= tx * f;
                q.z -= tz * f;
            }
        }
        return;
    }
    // Segurança que a CPU não tem: posição não finita (a criatura já está marcada como
    // inválida pelo detector de NaN) não deve fazer o laço da parede andar por 10^18 células.
    if (!(isfinite(q.x) && isfinite(q.y) && isfinite(p.x))) return;
    long long c = tCellOf(tv, off + static_cast<double>(q.x));
    T h = tHeight(tv, c);
    if (q.y >= h) return;
    const long long cp = tCellOf(tv, off + static_cast<double>(p.x));
    if (cp != c && p.y < h) {
        // Entrou de lado: a primeira célula, de cp até c, cujo topo está acima do ponto é a
        // parede. (O limite de 64 passos só protege de velocidades absurdas, já invalidadas.)
        const long long dir = c > cp ? 1 : -1;
        long long wall = cp + dir;
        for (int guard = 0; wall != c && tHeight(tv, wall) <= q.y && guard < 64; ++guard) wall += dir;
        const double wallG = dir > 0 ? tCellLeft(tv, wall) - wallEps(q.x) : tCellLeft(tv, wall + 1) + wallEps(q.x);
        const T wallX = static_cast<T>(wallG - off);  // de volta para coordenadas locais
        const T d = fabs(q.x - wallX);
        q.x = wallX;
        coulombT(q.y, q.z, p.y, p.z, d, P, P.wallScale);  // atrito no plano da parede (y e z), com wallFrictionScale
        c = wall - dir;                      // célula onde o ponto ficou, encostado na parede
        h = tHeight(tv, c);
        if (q.y >= h) return;
    }
    // Contato de cima (ou o ponto já estava abaixo do topo: empurra para cima).
    const T d = h - q.y;
    q.y = h;
    coulombT(q.x, q.z, p.x, p.z, d, P);
}

// Volume por integração reduzida e o seu gradiente: cópia exata de centerVolume (soft_body.cpp).
template <typename T>
__device__ __forceinline__ T centerVolume(const V3<T>* x, V3<T>* grad) {
    const T q = T(0.25);
    const V3<T> Ju = (x[1] - x[0] + x[3] - x[2] + x[5] - x[4] + x[7] - x[6]) * q;
    const V3<T> Jv = (x[2] - x[0] + x[3] - x[1] + x[6] - x[4] + x[7] - x[5]) * q;
    const V3<T> Jw = (x[4] - x[0] + x[5] - x[1] + x[6] - x[2] + x[7] - x[3]) * q;
    const V3<T> A = cross(Jv, Jw);
    const V3<T> B = cross(Jw, Ju) * q, C = cross(Ju, Jv) * q, Aq = A * q;
    for (int c = 0; c < 8; ++c) grad[c] = ((c & 1) ? Aq : -Aq) + ((c & 2) ? B : -B) + ((c & 4) ? C : -C);
    return dot(Ju, A);
}

// -----------------------------------------------------------------------------
// UM QUADRO para todas as criaturas (um bloco por criatura).
// Cada fase termina com __syncthreads(): a próxima só lê dados já completos.
// -----------------------------------------------------------------------------
template <typename T>
__global__ void stepFrameKernel(Batch<T> B, Common P) {
    const int b = blockIdx.x;
    if (b >= B.n) return;
    const int tid = threadIdx.x, nt = blockDim.x;
    const int p0 = B.pOff[b], np = B.pOff[b + 1] - p0;
    const int s0 = B.sOff[b], ns = B.sOff[b + 1] - s0;
    const int v0 = B.vOff[b], nv = B.vOff[b + 1] - v0;
    const int m0 = B.mOff[b], nm = B.mOff[b + 1] - m0;
    const int ms0 = B.msOff[b], nms = B.msOff[b + 1] - ms0;
    const int smr0 = B.smrOff[b];
    const int ps0 = B.psOff[b], pv0 = B.pvOff[b];
    // As posições da criatura ficam na MEMÓRIA COMPARTILHADA do bloco durante o quadro
    // inteiro (1248 pontos × 12 bytes = 15 KB em float): as molas e os voxels leem as
    // posições muitas vezes, e a compartilhada é ~100× mais rápida que a global.
    extern __shared__ unsigned char smem[];
    V3<T>* x = reinterpret_cast<V3<T>*>(smem);
    V3<T>* xGlobal = B.x + p0;
    for (int i = tid; i < np; i += nt) x[i] = xGlobal[i];
    __syncthreads();
    V3<T>* xPrev = B.xPrev + p0;
    V3<T>* xPred = B.xPred + p0;
    V3<T>* vel = B.v + p0;
    // Terreno desta criatura (h == nullptr = chão plano y = 0) e o deslocamento acumulado
    // em x (coordenadas locais): o contato consulta o x GLOBAL = offX + x local.
    const TerrView<T> tv = terrainOf(B, b);
    const double offX = B.offX[b];
    const T h = T(P.h);
    const T dampOverH = T(P.dampOverH);
    const V3<T> gh = V3<T>{T(0.0), T(-P.gravity), T(0.0)} * h;  // gravity * h, como na CPU
    double t = B.time[b];

    for (int s = 0; s < P.substeps; ++s) {
        const double tEnd = t + P.h;
        // (1) Predição inercial.
        for (int i = tid; i < np; i += nt) {
            V3<T> vi = vel[i];
            vi = vi + gh;
            vel[i] = vi;
            xPrev[i] = x[i];
            x[i] = x[i] + vi * h;
            if (P.iters > 1) xPred[i] = x[i];
        }
        __syncthreads();
        // (2) Músculos: escala de cada um no instante final do sub-passo...
        for (int k = tid; k < nm; k += nt)
            B.muscleScale[m0 + k] = muscleScaleB(B, P, b, m0, k, tEnd, s);
        __syncthreads();
        // ...e o novo comprimento de repouso das molas que encostam em músculo.
        for (int q = tid; q < nms; q += nt) {
            const int ci = s0 + B.muscleSprings[ms0 + q];
            double sum = 0.0;
            for (int r = B.springMuscleBegin[ci]; r < B.springMuscleEnd[ci]; ++r)
                sum += B.muscleScale[m0 + B.springMuscleRefs[smr0 + r]];
            B.springRest[ci] = T(B.springA0[ci] + B.springA1[ci] * sum);
        }
        __syncthreads();
        // (3) Iterações de Jacobi (ver SoftBody::jacobiIteration).
        for (int it = 0; it < P.iters; ++it) {
            // (3a) Força de cada mola, com 1/|d| refinado por uma iteração de Newton.
            for (int c = tid; c < ns; c += nt) {
                const int ci = s0 + c;
                const V3<T> d = x[B.springA[ci]] - x[B.springB[ci]];
                const T d2 = dot(d, d);
                T y = B.springInvLen[ci];
                y = y * (T(1.5) - T(0.5) * d2 * y * y);
                B.springInvLen[ci] = y;
                B.springForce[ci] = d * (-B.springK[ci] * (T(1.0) - B.springRest[ci] * y));
            }
            // (3b) Força de volume de cada voxel, já multiplicada pelo gradiente em cada canto.
            for (int vv = tid; vv < nv; vv += nt) {
                const int vi = v0 + vv;
                V3<T> corners[8], grad[8];
                for (int c = 0; c < 8; ++c) corners[c] = x[B.voxelCorners[vi * 8 + c]];
                const T vol = centerVolume(corners, grad);
                const int mr = B.volMuscleRef[vi];
                const T sc = mr >= 0 ? T(B.muscleScale[m0 + mr]) : T(1.0);
                const T fmag = -T(P.stiffVolume) * (vol - B.volRest0[vi] * sc * sc * sc);
                for (int c = 0; c < 8; ++c) B.voxelForce[vi * 8 + c] = grad[c] * fmag;
            }
            __syncthreads();
            // (3c) Cada ponto soma as suas forças NA ORDEM DA CPU e se move.
            for (int i = tid; i < np; i += nt) {
                V3<T> acc{T(0.0), T(0.0), T(0.0)};
                for (int r = B.pointSpringBegin[p0 + b + i]; r < B.pointSpringBegin[p0 + b + i + 1]; ++r) {
                    const int code = B.pointSprings[ps0 + r];
                    const V3<T> f = B.springForce[s0 + (code >> 1)];
                    acc = (code & 1) ? acc - f : acc + f;
                }
                for (int r = B.pointVoxelBegin[p0 + b + i]; r < B.pointVoxelBegin[p0 + b + i + 1]; ++r)
                    acc = acc + B.voxelForce[v0 * 8 + B.pointVoxels[pv0 + r]];
                const T jn = B.jacobiNorm[p0 + i];
                if (it == 0) x[i] = x[i] + acc * jn;
                else x[i] = x[i] + (acc * jn - (x[i] - xPred[i]) * B.inertiaNorm[p0 + i]);
            }
            __syncthreads();
        }
        // (4) Chão e atrito de Coulomb, (5) velocidade com amortecimento. Só o próprio ponto.
        for (int i = tid; i < np; i += nt) {
            V3<T> q = x[i];
            groundContact(q, xPrev[i], tv, offX, P);
            x[i] = q;
            vel[i] = (x[i] - xPrev[i]) * dampOverH;
        }
        __syncthreads();
        t = tEnd;
    }
    for (int i = tid; i < np; i += nt) xGlobal[i] = x[i];
    if (tid == 0) B.time[b] = t;
}

// -----------------------------------------------------------------------------
// FORMULAÇÃO POR VOXEL ("elemento", como em elementos finitos)
// -----------------------------------------------------------------------------
// Na CPU, as molas de voxels vizinhos que ligam o mesmo par de pontos são fundidas
// numa só (k somado, repouso = média ponderada). Aqui fazemos o contrário: cada
// voxel calcula as SUAS 28 molas (rigidez do seu material; repouso × a escala do
// seu músculo) e o seu volume, a partir dos 8 cantos, e entrega 8 forças. A física
// é a mesma: para molas em paralelo,
//     Σ k_v·(|d| − r_v) = (Σ k_v)·(|d| − Σ k_v·r_v / Σ k_v),
// exatamente a mola fundida da CPU. Só a ordem das somas muda, então o resultado
// não é bit a bit igual (é igual até o arredondamento).
//
// Por que é mais rápido: some o buffer global de forças por mola (~10 mil molas ×
// 12 bytes, lido e escrito duas vezes por iteração). Cada voxel lê os 8 cantos da
// memória compartilhada e escreve só 8 forças. E 1/|d| sai de uma raiz direta
// (barata na GPU), sem guardar estado por mola.
__constant__ int cPairI[28], cPairJ[28];
__constant__ double cPairRest[28];  // L·√(nº de bits diferentes): aresta, diagonal de face, diagonal interna
__constant__ double cPairRestByBits[4];  // repouso por nº de bits diferentes (1, 2, 3); índice 0 não usado

template <typename T>
__global__ void stepFrameElementKernel(Batch<T> B, Common P) {
    const int b = blockIdx.x;
    if (b >= B.n) return;
    const int tid = threadIdx.x, nt = blockDim.x;
    const int p0 = B.pOff[b], np = B.pOff[b + 1] - p0;
    const int v0 = B.vOff[b], nv = B.vOff[b + 1] - v0;
    const int m0 = B.mOff[b], nm = B.mOff[b + 1] - m0;
    const int pv0 = B.pvOff[b];
    extern __shared__ unsigned char smem[];
    V3<T>* x = reinterpret_cast<V3<T>*>(smem);
    V3<T>* xGlobal = B.x + p0;
    for (int i = tid; i < np; i += nt) x[i] = xGlobal[i];
    __syncthreads();
    V3<T>* xPrev = B.xPrev + p0;
    V3<T>* xPred = B.xPred + p0;
    V3<T>* vel = B.v + p0;
    // Terreno desta criatura (h == nullptr = chão plano y = 0) e o deslocamento acumulado
    // em x (coordenadas locais): o contato consulta o x GLOBAL = offX + x local.
    const TerrView<T> tv = terrainOf(B, b);
    const double offX = B.offX[b];
    const T h = T(P.h);
    const T dampOverH = T(P.dampOverH);
    const V3<T> gh = V3<T>{T(0.0), T(-P.gravity), T(0.0)} * h;
    double t = B.time[b];

    for (int s = 0; s < P.substeps; ++s) {
        const double tEnd = t + P.h;
        for (int i = tid; i < np; i += nt) {
            V3<T> vi = vel[i];
            vi = vi + gh;
            vel[i] = vi;
            xPrev[i] = x[i];
            x[i] = x[i] + vi * h;
            if (P.iters > 1) xPred[i] = x[i];
        }
        for (int k = tid; k < nm; k += nt)
            B.muscleScale[m0 + k] = muscleScaleB(B, P, b, m0, k, tEnd, s);
        __syncthreads();
        for (int it = 0; it < P.iters; ++it) {
            // (a) Cada voxel: 28 molas próprias + volume → 8 forças.
            for (int vv = tid; vv < nv; vv += nt) {
                const int vi = v0 + vv;
                V3<T> c8[8], F[8], grad[8];
                for (int c = 0; c < 8; ++c) {
                    c8[c] = x[B.voxelCorners[vi * 8 + c]];
                    F[c] = V3<T>{T(0.0), T(0.0), T(0.0)};
                }
                const int mr = B.volMuscleRef[vi];
                const T sc = mr >= 0 ? T(B.muscleScale[m0 + mr]) : T(1.0);
                const T k = B.voxelK[vi];
                for (int q = 0; q < 28; ++q) {
                    const int i = cPairI[q], j = cPairJ[q];
                    const V3<T> d = c8[i] - c8[j];
                    const T len = sqrt(dot(d, d));
                    const V3<T> f = d * (-k * (T(1.0) - T(cPairRest[q]) * sc / len));
                    F[i] = F[i] + f;
                    F[j] = F[j] - f;
                }
                const T vol = centerVolume(c8, grad);
                const T fmag = -T(P.stiffVolume) * (vol - B.volRest0[vi] * sc * sc * sc);
                for (int c = 0; c < 8; ++c) B.voxelForce[vi * 8 + c] = F[c] + grad[c] * fmag;
            }
            __syncthreads();
            // (b) Cada ponto soma as forças dos seus voxels (ordem fixa) e se move.
            for (int i = tid; i < np; i += nt) {
                V3<T> acc{T(0.0), T(0.0), T(0.0)};
                for (int r = B.pointVoxelBegin[p0 + b + i]; r < B.pointVoxelBegin[p0 + b + i + 1]; ++r)
                    acc = acc + B.voxelForce[v0 * 8 + B.pointVoxels[pv0 + r]];
                const T jn = B.jacobiNorm[p0 + i];
                if (it == 0) x[i] = x[i] + acc * jn;
                else x[i] = x[i] + (acc * jn - (x[i] - xPred[i]) * B.inertiaNorm[p0 + i]);
            }
            __syncthreads();
        }
        for (int i = tid; i < np; i += nt) {
            V3<T> q = x[i];
            groundContact(q, xPrev[i], tv, offX, P);
            x[i] = q;
            vel[i] = (x[i] - xPrev[i]) * dampOverH;
        }
        __syncthreads();
        t = tEnd;
    }
    for (int i = tid; i < np; i += nt) xGlobal[i] = x[i];
    if (tid == 0) B.time[b] = t;
}

// -----------------------------------------------------------------------------
// FORMULAÇÃO "CADA PONTO CALCULA A SUA FORÇA" (gather), a mais rápida
// -----------------------------------------------------------------------------
// Mesma física da formulação por voxel, mas organizada pelo ponto: a thread do
// ponto p percorre os voxels que o tocam e, em cada um, calcula SÓ o que age sobre
// o canto c em que p está:
//   • as 7 molas que saem do canto c (rigidez e repouso do próprio voxel);
//   • o componente c do gradiente de volume vezes a força de volume do voxel.
// Cada mola é calculada duas vezes (uma por ponta) e o volume 8 vezes (uma por
// canto), mas a GPU tem conta de sobra: o que custava caro era a MEMÓRIA. Aqui não
// há buffer de forças nenhum, e há uma única sincronização por iteração.
//
// Jacobi exige que todas as forças usem as posições ANTIGAS. Por isso há duas
// cópias das posições na memória compartilhada (xa e xb): lê-se de uma, escreve-se
// na outra, e elas trocam de papel a cada iteração. Os 8 cantos de cada voxel
// também ficam na compartilhada (16 bits por índice).
template <typename T>
__device__ __forceinline__ V3<T> cornerForce(const V3<T>* x, const unsigned short* corners, int c, T k, T sc,
                                             T volRest, T kVol) {
    V3<T> c8[8];
#pragma unroll
    for (int q = 0; q < 8; ++q) c8[q] = x[corners[q]];
    const V3<T> xc = x[corners[c]];  // o próprio canto (lido à parte: índice só conhecido em execução)
    V3<T> F{T(0.0), T(0.0), T(0.0)};
    // Molas do canto c: para cada outro canto j, repouso = L·√(bits diferentes)·escala.
#pragma unroll
    for (int j = 0; j < 8; ++j) {
        if (j == c) continue;
        const int dd = c ^ j, bits = (dd & 1) + ((dd >> 1) & 1) + ((dd >> 2) & 1);
        const V3<T> d = xc - c8[j];
        const T len = sqrt(dot(d, d));
        F = F + d * (-k * (T(1.0) - T(cPairRestByBits[bits]) * sc / len));
    }
    // Volume (integração reduzida no centro, como centerVolume).
    const T q4 = T(0.25);
    const V3<T> Ju = (c8[1] - c8[0] + c8[3] - c8[2] + c8[5] - c8[4] + c8[7] - c8[6]) * q4;
    const V3<T> Jv = (c8[2] - c8[0] + c8[3] - c8[1] + c8[6] - c8[4] + c8[7] - c8[5]) * q4;
    const V3<T> Jw = (c8[4] - c8[0] + c8[5] - c8[1] + c8[6] - c8[2] + c8[7] - c8[3]) * q4;
    const V3<T> A = cross(Jv, Jw);
    const T vol = dot(Ju, A);
    const V3<T> g = ((c & 1) ? A * q4 : -(A * q4)) + ((c & 2) ? cross(Jw, Ju) * q4 : -(cross(Jw, Ju) * q4)) +
                    ((c & 4) ? cross(Ju, Jv) * q4 : -(cross(Ju, Jv) * q4));
    const T fmag = -kVol * (vol - volRest * sc * sc * sc);
    return F + g * fmag;
}

template <typename T>
// O KERNEL USADO NA EVOLUÇÃO: um quadro (SimParams::substeps sub-passos) de cada criatura do lote, um bloco de
// 256 threads por criatura. Formulação "cada ponto calcula a sua força": cada ponto soma, em ordem fixa, as
// forças das molas e do volume dos voxels que o tocam, em vez de as molas escreverem nos pontos. Posições em memória compartilhada
// (dinâmica, ≤ 48 KB), em float e em COORDENADAS LOCAIS (recentralizadas em x a cada quadro: um float longe da
// origem estragaria o atrito). Também mede a nota (caminho, pés, tempo no ar) e aplica os detectores de trapaça.
__global__ void __launch_bounds__(256) stepFrameGatherKernel(Batch<T> B, Common P) {
    const int b = blockIdx.x;
    if (b >= B.n) return;
    const int tid = threadIdx.x, nt = blockDim.x;
    const int p0 = B.pOff[b], np = B.pOff[b + 1] - p0;
    const int v0 = B.vOff[b], nv = B.vOff[b + 1] - v0;
    const int m0 = B.mOff[b], nm = B.mOff[b + 1] - m0;
    const int pv0 = B.pvOff[b];
    extern __shared__ unsigned char smem[];
    V3<T>* xa = reinterpret_cast<V3<T>*>(smem);
    V3<T>* xb = xa + np;
    unsigned short* corners = reinterpret_cast<unsigned short*>(xb + np);
    V3<T>* xGlobal = B.x + p0;
    for (int i = tid; i < np; i += nt) xa[i] = xGlobal[i];
    for (int q = tid; q < nv * 8; q += nt) corners[q] = static_cast<unsigned short>(B.voxelCorners[v0 * 8 + q]);
    __shared__ int spikeAny;  // algum ponto acima de spikeSpeed neste quadro (métrica)
    if (tid == 0) spikeAny = 0;
    __syncthreads();
    // Coordenadas locais: em float, a 8 m da origem a resolução é ~1 µm, da ordem dos
    // micro-deslocamentos que decidem se o pé gruda ou escorrega (atrito). Medido: sem
    // isto, criaturas evoluídas andavam 2 a 14% mais longe que na CPU. A cada quadro,
    // trazemos a criatura para perto da origem por um múltiplo de 1/64 m (a subtração
    // é exata em float) e acumulamos o deslocamento em double. Só x e z: o chão (y = 0)
    // é infinito e igual em toda parte, então a física não muda. xPrev e xPred são
    // reescritos no começo de cada sub-passo, então basta deslocar x.
    if (B.recenter) {
        __shared__ T shift[2];
        if (tid == 0) {
            shift[0] = T(floor(double(xa[0].x) * 64.0 + 0.5) / 64.0);
            shift[1] = T(floor(double(xa[0].z) * 64.0 + 0.5) / 64.0);
            B.offX[b] += double(shift[0]);
            B.offZ[b] += double(shift[1]);
        }
        __syncthreads();
        for (int i = tid; i < np; i += nt) {
            xa[i].x -= shift[0];
            xa[i].z -= shift[1];
        }
        __syncthreads();
    }
    V3<T>* xPrev = B.xPrev + p0;
    V3<T>* xPred = B.xPred + p0;
    V3<T>* vel = B.v + p0;
    // Terreno desta criatura (h == nullptr = chão plano y = 0) e o deslocamento acumulado
    // em x (coordenadas locais): o contato consulta o x GLOBAL = offX + x local.
    const TerrView<T> tv = terrainOf(B, b);
    const double offX = B.offX[b];
    const T h = T(P.h);
    const T dampOverH = T(P.dampOverH);
    const T kVol = T(P.stiffVolume);
    const V3<T> gh = V3<T>{T(0.0), T(-P.gravity), T(0.0)} * h;
    double t = B.time[b];
    V3<T>* x = xa;     // posições atuais
    V3<T>* xn = xb;    // destino da próxima iteração

    for (int s = 0; s < P.substeps; ++s) {
        const double tEnd = t + P.h;
        for (int i = tid; i < np; i += nt) {
            V3<T> vi = vel[i];
            vi = vi + gh;
            vel[i] = vi;
            xPrev[i] = x[i];
            x[i] = x[i] + vi * h;
            xPred[i] = x[i];
        }
        for (int k = tid; k < nm; k += nt)
            B.muscleScale[m0 + k] = muscleScaleB(B, P, b, m0, k, tEnd, s);
        __syncthreads();
        for (int it = 0; it < P.iters; ++it) {
            for (int i = tid; i < np; i += nt) {
                V3<T> acc{T(0.0), T(0.0), T(0.0)};
                for (int r = B.pointVoxelBegin[p0 + b + i]; r < B.pointVoxelBegin[p0 + b + i + 1]; ++r) {
                    const int code = B.pointVoxels[pv0 + r];  // voxel·8 + canto (local)
                    const int vl = code >> 3, c = code & 7, vi = v0 + vl;
                    const int mr = B.volMuscleRef[vi];
                    const T sc = mr >= 0 ? T(B.muscleScale[m0 + mr]) : T(1.0);
                    acc = acc + cornerForce(x, corners + vl * 8, c, B.voxelK[vi], sc, B.volRest0[vi], kVol);
                }
                const T jn = B.jacobiNorm[p0 + i];
                if (it == 0) xn[i] = x[i] + acc * jn;
                else xn[i] = x[i] + (acc * jn - (x[i] - xPred[i]) * B.inertiaNorm[p0 + i]);
            }
            __syncthreads();
            V3<T>* tmp = x; x = xn; xn = tmp;  // todas as threads trocam igual
        }
        for (int i = tid; i < np; i += nt) {
            V3<T> q = x[i];
            groundContact(q, xPrev[i], tv, offX, P);
            x[i] = q;
            vel[i] = (x[i] - xPrev[i]) * dampOverH;
        }
        __syncthreads();
        t = tEnd;
    }
    // Anti-trapaça ao fim do quadro (mesmas regras e mesma ordem de evaluate.cpp).
    for (int i = tid; i < np; i += nt) {
        const V3<T> q = x[i], vv = vel[i];
        if (!(isfinite(q.x) && isfinite(q.y) && isfinite(q.z))) atomicOr(B.flags + b, 4u);
        else if (double(dot(vv, vv)) > P.maxSpeed * P.maxSpeed) atomicOr(B.flags + b, 1u);
        if (double(dot(vv, vv)) > P.spikeSpeed2) atomicOr(&spikeAny, 1);
    }
    __syncthreads();
    if (tid == 0 && spikeAny) B.spikeFrames[b] += 1;
    if (P.checkVolume)
        for (int vv = tid; vv < nv; vv += nt) {
            V3<T> c8[8], grad[8];
            for (int c = 0; c < 8; ++c) c8[c] = x[corners[vv * 8 + c]];
            const T vol = centerVolume(c8, grad);
            if (double(vol) / double(B.volRest0[v0 + vv]) < P.minVolumeRatio) atomicOr(B.flags + b, 2u);
        }
    // ---- Métricas de comportamento (ver evaluate.cpp) ----
    if (P.measureCom) {
        // Centro de massa por redução em árvore (ordem fixa: determinístico).
        // Área de trabalho da redução: dentro da 2ª cópia das posições (xn), livre no fim do
        // quadro. Memória compartilhada ESTÁTICA aqui somaria ~2 KB e estouraria os 48 KB
        // do bloco com a grade 10³ cheia.
        T* redX = reinterpret_cast<T*>(xn);
        T* redZ = redX + 256;
        T sx = T(0.0), sz = T(0.0);
        for (int i = tid; i < np; i += nt) {
            const T m = B.mass[p0 + i];
            sx += x[i].x * m;
            sz += x[i].z * m;
        }
        redX[tid] = sx;
        redZ[tid] = sz;
        __syncthreads();
        for (int w = nt / 2; w > 0; w >>= 1) {
            if (tid < w) { redX[tid] += redX[tid + w]; redZ[tid] += redZ[tid + w]; }
            __syncthreads();
        }
        if (tid == 0) {
            // Coordenada GLOBAL = local + deslocamento acumulado (coordenadas locais).
            const double cx = B.offX[b] + double(redX[0]) / B.totalMass[b];
            const double cz = B.offZ[b] + double(redZ[0]) / B.totalMass[b];
            if (!P.startPath) {
                const double dx = cx - B.lastComX[b], dz = cz - B.lastComZ[b];
                B.pathLen[b] += sqrt(dx * dx + dz * dz);
            }
            if (!P.startPath && cx > B.maxComX[b]) B.maxComX[b] = cx;  // pista: o mais longe que chegou
            if (!P.startPath && cx < B.minComX[b]) B.minComX[b] = cx;  // (e, na espelhada, para o lado negativo)
            // Janela de velocidade do centro de massa (detector V2; mesmas janelas da CPU, em evaluate.cpp).
            if (P.startPath) { B.winComX[b] = cx; B.winComZ[b] = cz; }
            else if (P.windowEnd) {
                const double wx = cx - B.winComX[b], wz = cz - B.winComZ[b];
                const double sp = sqrt(wx * wx + wz * wz) / P.winSeconds;
                if (sp > B.maxWinSpeed[b]) B.maxWinSpeed[b] = sp;
                B.winComX[b] = cx;
                B.winComZ[b] = cz;
                if (P.speedV2 && sp > P.comMaxSpeed) atomicOr(B.flags + b, 8u);
            }
            B.lastComX[b] = cx;
            B.lastComZ[b] = cz;
        }
        __syncthreads();  // a área de trabalho será reaproveitada a seguir
    }
    if (P.doFeet) {
        // Pés = regiões SEPARADAS de pontos tocando o chão, ligadas por molas (como
        // SoftBody::countContactRegions). Propagação de rótulos: cada ponto em contato
        // começa com o próprio índice e fica com o MENOR rótulo entre os vizinhos em
        // contato, até nada mudar. O resultado final (menor índice de cada região) não
        // depende da ordem das threads.
        // Os rótulos moram na 2ª cópia das posições (xn), que não é mais usada no fim do
        // quadro. Assim cabe até a grade 10³ inteira (1331 pontos) nos 48 KB do bloco.
        short* label = reinterpret_cast<short*>(reinterpret_cast<T*>(xn) + 512);  // depois da área da redução
        __shared__ int changed, regions;
        const T contactH = T(1e-4);
        // Com terreno, "tocar o chão" é estar a menos de 0,1 mm de H(x) do próprio ponto
        // (como countContactRegions com terrain != nullptr); sem terreno, y < 0,1 mm.
        for (int i = tid; i < np; i += nt) {
            const T above = tv.h ? x[i].y - tHeight(tv, tCellOf(tv, offX + static_cast<double>(x[i].x))) : x[i].y;
            label[i] = above < contactH ? short(i) : short(-1);
        }
        if (tid == 0) regions = 0;
        __syncthreads();
        for (int round = 0; round < np; ++round) {
            if (tid == 0) changed = 0;
            __syncthreads();
            for (int i = tid; i < np; i += nt) {
                if (label[i] < 0) continue;
                short m = label[i];
                for (int r = B.pointSpringBegin[p0 + b + i]; r < B.pointSpringBegin[p0 + b + i + 1]; ++r) {
                    const int code = B.pointSprings[B.psOff[b] + r];
                    const int sp = B.sOff[b] + (code >> 1);
                    const int other = (code & 1) ? B.springA[sp] : B.springB[sp];
                    const short lo = label[other];
                    if (lo >= 0 && lo < m) m = lo;
                }
                if (m < label[i]) { label[i] = m; changed = 1; }
            }
            __syncthreads();
            if (!changed) break;
            __syncthreads();
        }
        for (int i = tid; i < np; i += nt)
            if (label[i] == short(i)) atomicAdd(&regions, 1);
        __syncthreads();
        if (tid == 0) {
            B.feetSum[b] += regions;
            if (regions == 0) B.airFrames[b] += 1;
            B.measFrames[b] += 1;
        }
    }
    for (int i = tid; i < np; i += nt) xGlobal[i] = x[i];
    if (tid == 0) B.time[b] = t;
}

/// Tabela dos 28 pares de cantos de um voxel (mesma ordem de soft_body.cpp) e os repousos.
inline void uploadPairTable(double L) {
    int pi[28], pj[28], n = 0;
    double rest[28];
    for (int i = 0; i < 8; ++i)
        for (int j = i + 1; j < 8; ++j) {
            const int d = i ^ j, bits = (d & 1) + ((d >> 1) & 1) + ((d >> 2) & 1);
            pi[n] = i; pj[n] = j; rest[n] = L * std::sqrt(static_cast<double>(bits)); ++n;
        }
    CUDA_OK(cudaMemcpyToSymbol(cPairI, pi, sizeof pi));
    CUDA_OK(cudaMemcpyToSymbol(cPairJ, pj, sizeof pj));
    CUDA_OK(cudaMemcpyToSymbol(cPairRest, rest, sizeof rest));
    const double byBits[4] = {0.0, L, L * std::sqrt(2.0), L * std::sqrt(3.0)};
    CUDA_OK(cudaMemcpyToSymbol(cPairRestByBits, byBits, sizeof byBits));
}

// -----------------------------------------------------------------------------
// Lado da CPU: monta o lote a partir das topologias exportadas.
// -----------------------------------------------------------------------------
template <typename T>
struct DeviceBatch {
    Batch<T> b{};
    std::vector<void*> allocs;
    std::vector<int> pOff;  // cópia no host (para ler posições de volta)
    size_t maxPoints = 0;   // maior criatura do lote (tamanho da memória compartilhada)
    size_t maxVoxels = 0;
    std::vector<std::vector<double>> mass;
    std::vector<double> totalMass;

    template <typename U>
    // Copia um vetor do host para a GPU (cudaMalloc + cudaMemcpy) e registra o ponteiro para o destrutor liberar.
    U* upload(const std::vector<U>& h) {
        U* d = nullptr;
        CUDA_OK(cudaMalloc(&d, std::max<size_t>(1, h.size()) * sizeof(U)));
        if (!h.empty()) CUDA_OK(cudaMemcpy(d, h.data(), h.size() * sizeof(U), cudaMemcpyHostToDevice));
        allocs.push_back(d);
        return d;
    }
    // Libera tudo o que upload() alocou.
    ~DeviceBatch() {
        for (void* p : allocs) cudaFree(p);
    }

    // Concatena as topologias exportadas (SoftBody::exportTopology) de todas as criaturas do lote em arrays contíguos
    // com vetores de deslocamento (pOff, sOff, vOff, ...: o início de cada criatura) e os envia à GPU. As molas
    // e os fatores de Jacobi já vêm prontos da CPU, então a GPU não decide nada de estrutura.
    void build(const std::vector<SoftBody::Topology>& tops, const std::vector<OpenLoopController>& ctrls) {
        const int n = static_cast<int>(tops.size());
        std::vector<int> sOff{0}, vOff{0}, mOff{0}, msOff{0}, smrOff{0}, psOff{0}, pvOff{0};
        pOff.assign(1, 0);
        std::vector<V3<T>> x, v;
        std::vector<T> jn, in, sk, srest, sinv, vrest, vk;
        std::vector<double> a0, a1, mph, msc, fr, am;
        std::vector<int> sa, sb, smb, sme, smr, msp, psb, ps, vc, vmr, pvb, pv;
        for (int c = 0; c < n; ++c) {
            const SoftBody::Topology& t = tops[c];
            for (size_t i = 0; i < t.x.size(); ++i) {
                x.push_back({T(t.x[i].x), T(t.x[i].y), T(t.x[i].z)});
                v.push_back({T(t.v[i].x), T(t.v[i].y), T(t.v[i].z)});
                jn.push_back(T(t.jacobiNorm[i]));
                in.push_back(T(t.inertiaNorm[i]));
            }
            for (size_t k = 0; k < t.springA.size(); ++k) {
                sa.push_back(t.springA[k]); sb.push_back(t.springB[k]);
                sk.push_back(T(t.springK[k])); srest.push_back(T(t.springRest[k])); sinv.push_back(T(t.springInvLen[k]));
                a0.push_back(t.springA0[k]); a1.push_back(t.springA1[k]);
                smb.push_back(t.springMuscleBegin[k]); sme.push_back(t.springMuscleEnd[k]);
            }
            smr.insert(smr.end(), t.springMuscleRefs.begin(), t.springMuscleRefs.end());
            msp.insert(msp.end(), t.muscleSprings.begin(), t.muscleSprings.end());
            psb.insert(psb.end(), t.pointSpringBegin.begin(), t.pointSpringBegin.end());  // np+1 por criatura
            ps.insert(ps.end(), t.pointSprings.begin(), t.pointSprings.end());
            vc.insert(vc.end(), t.voxelCorners.begin(), t.voxelCorners.end());
            for (double r : t.volRest0) vrest.push_back(T(r));
            for (double k : t.voxelK) vk.push_back(T(k));
            vmr.insert(vmr.end(), t.volMuscleRef.begin(), t.volMuscleRef.end());
            pvb.insert(pvb.end(), t.pointVoxelBegin.begin(), t.pointVoxelBegin.end());
            pv.insert(pv.end(), t.pointVoxels.begin(), t.pointVoxels.end());
            mph.insert(mph.end(), t.musclePhase.begin(), t.musclePhase.end());
            msc.insert(msc.end(), t.muscleScale.begin(), t.muscleScale.end());
            fr.push_back(ctrls[c].frequency);
            am.push_back(ctrls[c].amplitude);
            pOff.push_back(pOff.back() + static_cast<int>(t.x.size()));
            maxPoints = std::max(maxPoints, t.x.size());
            maxVoxels = std::max(maxVoxels, t.volRest0.size());
            sOff.push_back(sOff.back() + static_cast<int>(t.springA.size()));
            vOff.push_back(vOff.back() + static_cast<int>(t.volRest0.size()));
            mOff.push_back(mOff.back() + static_cast<int>(t.muscleVoxels.size()));
            msOff.push_back(msOff.back() + static_cast<int>(t.muscleSprings.size()));
            smrOff.push_back(smrOff.back() + static_cast<int>(t.springMuscleRefs.size()));
            psOff.push_back(psOff.back() + static_cast<int>(t.pointSprings.size()));
            pvOff.push_back(pvOff.back() + static_cast<int>(t.pointVoxels.size()));
            mass.push_back(t.mass);
            totalMass.push_back(t.totalMass);
        }
        b.n = n;
        b.pOff = upload(pOff); b.sOff = upload(sOff); b.vOff = upload(vOff); b.mOff = upload(mOff);
        b.msOff = upload(msOff); b.smrOff = upload(smrOff); b.psOff = upload(psOff); b.pvOff = upload(pvOff);
        b.x = upload(x); b.xPrev = upload(x); b.xPred = upload(x); b.v = upload(v);
        b.jacobiNorm = upload(jn); b.inertiaNorm = upload(in);
        b.springA = upload(sa); b.springB = upload(sb); b.springK = upload(sk);
        b.springRest = upload(srest); b.springInvLen = upload(sinv);
        b.springA0 = upload(a0); b.springA1 = upload(a1);
        b.springMuscleBegin = upload(smb); b.springMuscleEnd = upload(sme);
        b.springMuscleRefs = upload(smr); b.muscleSprings = upload(msp);
        b.springForce = upload(std::vector<V3<T>>(sa.size()));
        // O CSR ponto→molas de cada criatura tem np+1 entradas: a da criatura c começa
        // em pOff[c] + c (por isso o kernel usa p0 + b + i).
        b.pointSpringBegin = upload(psb); b.pointSprings = upload(ps);
        b.voxelCorners = upload(vc); b.volRest0 = upload(vrest); b.volMuscleRef = upload(vmr);
        b.voxelK = upload(vk);
        b.voxelForce = upload(std::vector<V3<T>>(vc.size()));
        b.pointVoxelBegin = upload(pvb); b.pointVoxels = upload(pv);
        b.musclePhase = upload(mph); b.muscleScale = upload(msc);
        b.freq = upload(fr); b.amp = upload(am);
        b.deltaOld = nullptr; b.deltaNew = nullptr;  // sem cérebro (DeviceBrain::attach liga)
        b.time = upload(std::vector<double>(n, 0.0));
        b.offX = upload(std::vector<double>(n, 0.0));
        b.offZ = upload(std::vector<double>(n, 0.0));
        b.recenter = 0;
        b.flags = upload(std::vector<unsigned int>(n, 0u));
        {
            std::vector<T> m;
            for (const auto& t : tops)
                for (double q : t.mass) m.push_back(T(q));
            b.mass = upload(m);
        }
        b.totalMass = upload(totalMass);
        b.lastComX = upload(std::vector<double>(n, 0.0));
        b.lastComZ = upload(std::vector<double>(n, 0.0));
        b.pathLen = upload(std::vector<double>(n, 0.0));
        b.feetSum = upload(std::vector<double>(n, 0.0));
        b.airFrames = upload(std::vector<int>(n, 0));
        b.measFrames = upload(std::vector<int>(n, 0));
        b.maxComX = upload(std::vector<double>(n, -1e300));  // como EvalResult::maxComX
        b.minComX = upload(std::vector<double>(n, 1e300));   // como EvalResult::minComX
        b.winComX = upload(std::vector<double>(n, 0.0));
        b.winComZ = upload(std::vector<double>(n, 0.0));
        b.maxWinSpeed = upload(std::vector<double>(n, 0.0));
        b.spikeFrames = upload(std::vector<int>(n, 0));
    }

    /// Sobe os perfis de terreno: perCreature[c] = terreno da criatura c (nullptr = chão
    /// plano). Perfis repetidos (mesmo ponteiro) são enviados uma vez só. Chamar depois de
    /// build(). Se nenhuma criatura tiver terreno, o lote segue o caminho plano de sempre.
    void uploadTerrains(const std::vector<const Terrain*>& perCreature) {
        std::vector<const Terrain*> uniq;  // ordem da primeira aparição: determinística
        std::vector<int> of(perCreature.size(), -1);
        for (size_t c = 0; c < perCreature.size(); ++c) {
            if (!perCreature[c]) continue;
            size_t k = 0;
            while (k < uniq.size() && uniq[k] != perCreature[c]) ++k;
            if (k == uniq.size()) uniq.push_back(perCreature[c]);
            of[c] = static_cast<int>(k);
        }
        if (uniq.empty()) { b.terrOf = nullptr; return; }
        std::vector<int> off{0}, cnt;
        std::vector<double> x0, cell;
        std::vector<T> hs;
        for (const Terrain* t : uniq) {
            for (double h : t->height) hs.push_back(T(h));
            cnt.push_back(static_cast<int>(t->height.size()));
            off.push_back(off.back() + cnt.back());
            x0.push_back(t->x0);
            cell.push_back(t->cell);
        }
        off.pop_back();
        b.terrOf = upload(of);
        b.terrOff = upload(off); b.terrN = upload(cnt);
        b.terrX0 = upload(x0); b.terrCell = upload(cell);
        b.terrH = upload(hs);
    }

    /// Posições de volta para o host (em double).
    std::vector<Vec3> positions() const {
        std::vector<V3<T>> h(pOff.back());
        CUDA_OK(cudaMemcpy(h.data(), b.x, h.size() * sizeof(V3<T>), cudaMemcpyDeviceToHost));
        std::vector<double> ox(b.n), oz(b.n);
        CUDA_OK(cudaMemcpy(ox.data(), b.offX, b.n * sizeof(double), cudaMemcpyDeviceToHost));
        CUDA_OK(cudaMemcpy(oz.data(), b.offZ, b.n * sizeof(double), cudaMemcpyDeviceToHost));
        std::vector<Vec3> out(h.size());
        for (int c = 0; c < b.n; ++c)
            for (int i = pOff[c]; i < pOff[c + 1]; ++i)  // posição global = local + deslocamento acumulado
                out[i] = Vec3(double(h[i].x) + ox[c], double(h[i].y), double(h[i].z) + oz[c]);
        return out;
    }
};


// -----------------------------------------------------------------------------
// Utilitários de lado da CPU
// -----------------------------------------------------------------------------
inline Vec3 com(const Vec3* p, const std::vector<double>& mass, double total) {
    Vec3 c;
    for (size_t i = 0; i < mass.size(); ++i) c += p[i] * mass[i];
    return c / total;
}

// Parâmetros iguais para todas as criaturas do lote, a partir de SimParams e WorldParams: sub-passos, iterações,
// h = frameDt/substeps, amortecimento global (dampOverH = max(0, 1 − γ·h)/h), gravidade, atritos e a rampa do músculo.
inline Common commonFrom(const SimParams& sp, const WorldParams& w, const OpenLoopController& ctrl) {
    Common P{};
    P.substeps = sp.substeps;
    P.iters = std::max(1, sp.jacobiIterations);
    P.h = sp.frameDt / sp.substeps;
    P.dampOverH = std::max(0.0, 1.0 - sp.damping * P.h) / P.h;
    P.gravity = w.gravity;
    P.muS = w.frictionStatic;
    P.muK = w.frictionDynamic;
    P.wallScale = w.wallFrictionScale;
    P.stiffVolume = sp.stiffVolume;
    P.settle = ctrl.settleTime;
    P.rampT = ctrl.rampTime;
    return P;
}

}  // namespace genese_gpu
