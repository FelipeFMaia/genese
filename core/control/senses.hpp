// =============================================================================
// senses.hpp — Os dados ESTÁTICOS do corpo para os sentidos, e as reduções de ordem fixa (lado da CPU)
// -----------------------------------------------------------------------------
// Para o cérebro "sentir" o corpo (docs/PLANO_SENTIDOS_2026-11-27.md §3.2 e §3.3), cada criatura precisa de
// algumas tabelas calculadas UMA vez, no repouso, a partir da topologia (SoftBody::Topology):
//   • os 8 cantos de cada voxel e os 6 vizinhos de FACE (+x, −x, +y, −y, +z, −z; −1 = sem vizinho): é por eles
//     que as mensagens trafegam (Pigozzi et al. 2022, §4.1.1: cada voxel recebe um valor de CADA vizinho, e não a média);
//   • a identidade de cada voxel: posição de repouso na grade em [−1, 1] e o tecido (mole, osso, músculo)
//     (Pigozzi codifica a posição do voxel "to let the voxels know where they are in the body");
//   • os pesos α_i e β_i do AJUSTE AFIM DE CASAMENTO DE FORMA (Müller et al. 2005, "Meshless deformations
//     based on shape matching"): se o corpo se deforma como x_i − c ≈ F·(X_i − C), então
//         F = A·M⁻¹,  A = Σ m_i (x_i − c)(X_i − C)ᵀ,  M = Σ m_i (X_i − C)(X_i − C)ᵀ  (só o repouso),
//     e as colunas de F saem como somas ponderadas das posições:
//         h = F·eₓ = Σ α_i x_i,  α_i = m_i (X_i − C)·(M⁻¹ eₓ)     (o eixo x do corpo deformado: a "frente")
//         u = F·e_y = Σ β_i x_i,  β_i = m_i (X_i − C)·(M⁻¹ e_y)   (o eixo "de cima" do corpo)
//     Como Σ α_i = Σ β_i = 0, não é preciso subtrair o centro de massa. Para deformação afim é exato; custa duas
//     somas ponderadas por decisão, sem decomposição polar nem iteração, e dá o MESMO resultado na CPU e na GPU
//     se a ordem da soma for a mesma (reduceFixed, abaixo).
// Os α, β e M⁻¹ são calculados aqui em double, uma vez, no hospedeiro: a CPU e a GPU usam os mesmos números.
// =============================================================================
#pragma once

#include <vector>

#include "../physics/soft_body.hpp"
#include "../physics/terrain.hpp"
#include "brain_math.hpp"

namespace genese {

/// Altura do terreno em x (nullptr = chão plano, H ≡ 0): o functor que o código compartilhado (brain_math.hpp) chama.
struct TerrainHeight {
    const Terrain* t = nullptr;
    double operator()(double x) const { return t ? t->heightAt(x) : 0.0; }
};

/// Tabelas por criatura, calculadas no repouso (ver o cabeçalho). Imutáveis durante a simulação.
struct BrainStatic {
    int nv = 0, np = 0, nm = 0;       ///< voxels, pontos e músculos
    std::vector<int> corners;         ///< 8 por voxel: índices (locais) dos pontos; bit0 = +x, bit1 = +y, bit2 = +z
    std::vector<int> neigh;           ///< 6 por voxel: vizinho de face (−1 = nenhum), na ordem +x, −x, +y, −y, +z, −z
    std::vector<double> volRest0;     ///< volume de repouso de cada voxel
    std::vector<double> phase;        ///< fase de cada voxel (a da CPPN; o relógio do voxel)
    std::vector<double> ident;        ///< 6 por voxel: X, Y, Z em [−1, 1] e o tecido (mole, osso, músculo) em one-hot
    std::vector<int> muscleRef;       ///< índice do músculo do voxel, ou −1
    std::vector<double> mass, alpha, beta;  ///< por ponto
    double totalMass = 0.0;

    /// Calcula as tabelas a partir da topologia exportada de um corpo EM REPOUSO (recém-construído, antes de qualquer passo).
    static BrainStatic build(const SoftBody::Topology& t);
};

/// As 12 reduções de ordem fixa (Σ m·x, Σ m·v, Σ α·x, Σ β·x; ver brain_math.hpp): 256 faixas parciais (o ponto i vai para a faixa
/// i mod 256, em ordem crescente) e uma árvore binária fixa. `x` e `v` em coordenadas globais. `partial` é a área de trabalho
/// (kBrainLanes · 12 doubles). É exatamente o que um bloco de 256 threads faz na GPU.
void reduceFixed(const BrainStatic& st, const Vec3* x, const Vec3* v, double* red12, std::vector<double>& partial);

}  // namespace genese
