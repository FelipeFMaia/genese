// =============================================================================
// creature.hpp — A FÁBRICA ÚNICA de criaturas: genoma → corpo + controle + cérebro
// -----------------------------------------------------------------------------
// Regra do projeto (lição do `centerFalloff`, que ficou fora do genoma e fez um avaliador desenhar outro corpo):
// TODO avaliador (evolução, GPU, gpu-check, gpu-proto, análise do terreno, site/WASM, replays) monta a criatura por
// aqui. Assim ninguém esquece o cérebro e simula um bicho com cérebro como se fosse cego.
//
//     genoma ──expressBody──▶ grade ──SoftBody──▶ corpo        (+ OpenLoopController: ritmo, força)
//                                       └──(se Genome::hasBrain)──▶ BrainRuntime (controle de nível 2)
//
// Um avaliador que NÃO sabe usar o cérebro (zoológico, inspect, reeval, trackcal, ...) passa por `controllerFor`
// (core/evo/neat.hpp), que ENCERRA o programa com uma mensagem se o genoma tiver cérebro: erro explícito, nunca
// avaliar cego em silêncio.
// =============================================================================
#pragma once

#include <cstdio>
#include <cstdlib>
#include <memory>

#include "../control/brain.hpp"
#include "../genome/cppn.hpp"
#include "../physics/soft_body.hpp"
#include "evaluate.hpp"

namespace genese {

/// Controle de nível 1 de um genoma (ritmo do genoma; força do genoma, se ele a tem, senão a fixa da simulação).
/// NÃO verifica o cérebro: é para quem trata o cérebro à parte (a fábrica e o avaliador da GPU).
inline OpenLoopController controllerOfGenome(const Genome& g, const SimParams& sim) {
    OpenLoopController c = defaultController(sim);
    c.frequency = g.frequency;
    if (g.amplitude >= 0.0) c.amplitude = g.amplitude;
    return c;
}

/// Encerra o programa (código 3) se o genoma tem cérebro: para os avaliadores que não o suportam.
inline void requireNoBrain(const Genome& g, const char* who) {
    if (g.hasBrain()) {
        std::fprintf(stderr, "ERRO: %s não suporta genomas com CÉREBRO (controle de nível 2): avaliar este genoma como cego seria "
                             "avaliar OUTRO bicho. Use um programa que passe por makeCreature (core/eval/creature.hpp).\n", who);
        std::exit(3);
    }
}

/// Uma criatura pronta para simular. `brain` é nulo para o bicho cego.
struct Creature {
    VoxelGrid grid;
    OpenLoopController ctrl;
    std::unique_ptr<SoftBody> body;
    std::unique_ptr<BrainRuntime> brain;
};

/// Monta a criatura a partir de um genoma e da grade JÁ expressa (o corpo não pode ser vazio). `frequencyFactor` multiplica a
/// frequência do ritmo (perturbações da nota robusta; 1,0 = exata): o relógio do cérebro usa a mesma frequência do corpo.
inline Creature makeCreature(const Genome& g, const VoxelGrid& grid, const SimParams& sim, double frequencyFactor = 1.0) {
    Creature c;
    c.grid = grid;
    c.ctrl = controllerOfGenome(g, sim);
    if (frequencyFactor != 1.0) c.ctrl.frequency *= frequencyFactor;
    c.body = std::make_unique<SoftBody>(c.grid, sim, c.ctrl);
    if (g.hasBrain())
        c.brain = std::make_unique<BrainRuntime>(g.brainSpec, g.brain, BrainStatic::build(c.body->exportTopology()), c.ctrl.frequency);
    return c;
}

// Atalho: expressa o corpo do genoma (expressBody) e monta a criatura. Quem já tem a grade usa a versão acima.
inline Creature makeCreature(const Genome& g, const BodySpec& spec, const SimParams& sim, double frequencyFactor = 1.0) {
    return makeCreature(g, expressBody(g, spec), sim, frequencyFactor);
}

/// Simula a criatura (com o cérebro, se tiver) e devolve a avaliação.
inline EvalResult evaluateCreature(Creature& c, const SimParams& sim, const WorldParams& world, double duration,
                                   Recorder* rec = nullptr) {
    return evaluate(*c.body, sim, world, duration, rec, c.brain.get());
}

}  // namespace genese
