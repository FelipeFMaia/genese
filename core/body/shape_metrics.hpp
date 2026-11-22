// =============================================================================
// shape_metrics.hpp — Medidas de FORMA do corpo (sem física)
// -----------------------------------------------------------------------------
// Medidas da régua S3 do experimento E2 (docs/AUDITORIA_E2_2026-11-12.md, §5.2). Todas
// olham só a ocupação da grade de voxels (qual célula é vazia ou não), nunca o material
// nem a simulação, e são calculadas em ARITMÉTICA INTEIRA EXATA: o resultado é o mesmo
// em qualquer máquina, compilador ou no WASM (não há libm, nem ponto flutuante, até a
// última divisão, que é uma única operação IEEE).
//
//   • RAMIFICAÇÃO = 1 − V ÷ V_casco, com V o volume do corpo (nº de voxels, cada um 1 × 1 × 1)
//     e V_casco o volume do CASCO CONVEXO do corpo (o menor corpo convexo que o contém,
//     como um elástico esticado em volta dele). Um corpo convexo (bloco, cunha, lagarta
//     reta) dá 0; quanto mais reentrâncias, vãos e apêndices (pernas, braços), mais perto de
//     1. Definição de Corucci et al. 2017 [NÃO VERIFICADO no texto original; a fórmula usada
//     aqui é a pedida na régua do E2].
//   • ALTURA ÷ COMPRIMENTO = extensão vertical (eixo y) da caixa envolvente do corpo ÷ a maior
//     das extensões horizontais (x ou z). Menor que 1 = corpo "deitado"; maior que 1 = "em pé".
//   • "Pés no chão" NÃO está aqui: vem da simulação (EvalResult::feet), pois depende do
//     movimento.
// =============================================================================
#pragma once

#include "voxel_grid.hpp"

namespace genese::shape {

/// 6 × o volume do casco convexo do corpo, em unidades de voxel³ (um INTEIRO exato: o volume
/// de um poliedro de vértices inteiros é múltiplo de 1/6). 0 para grade sem voxels.
/// O casco é o dos CANTOS de todos os voxels ocupados (a união de cubos unitários).
long long convexHullVolume6(const VoxelGrid& g);

/// Ramificação = 1 − V ÷ V_casco, em [0, 1). 0 para grade vazia. Ver o bloco do topo.
double branching(const VoxelGrid& g);

/// Altura ÷ comprimento (ver o bloco do topo). 0 para grade vazia.
double heightOverLength(const VoxelGrid& g);

/// Todas as medidas de forma de uma vez (ficha usada pelas ferramentas de análise).
struct ShapeStats {
    int voxels = 0;                 ///< nº de voxels ocupados (= volume do corpo em voxel³)
    int extentX = 0, extentY = 0, extentZ = 0;  ///< lados da caixa envolvente [voxels]
    long long hull6 = 0;            ///< 6 × volume do casco convexo [voxel³]
    double branching = 0.0;         ///< 1 − V ÷ V_casco
    double heightOverLength = 0.0;  ///< extentY ÷ max(extentX, extentZ)
};
ShapeStats measure(const VoxelGrid& g);

}  // namespace genese::shape
