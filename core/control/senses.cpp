// =============================================================================
// senses.cpp — Tabelas estáticas dos sentidos e reduções de ordem fixa (ver senses.hpp)
// -----------------------------------------------------------------------------
// Dois trabalhos: (1) BrainStatic::build pré-computa, uma vez por bicho, o que não muda
// durante a simulação (vizinhos de face, identidade de cada voxel, pesos α e β das somas
// que dão o referencial do corpo); (2) reduceFixed faz as somas de cada decisão numa
// ordem fixa que a GPU reproduz exatamente (CPU, GPU em double e WASM dão o mesmo bit).
// =============================================================================
#include "senses.hpp"

#include <cmath>

namespace genese {

// Pré-computa tudo o que NÃO muda durante a simulação: cantos, volumes de repouso, fase, massas, os 6 vizinhos
// de face de cada voxel (tabela célula → voxel), a IDENTIDADE (posição de repouso normalizada e one-hot do tecido) e os
// pesos α e β das reduções, por ajuste afim de Müller et al. 2005 (ver
// a dedução no topo do arquivo). Roda uma vez por bicho.
BrainStatic BrainStatic::build(const SoftBody::Topology& t) {
    BrainStatic s;
    s.nv = static_cast<int>(t.volRest0.size());
    s.np = static_cast<int>(t.x.size());
    s.nm = static_cast<int>(t.muscleVoxels.size());
    s.corners = t.voxelCorners;
    s.volRest0 = t.volRest0;
    s.phase = t.voxelPhase;
    s.muscleRef = t.volMuscleRef;
    s.mass = t.mass;
    s.totalMass = t.totalMass;

    // Vizinhos de face pela grade: tabela célula → voxel.
    const int nx = t.gridNx, ny = t.gridNy, nz = t.gridNz;
    std::vector<int> cell(static_cast<size_t>(nx) * ny * nz, -1);
    auto at = [&](int x, int y, int z) { return x + nx * (y + ny * z); };
    for (int v = 0; v < s.nv; ++v) cell[at(t.voxelGx[v], t.voxelGy[v], t.voxelGz[v])] = v;
    static const int dir[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    s.neigh.assign(static_cast<size_t>(s.nv) * 6, -1);
    s.ident.assign(static_cast<size_t>(s.nv) * kBrainIdentity, 0.0);
    for (int v = 0; v < s.nv; ++v) {
        const int g[3] = {t.voxelGx[v], t.voxelGy[v], t.voxelGz[v]};
        for (int d = 0; d < 6; ++d) {
            const int a = g[0] + dir[d][0], b = g[1] + dir[d][1], c = g[2] + dir[d][2];
            if (a >= 0 && b >= 0 && c >= 0 && a < nx && b < ny && c < nz) s.neigh[static_cast<size_t>(v) * 6 + d] = cell[at(a, b, c)];
        }
        double* id = &s.ident[static_cast<size_t>(v) * kBrainIdentity];
        id[0] = 2.0 * (g[0] + 0.5) / nx - 1.0;
        id[1] = 2.0 * (g[1] + 0.5) / ny - 1.0;
        id[2] = 2.0 * (g[2] + 0.5) / nz - 1.0;
        const int m = t.voxelMaterial[v];  // Material: 1 mole, 2 rígido, 3 músculo
        id[3] = m == 1 ? 1.0 : 0.0;
        id[4] = m == 2 ? 1.0 : 0.0;
        id[5] = m == 3 ? 1.0 : 0.0;
    }

    // Ajuste afim (Müller et al. 2005): C, M, M⁻¹, α e β, em double e em ordem fixa de pontos.
    double cx = 0.0, cy = 0.0, cz = 0.0;
    for (int i = 0; i < s.np; ++i) { cx += s.mass[i] * t.x[i].x; cy += s.mass[i] * t.x[i].y; cz += s.mass[i] * t.x[i].z; }
    cx /= s.totalMass; cy /= s.totalMass; cz /= s.totalMass;
    double M[3][3] = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}};
    for (int i = 0; i < s.np; ++i) {
        const double d[3] = {t.x[i].x - cx, t.x[i].y - cy, t.x[i].z - cz};
        for (int a = 0; a < 3; ++a)
            for (int b = 0; b < 3; ++b) M[a][b] += s.mass[i] * d[a] * d[b];
    }
    // Inversa 3×3 pela adjunta. M é simétrica positiva (os cantos de um voxel ocupam as 3 dimensões); se algo degenerar, α = β = 0.
    const double c00 = M[1][1] * M[2][2] - M[1][2] * M[2][1];
    const double c01 = M[1][2] * M[2][0] - M[1][0] * M[2][2];
    const double c02 = M[1][0] * M[2][1] - M[1][1] * M[2][0];
    const double det = M[0][0] * c00 + M[0][1] * c01 + M[0][2] * c02;
    double wx[3] = {0, 0, 0}, wy[3] = {0, 0, 0};
    if (std::fabs(det) > 1e-300) {
        const double inv[3][3] = {
            {c00 / det, (M[0][2] * M[2][1] - M[0][1] * M[2][2]) / det, (M[0][1] * M[1][2] - M[0][2] * M[1][1]) / det},
            {c01 / det, (M[0][0] * M[2][2] - M[0][2] * M[2][0]) / det, (M[0][2] * M[1][0] - M[0][0] * M[1][2]) / det},
            {c02 / det, (M[0][1] * M[2][0] - M[0][0] * M[2][1]) / det, (M[0][0] * M[1][1] - M[0][1] * M[1][0]) / det}};
        for (int a = 0; a < 3; ++a) { wx[a] = inv[a][0]; wy[a] = inv[a][1]; }  // M⁻¹ eₓ e M⁻¹ e_y
    }
    s.alpha.resize(s.np);
    s.beta.resize(s.np);
    for (int i = 0; i < s.np; ++i) {
        const double d0 = t.x[i].x - cx, d1 = t.x[i].y - cy, d2 = t.x[i].z - cz;
        s.alpha[i] = s.mass[i] * (d0 * wx[0] + d1 * wx[1] + d2 * wx[2]);
        s.beta[i] = s.mass[i] * (d0 * wy[0] + d1 * wy[1] + d2 * wy[2]);
    }
    return s;
}

// Soma de ordem FIXA: o ponto i vai para a faixa (i mod 256), em ordem crescente; depois uma árvore binária
// fixa (256 → 128 → … → 1). É a mesma ordem de soma de um bloco de 256 threads da GPU, o que garante o mesmo
// resultado bit a bit entre CPU, GPU (em double) e WASM.
void reduceFixed(const BrainStatic& st, const Vec3* x, const Vec3* v, double* red12, std::vector<double>& partial) {
    constexpr int Q = bm::kBrainReductions, W = kBrainLanes;
    partial.assign(static_cast<size_t>(W) * Q, 0.0);
    double t[Q];
    for (int i = 0; i < st.np; ++i) {
        bm::pointTerms(st.mass[i], st.alpha[i], st.beta[i], x[i].x, x[i].y, x[i].z, v[i].x, v[i].y, v[i].z, t);
        double* p = &partial[static_cast<size_t>(i % W) * Q];
        for (int q = 0; q < Q; ++q) p[q] += t[q];
    }
    for (int w = W / 2; w > 0; w >>= 1)
        for (int k = 0; k < w; ++k)
            for (int q = 0; q < Q; ++q) partial[static_cast<size_t>(k) * Q + q] += partial[static_cast<size_t>(k + w) * Q + q];
    for (int q = 0; q < Q; ++q) red12[q] = partial[q];
}

}  // namespace genese
