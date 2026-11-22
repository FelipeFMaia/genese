// =============================================================================
// voxel_grid.hpp — A "planta baixa" de uma criatura: uma grade 3D de materiais
// -----------------------------------------------------------------------------
// Cada criatura é descrita por uma grade nx × ny × nz de voxels (cubinhos).
// Cada voxel tem:
//   - um MATERIAL (vazio, mole, rígido ou músculo);
//   - uma FASE em radianos, usada só pelos músculos: é o "momento" do ciclo
//     em que o músculo incha. Músculos com fases diferentes contraem em tempos
//     diferentes, e é isso que gera locomoção.
//
// Quem preenche a grade:
//   - na fase 1: criaturas desenhadas à mão (presets.hpp);
//   - a partir da fase 2: a CPPN (o genoma), avaliada em cada posição.
//
// Índice linear: i = x + nx·(y + ny·z). O eixo y é "para cima" (y = 0 toca o chão).
// =============================================================================
#pragma once

#include <cstdint>
#include <vector>

namespace genese {

/// Materiais possíveis de um voxel. Os valores numéricos aparecem nos arquivos JSON.
enum class Material : uint8_t {
    Empty = 0,   ///< sem célula
    Soft = 1,    ///< tecido mole: deforma fácil, como gelatina
    Rigid = 2,   ///< tecido rígido: estrutura, como um osso
    Muscle = 3,  ///< músculo: incha e encolhe ritmicamente
};

class VoxelGrid {
public:
    VoxelGrid() = default;
    VoxelGrid(int nx, int ny, int nz);

    int nx() const { return nx_; }
    int ny() const { return ny_; }
    int nz() const { return nz_; }
    int size() const { return nx_ * ny_ * nz_; }

    /// Índice linear do voxel (x, y, z). Não verifica limites (use inside()).
    int index(int x, int y, int z) const { return x + nx_ * (y + ny_ * z); }
    bool inside(int x, int y, int z) const {
        return x >= 0 && y >= 0 && z >= 0 && x < nx_ && y < ny_ && z < nz_;
    }

    Material material(int x, int y, int z) const { return mat_[index(x, y, z)]; }
    double phase(int x, int y, int z) const { return phase_[index(x, y, z)]; }
    Material materialAt(int i) const { return mat_[i]; }
    double phaseAt(int i) const { return phase_[i]; }

    void set(int x, int y, int z, Material m, double phase = 0.0) {
        const int i = index(x, y, z);
        mat_[i] = m;
        phase_[i] = phase;
    }

    /// true se o voxel existe (qualquer material diferente de Empty).
    bool filled(int x, int y, int z) const {
        return inside(x, y, z) && mat_[index(x, y, z)] != Material::Empty;
    }

    /// Número de voxels preenchidos.
    int countFilled() const;
    /// Número de voxels de um material específico.
    int count(Material m) const;

    /// Remove tudo que não pertence à maior componente conexa. Dois voxels são
    /// conexos se compartilham uma FACE (vizinhança-6). Pedaços soltos não
    /// fariam sentido físico (flutuariam separados do corpo). Devolve quantos
    /// voxels foram removidos. Em caso de empate, vence a componente encontrada
    /// primeiro na varredura (x, depois y, depois z): determinístico.
    int keepLargestComponent();

    /// Desloca o conteúdo para baixo até que a camada y = 0 tenha ao menos um voxel
    /// (a criatura começa apoiada no chão, não flutuando).
    void dropToFloor();

    /// Índice de SIMETRIA BILATERAL em [0, 1]: fração dos voxels cujo espelho existe
    /// com o mesmo material, no melhor dos dois planos verticais (espelho em x ou
    /// em z, pelo centro da caixa envolvente). 1 = perfeitamente simétrico, como a
    /// maioria dos animais. Usado para ver se a simetria SURGE sozinha na evolução.
    double bilateralSymmetry() const;

    /// true se as duas grades descrevem a MESMA criatura: mesmo tamanho, mesmo material
    /// em cada voxel e mesma fase em cada músculo (a fase de voxels não musculares não
    /// tem efeito e é ignorada). Usado para descartar filhos que são clones do pai.
    bool sameAs(const VoxelGrid& o) const;

    /// Hash de 64 bits (FNV-1a) da SILHUETA: só a ocupação (célula vazia ou não) e o
    /// tamanho da grade. Dois corpos com a mesma forma e materiais diferentes têm a mesma
    /// silhueta. Serve para contar "inovações de forma" nas rodadas (ver lineage.csv).
    uint64_t silhouetteHash() const;
    /// Hash de 64 bits (FNV-1a) do corpo COMPLETO: ocupação, material de cada voxel e,
    /// nos músculos, a fase (os bits exatos do double; a fase de voxels não musculares
    /// não tem efeito e é ignorada, como em sameAs). Mesmo corpo ⇔ mesmo hash.
    uint64_t bodyHash() const;
    /// A mesma criatura GIRADA 90° em torno do eixo vertical (y): o voxel (x, y, z) vai para
    /// (z, y, nx−1−x), e a grade resultante é nz × ny × nx. Quatro giros voltam ao original.
    /// Materiais e fases não mudam: só a direção em que o bicho "anda" em relação ao mundo.
    /// Usada para alinhar um corpo com o eixo +x da pista (calibração dos obstáculos).
    VoxelGrid rotatedY90() const;
    /// Fração das células da grade cuja OCUPAÇÃO difere entre as duas grades (vazia ×
    /// cheia; a troca de material não conta). Denominador = células da grade (N³), e não
    /// as ocupadas. Grades de tamanhos diferentes: 1,0. Usada no limiar da proteção do
    /// estreante do AFPO (`--protect-threshold`).
    static double occupancyChangedFraction(const VoxelGrid& a, const VoxelGrid& b);

private:
    int nx_ = 0, ny_ = 0, nz_ = 0;
    std::vector<Material> mat_;
    std::vector<double> phase_;
};

}  // namespace genese
