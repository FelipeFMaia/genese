// =============================================================================
// brain_gpu.cuh — O CÉREBRO na GPU: um kernel separado, em double, que roda antes da física
// -----------------------------------------------------------------------------
// O kernel da física (stepFrameGatherKernel) usa 47,9 dos 48 KB de memória compartilhada de um bloco, então nada do cérebro
// cabe nele (docs/PLANO_SENTIDOS_2026-11-27.md §4.4). O cérebro roda, portanto, num kernel PRÓPRIO (`brainKernel`), na mesma
// fila (stream), lançado antes da física no início de cada período de `period` quadros (15 Hz): a ordem fica garantida. Ele lê as
// posições e velocidades que a física deixou na memória GLOBAL ao fim do quadro anterior e escreve, em memória global, as
// correções δ de cada músculo (deltaOld/deltaNew) e o estado recorrente (mensagens e memória). A física só ganha dois ponteiros
// (Batch::deltaOld/deltaNew; nullptr = o músculo de sempre) e o índice do sub-passo no período (Common::brainSub0/brainTotal).
//
// É a MESMA conta da CPU: as funções de core/control/brain_math.hpp (GENESE_HD) rodam aqui e lá. Tudo em DOUBLE (mesmo com a
// física em float: as posições em float viram double, mais o deslocamento acumulado das coordenadas locais). A ordem das somas:
//   • reduções (centro de massa, velocidade do centro de massa, eixos do corpo): a thread t soma os pontos t, t+256, t+512, ... em
//     ordem crescente e depois uma árvore binária fixa (w = 128 ... 1), exatamente o que reduceFixed (senses.cpp) emula na CPU;
//   • a visão e a rede por voxel: cada neurônio é calculado por inteiro por UMA thread, com a soma em ordem de índice.
// Resultado: com a física em double (modo de validação), a GPU é bit a bit igual à CPU também com cérebro (teste T4).
//
// Memória: compartilhada ~34 KB (12 reduções × 256 + área da visão); global ~0,4 MB por criatura (estado e pesos).
// =============================================================================
#pragma once

#include "physics_gpu.cuh"
#include "control/brain_math.hpp"
#include "control/senses.hpp"

namespace genese_gpu {
using genese::BrainOffsets;
using genese::BrainSpec;
using genese::BrainStatic;
using genese::Genome;

/// Ponteiros de dispositivo do cérebro de um lote (por criatura, concatenados como o Batch).
struct BrainView {
    const long long* wOff;       ///< deslocamento dos pesos da criatura (−1 = bicho cego: o kernel não faz nada)
    const double* w;             ///< pesos de todos os cérebros
    const int* neigh;            ///< 6 por voxel (índice local do vizinho de face; −1 = nenhum), indexado por vOff·6
    const double* ident;         ///< 6 por voxel
    const double* vphase;        ///< fase de cada voxel
    const double* vvol0;         ///< volume de repouso de cada voxel
    const double *pmass, *palpha, *pbeta;  ///< por ponto, indexados por pOff
    double* state;               ///< 2 buffers × stateStride por voxel, indexado por vOff·stride·2
    double *deltaOld, *deltaNew; ///< um por músculo (indexados por mOff)
};

/// Altura do terreno em x GLOBAL (double) para o código compartilhado: mesma conta de Terrain::heightAt (cellOf em double, índice fora do perfil = 0).
template <typename T>
struct GpuHeight {
    TerrView<T> tv;
    __device__ double operator()(double xg) const { return tv.h ? static_cast<double>(tHeight(tv, tCellOf(tv, xg))) : 0.0; }
};

struct BlockSync { __device__ void operator()() const { __syncthreads(); } };

/// Memória compartilhada dinâmica do brainKernel (em bytes) para o formato `sp`.
inline size_t brainSharedBytes(const BrainSpec& sp) {
    const size_t doubles = static_cast<size_t>(genese::bm::kBrainReductions) * genese::kBrainLanes + genese::bm::visionScratchSize(sp) +
                           sp.visionSamples + sp.numGlobals() + sp.hidden;
    return doubles * sizeof(double);
}

/// UMA decisão do cérebro para todas as criaturas do lote (um bloco de 256 threads por criatura). `parity` = nº da decisão & 1: qual dos
/// dois buffers de estado é lido (a decisão anterior) e qual é escrito.
template <typename T>
__global__ void __launch_bounds__(256) brainKernel(Batch<T> B, BrainView V, BrainSpec sp, BrainOffsets off, int parity) {
    using namespace genese;
    const int b = blockIdx.x;
    if (b >= B.n) return;
    const long long wo = V.wOff[b];
    if (wo < 0) return;
    const int tid = threadIdx.x, nt = blockDim.x;
    const double* w = V.w + wo;
    const int p0 = B.pOff[b], np = B.pOff[b + 1] - p0;
    const int v0 = B.vOff[b], nv = B.vOff[b + 1] - v0;
    const int m0 = B.mOff[b];
    const double offX = B.offX[b], offZ = B.offZ[b];
    const GpuHeight<T> H{terrainOf(B, b)};
    extern __shared__ double sm[];
    constexpr int Q = bm::kBrainReductions;
    double* red = sm;                                        // Q × 256
    double* scratch = red + Q * kBrainLanes;                 // área da rede de visão
    double* strip = scratch + bm::visionScratchSize(sp);     // a faixa de visão
    double* gAll = strip + sp.visionSamples;                 // os globais: 8 sentidos + latente da visão
    double* G = gAll + sp.numGlobals();                      // parte global da camada oculta
    __shared__ bm::BrainFrame fr;

    // (1) Reduções de ordem fixa: a thread t soma os pontos t, t + 256, ... em ordem crescente.
    {
        double acc[Q];
        for (int q = 0; q < Q; ++q) acc[q] = 0.0;
        double t12[Q];
        for (int i = tid; i < np; i += nt) {
            const V3<T> x = B.x[p0 + i], v = B.v[p0 + i];
            bm::pointTerms(V.pmass[p0 + i], V.palpha[p0 + i], V.pbeta[p0 + i], static_cast<double>(x.x) + offX, static_cast<double>(x.y),
                           static_cast<double>(x.z) + offZ, static_cast<double>(v.x), static_cast<double>(v.y), static_cast<double>(v.z), t12);
            for (int q = 0; q < Q; ++q) acc[q] += t12[q];
        }
        for (int q = 0; q < Q; ++q) red[q * kBrainLanes + tid] = acc[q];
        __syncthreads();
        for (int wv = kBrainLanes / 2; wv > 0; wv >>= 1) {
            if (tid < wv)
                for (int q = 0; q < Q; ++q) red[q * kBrainLanes + tid] += red[q * kBrainLanes + tid + wv];
            __syncthreads();
        }
    }
    if (tid == 0) {
        double r[Q];
        for (int q = 0; q < Q; ++q) r[q] = red[q * kBrainLanes];
        bm::computeFrame(sp, r, B.totalMass[b], H, fr);
    }
    __syncthreads();

    // (2) Faixa de visão, rede de visão (convoluções) e a parte global da camada oculta (uma vez por criatura).
    for (int j = tid; j < sp.visionSamples; j += nt) strip[j] = sp.maskSenses ? 0.0 : bm::visionSample(sp, fr, H, j);
    if (tid < genese::kBrainGlobalSenses) gAll[tid] = fr.g[tid];
    __syncthreads();
    bm::visionForward(sp, off, w, strip, scratch, gAll + genese::kBrainGlobalSenses, tid, nt, BlockSync());
    if (sp.maskVision || sp.maskSenses)
        for (int i = tid; i < sp.latent; i += nt) gAll[genese::kBrainGlobalSenses + i] = 0.0;
    __syncthreads();
    for (int h = tid; h < sp.hidden; h += nt) G[h] = bm::globalPart(sp, off, w, gAll, h);
    __syncthreads();

    // (3) A rede de cada voxel (uma thread por voxel, laço em passos de 256).
    const int M = sp.msgChannels, S = sp.stateStride(), mem = sp.memory;
    double* stBase = V.state + static_cast<long long>(v0) * S * 2;
    const double* stCur = stBase + static_cast<long long>(parity) * nv * S;
    double* stNew = stBase + static_cast<long long>(1 - parity) * nv * S;
    const double t = B.time[b];
    for (int vx = tid; vx < nv; vx += nt) {
        double P[8][3], Vv[8][3], sides[genese::kBrainMaxIn], out[genese::kBrainMaxOut];
        for (int c = 0; c < 8; ++c) {
            const int p = B.voxelCorners[(v0 + vx) * 8 + c];
            const V3<T> x = B.x[p0 + p], v = B.v[p0 + p];
            P[c][0] = static_cast<double>(x.x) + offX; P[c][1] = static_cast<double>(x.y); P[c][2] = static_cast<double>(x.z) + offZ;
            Vv[c][0] = static_cast<double>(v.x); Vv[c][1] = static_cast<double>(v.y); Vv[c][2] = static_cast<double>(v.z);
        }
        for (int d = 0; d < genese::kBrainSides; ++d) {
            const int nb = V.neigh[(v0 + vx) * 6 + d];
            for (int c = 0; c < M; ++c) sides[d * M + c] = nb < 0 ? 0.0 : stCur[static_cast<long long>(nb) * S + (d ^ 1) * M + c];
        }
        bm::voxelDecide(sp, off, w, G, V.ident + static_cast<long long>(v0 + vx) * genese::kBrainIdentity, V.vphase[v0 + vx], B.freq[b], t, P, Vv,
                        V.vvol0[v0 + vx], fr, sides, stCur + static_cast<long long>(vx) * S + genese::kBrainSides * M, 0, H, out);
        double* mine = stNew + static_cast<long long>(vx) * S;
        for (int i = 0; i < genese::kBrainSides * M; ++i) mine[i] = out[1 + i];
        for (int i = 0; i < mem; ++i) mine[genese::kBrainSides * M + i] = out[1 + genese::kBrainSides * M + i];
        const int mr = B.volMuscleRef[v0 + vx];
        if (mr >= 0) {
            V.deltaOld[m0 + mr] = V.deltaNew[m0 + mr];
            V.deltaNew[m0 + mr] = 2.0 * out[0];
        }
    }
}

/// Teste do código compartilhado NA GPU: bsin/bexp/btanh de N entradas, para comparar bit a bit com det:: no hospedeiro.
__global__ void brainMathKernel(const double* in, double* outSin, double* outExp, double* outTanh, int n) {
    const int i = blockIdx.x * blockDim.x + threadIdx.x;
    if (i < n) {
        outSin[i] = genese::bm::bsin(in[i]);
        outExp[i] = genese::bm::bexp(in[i]);
        outTanh[i] = genese::bm::btanh(in[i]);
    }
}

// -----------------------------------------------------------------------------
// Lado da CPU: monta os buffers do cérebro de um lote e lança o kernel
// -----------------------------------------------------------------------------
struct DeviceBrain {
    BrainSpec spec;
    BrainOffsets off;
    bool any = false;           ///< algum bicho do lote tem cérebro
    BrainView view{};
    int decisions = 0;          ///< decisões já lançadas (a paridade escolhe o buffer de estado)
    std::vector<void*> allocs;

    ~DeviceBrain() { for (void* p : allocs) cudaFree(p); }
    template <typename U>
    U* upload(const std::vector<U>& h) {
        U* d = nullptr;
        CUDA_OK(cudaMalloc(&d, std::max<size_t>(1, h.size()) * sizeof(U)));
        if (!h.empty()) CUDA_OK(cudaMemcpy(d, h.data(), h.size() * sizeof(U), cudaMemcpyHostToDevice));
        allocs.push_back(d);
        return d;
    }

    /// `genomes[c]` = o genoma da criatura c (nullptr ou sem cérebro = cego); `tops[c]` = a topologia exportada no repouso. Todos os
    /// cérebros do lote precisam ter o MESMO BrainSpec (senão lança exceção: a GPU recusa, e a evolução cai para a CPU).
    template <typename T>
    void build(DeviceBatch<T>& db, const std::vector<SoftBody::Topology>& tops, const std::vector<const Genome*>& genomes) {
        const int n = static_cast<int>(tops.size());
        bool haveSpec = false;
        std::vector<long long> wOff(n, -1);
        std::vector<double> w, ident, vphase, vvol0, pmass, palpha, pbeta;
        std::vector<int> neigh;
        long long stateTotal = 0;
        int muscles = 0;
        std::vector<int> vOff{0};
        for (int c = 0; c < n; ++c) {
            const SoftBody::Topology& t = tops[c];
            const bool brain = genomes[c] && genomes[c]->hasBrain();
            if (brain) {
                if (!haveSpec) { spec = genomes[c]->brainSpec; haveSpec = true; }
                else if (spec != genomes[c]->brainSpec) throw std::runtime_error("cérebros com BrainSpec diferentes no mesmo lote");
                if (genomes[c]->brain.size() != static_cast<size_t>(spec.numGenes())) throw std::runtime_error("cérebro com número de genes errado");
            }
            const BrainStatic st = brain ? BrainStatic::build(t) : BrainStatic();
            const int nv = static_cast<int>(t.volRest0.size()), np = static_cast<int>(t.x.size());
            if (brain) {
                wOff[c] = static_cast<long long>(w.size());
                w.insert(w.end(), genomes[c]->brain.begin(), genomes[c]->brain.end());
                neigh.insert(neigh.end(), st.neigh.begin(), st.neigh.end());
                ident.insert(ident.end(), st.ident.begin(), st.ident.end());
                vphase.insert(vphase.end(), st.phase.begin(), st.phase.end());
                vvol0.insert(vvol0.end(), st.volRest0.begin(), st.volRest0.end());
                pmass.insert(pmass.end(), st.mass.begin(), st.mass.end());
                palpha.insert(palpha.end(), st.alpha.begin(), st.alpha.end());
                pbeta.insert(pbeta.end(), st.beta.begin(), st.beta.end());
            } else {  // enchimento do tamanho certo (o kernel não toca)
                neigh.insert(neigh.end(), static_cast<size_t>(nv) * 6, -1);
                ident.insert(ident.end(), static_cast<size_t>(nv) * genese::kBrainIdentity, 0.0);
                vphase.insert(vphase.end(), nv, 0.0);
                vvol0.insert(vvol0.end(), nv, 1.0);
                pmass.insert(pmass.end(), np, 0.0);
                palpha.insert(palpha.end(), np, 0.0);
                pbeta.insert(pbeta.end(), np, 0.0);
            }
            vOff.push_back(vOff.back() + nv);
            muscles += static_cast<int>(t.muscleVoxels.size());
            any = any || brain;
        }
        if (!any) return;
        off = spec.offsets();
        stateTotal = static_cast<long long>(vOff.back()) * spec.stateStride() * 2;
        view.wOff = upload(wOff);
        view.w = upload(w);
        view.neigh = upload(neigh);
        view.ident = upload(ident);
        view.vphase = upload(vphase);
        view.vvol0 = upload(vvol0);
        view.pmass = upload(pmass);
        view.palpha = upload(palpha);
        view.pbeta = upload(pbeta);
        view.state = upload(std::vector<double>(static_cast<size_t>(stateTotal), 0.0));
        view.deltaOld = upload(std::vector<double>(static_cast<size_t>(muscles), 0.0));
        view.deltaNew = upload(std::vector<double>(static_cast<size_t>(muscles), 0.0));
        db.b.deltaOld = view.deltaOld;  // liga o ramo do cérebro nos kernels da física
        db.b.deltaNew = view.deltaNew;
    }

    /// Uma decisão para todo o lote (chamar no início de cada período, antes do kernel da física do quadro).
    template <typename T>
    void decide(DeviceBatch<T>& db) {
        if (!any) return;
        brainKernel<T><<<db.b.n, 256, brainSharedBytes(spec)>>>(db.b, view, spec, off, decisions & 1);
        CUDA_OK(cudaGetLastError());
        ++decisions;
    }

    /// Prepara Common para o quadro f (1-based) da simulação: o índice do 1º sub-passo dentro do período do cérebro.
    void frameParams(Common& P, int f, int substeps) const {
        if (!any) return;
        P.brainSub0 = ((f - 1) % spec.period) * substeps;
        P.brainTotal = spec.period * substeps;
    }
    /// true se este quadro f (1-based) começa um período (o cérebro decide antes dele).
    bool decidesAt(int f) const { return any && (f - 1) % spec.period == 0; }
};

}  // namespace genese_gpu
