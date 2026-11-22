// =============================================================================
// voxel_grid.cpp — Implementação da grade de voxels (ver voxel_grid.hpp)
// =============================================================================
#include "voxel_grid.hpp"

#include <algorithm>
#include <cstring>

namespace genese {

VoxelGrid::VoxelGrid(int nx, int ny, int nz)
    : nx_(nx), ny_(ny), nz_(nz),
      mat_(static_cast<size_t>(nx) * ny * nz, Material::Empty),
      phase_(static_cast<size_t>(nx) * ny * nz, 0.0) {}

int VoxelGrid::countFilled() const {
    return static_cast<int>(std::count_if(mat_.begin(), mat_.end(),
                                          [](Material m) { return m != Material::Empty; }));
}

int VoxelGrid::count(Material m) const {
    return static_cast<int>(std::count(mat_.begin(), mat_.end(), m));
}

int VoxelGrid::keepLargestComponent() {
    const int n = size();
    // label[i] = id da componente do voxel i (-1 = vazio ou ainda não visitado)
    std::vector<int> label(n, -1);
    std::vector<int> stack;
    stack.reserve(n);

    int bestLabel = -1, bestSize = 0, nextLabel = 0;

    // Varredura em ordem fixa (índice linear crescente) → resultado determinístico.
    for (int start = 0; start < n; ++start) {
        if (mat_[start] == Material::Empty || label[start] != -1) continue;

        // Busca em profundidade (DFS) com pilha explícita, para evitar recursão profunda.
        const int id = nextLabel++;
        int compSize = 0;
        label[start] = id;
        stack.push_back(start);
        while (!stack.empty()) {
            const int i = stack.back();
            stack.pop_back();
            ++compSize;
            const int x = i % nx_, y = (i / nx_) % ny_, z = i / (nx_ * ny_);
            // Os 6 vizinhos de face: ±x, ±y, ±z
            const int dx[6] = {1, -1, 0, 0, 0, 0};
            const int dy[6] = {0, 0, 1, -1, 0, 0};
            const int dz[6] = {0, 0, 0, 0, 1, -1};
            for (int k = 0; k < 6; ++k) {
                const int X = x + dx[k], Y = y + dy[k], Z = z + dz[k];
                if (!inside(X, Y, Z)) continue;
                const int j = index(X, Y, Z);
                if (mat_[j] == Material::Empty || label[j] != -1) continue;
                label[j] = id;
                stack.push_back(j);
            }
        }
        if (compSize > bestSize) { bestSize = compSize; bestLabel = id; }  // ">" estrito: o empate fica com a primeira
    }

    int removed = 0;
    for (int i = 0; i < n; ++i) {
        if (mat_[i] != Material::Empty && label[i] != bestLabel) {
            mat_[i] = Material::Empty;
            phase_[i] = 0.0;
            ++removed;
        }
    }
    return removed;
}

void VoxelGrid::dropToFloor() {
    // Acha a camada y mais baixa com algum voxel.
    int minY = ny_;
    for (int z = 0; z < nz_; ++z)
        for (int y = 0; y < ny_; ++y)
            for (int x = 0; x < nx_; ++x)
                if (mat_[index(x, y, z)] != Material::Empty) minY = std::min(minY, y);
    if (minY == 0 || minY == ny_) return;  // já está no chão, ou a grade está vazia

    // Desce tudo minY camadas (percorre y crescente, então nunca sobrescreve antes de copiar).
    for (int z = 0; z < nz_; ++z)
        for (int y = 0; y < ny_; ++y)
            for (int x = 0; x < nx_; ++x) {
                const int dst = index(x, y, z);
                if (y + minY < ny_) {
                    const int src = index(x, y + minY, z);
                    mat_[dst] = mat_[src];
                    phase_[dst] = phase_[src];
                } else {
                    mat_[dst] = Material::Empty;
                    phase_[dst] = 0.0;
                }
            }
}

double VoxelGrid::bilateralSymmetry() const {
    int minX = nx_, maxX = -1, minZ = nz_, maxZ = -1, total = 0;
    for (int z = 0; z < nz_; ++z)
        for (int y = 0; y < ny_; ++y)
            for (int x = 0; x < nx_; ++x)
                if (mat_[index(x, y, z)] != Material::Empty) {
                    minX = std::min(minX, x); maxX = std::max(maxX, x);
                    minZ = std::min(minZ, z); maxZ = std::max(maxZ, z);
                    ++total;
                }
    if (total == 0) return 0.0;
    int matchX = 0, matchZ = 0;
    for (int z = 0; z < nz_; ++z)
        for (int y = 0; y < ny_; ++y)
            for (int x = 0; x < nx_; ++x) {
                const Material m = mat_[index(x, y, z)];
                if (m == Material::Empty) continue;
                // Espelho pelo centro da caixa: x' = minX + maxX - x (sempre inteiro).
                if (mat_[index(minX + maxX - x, y, z)] == m) ++matchX;
                if (mat_[index(x, y, minZ + maxZ - z)] == m) ++matchZ;
            }
    return static_cast<double>(std::max(matchX, matchZ)) / total;
}

bool VoxelGrid::sameAs(const VoxelGrid& o) const {
    if (nx_ != o.nx_ || ny_ != o.ny_ || nz_ != o.nz_) return false;
    for (size_t i = 0; i < mat_.size(); ++i) {
        if (mat_[i] != o.mat_[i]) return false;
        if (mat_[i] == Material::Muscle && phase_[i] != o.phase_[i]) return false;  // comparação exata: é o mesmo double?
    }
    return true;
}

namespace {
/// FNV-1a de 64 bits: passo de mistura de um byte. Simples, determinístico e sem libm.
inline void fnvByte(uint64_t& h, uint8_t b) { h ^= b; h *= 1099511628211ULL; }
inline void fnvWord(uint64_t& h, uint64_t w) { for (int k = 0; k < 8; ++k) fnvByte(h, static_cast<uint8_t>(w >> (8 * k))); }
}  // namespace

uint64_t VoxelGrid::silhouetteHash() const {
    uint64_t h = 14695981039346656037ULL;
    fnvWord(h, static_cast<uint64_t>(nx_)); fnvWord(h, static_cast<uint64_t>(ny_)); fnvWord(h, static_cast<uint64_t>(nz_));
    for (size_t i = 0; i < mat_.size(); ++i) fnvByte(h, mat_[i] == Material::Empty ? 0 : 1);
    return h;
}

uint64_t VoxelGrid::bodyHash() const {
    uint64_t h = 14695981039346656037ULL;
    fnvWord(h, static_cast<uint64_t>(nx_)); fnvWord(h, static_cast<uint64_t>(ny_)); fnvWord(h, static_cast<uint64_t>(nz_));
    for (size_t i = 0; i < mat_.size(); ++i) {
        fnvByte(h, static_cast<uint8_t>(mat_[i]));
        if (mat_[i] == Material::Muscle) {
            uint64_t bits;
            std::memcpy(&bits, &phase_[i], sizeof bits);
            fnvWord(h, bits);
        }
    }
    return h;
}

VoxelGrid VoxelGrid::rotatedY90() const {
    VoxelGrid out(nz_, ny_, nx_);
    for (int z = 0; z < nz_; ++z)
        for (int y = 0; y < ny_; ++y)
            for (int x = 0; x < nx_; ++x) {
                const int i = index(x, y, z);
                if (mat_[i] != Material::Empty) out.set(z, y, nx_ - 1 - x, mat_[i], phase_[i]);
            }
    return out;
}

double VoxelGrid::occupancyChangedFraction(const VoxelGrid& a, const VoxelGrid& b) {
    if (a.nx_ != b.nx_ || a.ny_ != b.ny_ || a.nz_ != b.nz_ || a.mat_.empty()) return 1.0;
    int diff = 0;
    for (size_t i = 0; i < a.mat_.size(); ++i)
        if ((a.mat_[i] == Material::Empty) != (b.mat_[i] == Material::Empty)) ++diff;
    return static_cast<double>(diff) / static_cast<double>(a.mat_.size());
}

}  // namespace genese
