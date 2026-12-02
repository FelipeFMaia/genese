// =============================================================================
// voxel_grid.cpp — Implementação da grade de voxels (ver voxel_grid.hpp)
// -----------------------------------------------------------------------------
// A grade guarda, por célula, um material (vazio, mole, rígido, músculo) e uma fase (só
// importa nos músculos). Aqui estão as operações sobre o corpo inteiro: manter só a maior
// componente conexa, apoiar no chão, medir simetria, comparar e gerar hashes (silhueta e
// corpo completo), girar 90°. Todas as varreduras seguem o índice linear (x mais rápido),
// uma ordem fixa: o resultado não depende de nada além do conteúdo da grade (determinismo).
// =============================================================================
#include "voxel_grid.hpp"

#include <algorithm>
#include <cstring>

namespace genese {

// Cria uma grade nx × ny × nz vazia: todos os voxels Empty e fase 0. O índice linear é
// x + nx·(y + ny·z) (x varia mais rápido); toda varredura do projeto segue essa ordem,
// o que torna os resultados determinísticos.
VoxelGrid::VoxelGrid(int nx, int ny, int nz)
    : nx_(nx), ny_(ny), nz_(nz),
      mat_(static_cast<size_t>(nx) * ny * nz, Material::Empty),
      phase_(static_cast<size_t>(nx) * ny * nz, 0.0) {}

// Conta os voxels de qualquer material diferente de Empty (o "volume" do corpo em voxels).
int VoxelGrid::countFilled() const {
    return static_cast<int>(std::count_if(mat_.begin(), mat_.end(),
                                          [](Material m) { return m != Material::Empty; }));
}

// Conta os voxels de UM material (usado para a fração de músculo/osso/mole do corpo).
int VoxelGrid::count(Material m) const {
    return static_cast<int>(std::count(mat_.begin(), mat_.end(), m));
}

// Rotulagem de componentes conexas por busca em profundidade (DFS) com pilha explícita,
// vizinhança de FACE (6 vizinhos). Fica só a maior componente; o desempate é a primeira
// achada na varredura em índice crescente. Complexidade O(N³) no tamanho da grade.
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

// Acha a menor camada y ocupada e desce o corpo todo até ela virar y = 0. Preserva materiais
// e fases; a criatura nasce apoiada no chão (PROJETO_TECNICO §5).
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

// Simetria bilateral: para cada voxel ocupado, olha o espelho dele pelo centro da caixa envolvente
// (em x e em z, separadamente) e conta quantos têm o MESMO material; devolve o melhor dos dois
// eixos ÷ total de voxels. Só índices inteiros: sem erro de arredondamento.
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

// Igualdade exata entre duas criaturas: tamanho, material de cada voxel e, SÓ nos músculos, a fase
// (o double inteiro, sem tolerância). Fase de osso/mole não age na física e por isso não conta.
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

// Hash FNV-1a (Fowler–Noll–Vo, 64 bits) da silhueta: o tamanho da grade e um byte 0/1 por célula
// (vazia ou não). Dois corpos com a mesma forma e materiais diferentes colidem de propósito.
uint64_t VoxelGrid::silhouetteHash() const {
    uint64_t h = 14695981039346656037ULL;
    fnvWord(h, static_cast<uint64_t>(nx_)); fnvWord(h, static_cast<uint64_t>(ny_)); fnvWord(h, static_cast<uint64_t>(nz_));
    for (size_t i = 0; i < mat_.size(); ++i) fnvByte(h, mat_[i] == Material::Empty ? 0 : 1);
    return h;
}

// Hash FNV-1a do corpo completo: tamanho, material de cada célula e, nos músculos, os 64 bits exatos
// da fase (std::memcpy para evitar comportamento indefinido na reinterpretação do double).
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

// Giro de 90° em torno de y: (x, y, z) → (z, y, nx−1−x), na grade nz × ny × nx. Só reordena células;
// materiais e fases passam intactos.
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

// Compara só a OCUPAÇÃO (vazio × cheio) célula a célula e divide pelo total de células da grade.
// Grades de tamanhos diferentes (ou vazias) devolvem 1,0 ("totalmente diferentes").
double VoxelGrid::occupancyChangedFraction(const VoxelGrid& a, const VoxelGrid& b) {
    if (a.nx_ != b.nx_ || a.ny_ != b.ny_ || a.nz_ != b.nz_ || a.mat_.empty()) return 1.0;
    int diff = 0;
    for (size_t i = 0; i < a.mat_.size(); ++i)
        if ((a.mat_[i] == Material::Empty) != (b.mat_[i] == Material::Empty)) ++diff;
    return static_cast<double>(diff) / static_cast<double>(a.mat_.size());
}

}  // namespace genese
