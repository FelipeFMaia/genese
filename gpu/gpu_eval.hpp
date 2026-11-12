// =============================================================================
// gpu_eval.hpp — Avaliação de criaturas NA GPU, para a evolução (interface)
// -----------------------------------------------------------------------------
// Interface em C++ puro (sem CUDA): os programas que usam a GPU (genese-evolve-gpu,
// genese-zoo-gpu) incluem só isto; a implementação fica em gpu_eval.cu.
//
// O que faz: recebe os indivíduos ainda sem nota, monta o corpo de cada um na CPU
// (CPPN → voxels → topologia) e simula TODOS de uma vez na GPU, em float, com a
// formulação "cada ponto calcula a sua força" e coordenadas locais (gpu/physics_gpu.cuh).
// A nota é a mesma de evaluate.cpp: distância horizontal do centro de massa entre o
// fim do assentamento e o fim da avaliação, com os mesmos detectores de trapaça.
//
// Diferenças em relação à CPU (medidas em docs/NOITE_2026-11-05.md):
//   • float em vez de double: a distância difere tipicamente < 0,5% (até ~4% nas
//     criaturas mais sensíveis); os replays do visualizador continuam saindo da CPU;
//   • terreno com obstáculos (perfil de altura H(x)): suportado, com a mesma lógica de contato
//     da CPU (physics_gpu.cuh, groundContact); em float a folga da parede é 10 µm (CPU: 0,1 µm);
//   • métricas de comportamento: caminho, retidão, pés no chão e tempo no ar SÃO
//     calculados (mesmas regras de evaluate.cpp); rotação, "capotado" e trabalho
//     muscular NÃO (ficam 0). Validação em gpu/check_eval.cpp.
//
// Resiliência: se qualquer chamada CUDA falhar (driver reiniciado, memória...),
// evaluateIndividuals devolve false sem ter avaliado nada, e quem chamou usa a CPU.
// =============================================================================
#pragma once
#include <string>
#include <vector>

#include "evo/neat.hpp"

namespace genese::gpu {

/// true se há uma GPU CUDA utilizável; `info` recebe o nome e a memória.
bool available(std::string* info = nullptr);

/// Avalia na GPU os indivíduos de `todo` (preenche fitness, valid, reason, voxels,
/// muscles, symmetry, evaluated e as métricas básicas). Devolve false se a GPU falhou
/// (nesse caso, nenhum indivíduo foi marcado como avaliado).
///
/// Terreno: por padrão todos usam `cfg.world.terrain` (nullptr = chão plano y = 0). Para um
/// terreno POR INDIVÍDUO (ex.: uma pista sorteada por avaliação, protocolo de Pigozzi 2022),
/// use evaluateIndividualsOnTracks, com `terrains` do mesmo tamanho de `todo` (terrains[k] = pista do indivíduo k, ou
/// nullptr para chão plano); ponteiros iguais compartilham o mesmo perfil na GPU. Os
/// terrenos precisam continuar vivos durante a chamada. Com terreno, a nota é max(0, Δx) e
/// há maxComX e obstaclesPassed, como em Evaluation::finish.
bool evaluateIndividuals(std::vector<Individual*>& todo, const EvoConfig& cfg);
bool evaluateIndividualsOnTracks(std::vector<Individual*>& todo, const EvoConfig& cfg,
                                 const std::vector<const Terrain*>& terrains);

}  // namespace genese::gpu
