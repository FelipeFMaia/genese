// =============================================================================
// presets.hpp — Criaturas desenhadas À MÃO (sem evolução)
// -----------------------------------------------------------------------------
// Servem para validar a física antes do algoritmo evolutivo existir: se uma
// lagarta bem projetada não anda, o problema está no simulador, não no AG.
// Também viram a linha de base dos experimentos ("o AG supera um engenheiro?").
//
//   lagarta    : corpo comprido (músculo embaixo, mole em cima) com uma ONDA de fase que viaja
//                de trás para a frente (peristalse, como uma minhoca).
//   quadrupede : tronco com borda rígida sobre 4 pernas de músculo, em GALOPE:
//                as patas de trás adiantadas 90° em relação às da frente.
//   bloco      : cubo 4×4×4 de músculo com fase única. Só "respira" e NÃO deve
//                sair do lugar: é o teste de controle (fitness ≈ 0).
// =============================================================================
#pragma once

#include <string>
#include <vector>

#include "../math/detmath.hpp"
#include "voxel_grid.hpp"

namespace genese::presets {

/// Lagarta: 10 de comprimento (x), 2 de altura (y), 3 de largura (z).
/// A fase cai ao longo de x: φ(x) = -2π·x/λ, com comprimento de onda λ = 10 voxels.
/// Uma onda de contração que viaja ao longo do corpo empurra o animal contra o
/// chão por atrito, como a peristalse de uma minhoca.
inline VoxelGrid lagarta() {
    VoxelGrid g(10, 2, 3);
    for (int z = 0; z < 3; ++z)
        for (int y = 0; y < 2; ++y)
            for (int x = 0; x < 10; ++x) {
                const double phase = -det::TWO_PI * x / 10.0;
                // Camada de cima mole e camada de baixo de músculo: a assimetria
                // faz o corpo "dobrar", e não só inchar.
                g.set(x, y, z, y == 0 ? Material::Muscle : Material::Soft, phase);
            }
    return g;
}

/// Quadrúpede: tronco 6×1×4 (borda rígida, miolo mole) sobre 4 pernas 1×2×1 de
/// músculo, em GALOPE: esquerda e direita juntas, e as patas de trás adiantadas
/// 90° em relação às da frente.
///
/// Lição aprendida (fica registrada): a primeira versão era um TROTE (pares
/// diagonais em contrafase). Esse corpo tem simetria de rotação de 180°, e por
/// simetria o deslocamento líquido tem de ser ZERO (ele teria de ser igual ao
/// próprio oposto). Com o solver de Jacobi, simétrico, ele de fato não sai do
/// lugar. A versão antiga com Gauss-Seidel "andava" 0,76 m só por viés numérico.
/// Para andar, a marcha precisa QUEBRAR a simetria frente/trás.
inline VoxelGrid quadrupede() {
    VoxelGrid g(6, 3, 4);
    for (int z = 0; z < 4; ++z)
        for (int x = 0; x < 6; ++x) {
            const bool borda = (x == 0 || x == 5 || z == 0 || z == 3);
            g.set(x, 2, z, borda ? Material::Rigid : Material::Soft);
        }
    const int pernaX[2] = {0, 5}, pernaZ[2] = {0, 3};
    for (int x : pernaX)
        for (int z : pernaZ)
            for (int y = 0; y < 2; ++y) {
                const double faseBase = (x == 5) ? 0.0 : det::HALF_PI;  // frente (x=5) e trás (x=0)
                // Onda descendo pela perna (de cima para baixo): o pé empurra depois do joelho.
                g.set(x, y, z, Material::Muscle, faseBase - 0.6 * y);
            }
    return g;
}

/// Bloco de controle: cubo de músculo, todos na mesma fase. Simétrico → não deve andar.
inline VoxelGrid bloco() {
    VoxelGrid g(4, 4, 4);
    for (int z = 0; z < 4; ++z)
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x) g.set(x, y, z, Material::Muscle, 0.0);
    return g;
}

/// Lista de nomes disponíveis (usada pelos programas de linha de comando).
inline std::vector<std::string> names() { return {"lagarta", "quadrupede", "bloco"}; }

/// Busca um preset pelo nome; devolve uma grade vazia (0×0×0) se o nome não existir.
inline VoxelGrid byName(const std::string& n) {
    if (n == "lagarta") return lagarta();
    if (n == "quadrupede") return quadrupede();
    if (n == "bloco") return bloco();
    return VoxelGrid();
}

}  // namespace genese::presets
