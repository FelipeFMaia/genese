// =============================================================================
// neat.hpp — Algoritmo evolutivo (modo "Campeão"): NEAT + operadores da disciplina
// -----------------------------------------------------------------------------
// Ciclo de uma geração:
//   1. AVALIAÇÃO   cada genoma vira corpo (expressBody) e é simulado; nota = distância.
//   2. OPERADORES  (opcionais, para o experimento E2), aplicados aos piores:
//        • Predação por Síntese (Crocomo & Simões): o pior indivíduo é trocado
//          por um "consenso" da população (cada gene = o valor mais comum);
//        • Predação Randômica: o 2º pior é trocado por um genoma aleatório;
//        • Genocídio: após muitas gerações sem progresso, só os melhores ficam;
//        • Mutação variável: a taxa de mutação sobe quando a evolução estagna.
//   3. ESPECIAÇÃO  genomas parecidos (distância NEAT) formam espécies; cada um
//                  compete principalmente dentro da sua espécie (fitness
//                  compartilhado), o que protege inovações recém-surgidas.
//   4. REPRODUÇÃO  cada espécie gera filhos em proporção ao seu desempenho médio;
//                  o melhor de cada espécie passa intacto (elitismo); os pais saem
//                  de torneios entre os melhores da espécie; o filho vem de
//                  cruzamento NEAT e/ou mutação.
// =============================================================================
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "../eval/evaluate.hpp"
#include "../genome/cppn.hpp"

namespace genese {

/// Controle de nível 1 de um genoma: ritmo (sempre do genoma) e força (do genoma,
/// se ele a evolui; senão, o valor fixo da simulação).
inline OpenLoopController controllerFor(const Genome& g, const SimParams& sim) {
    OpenLoopController c = defaultController(sim);
    c.frequency = g.frequency;
    if (g.amplitude >= 0.0) c.amplitude = g.amplitude;
    return c;
}

struct EvoConfig {
    // ----- Tamanho -----
    int populationSize = 120;
    int generations = 60;
    uint64_t seed = 1;
    int threads = 4;

    // ----- Problema -----
    BodySpec body;               ///< resolução da grade etc.
    SimParams sim;
    WorldParams world;
    double evalDuration = 6.0;   ///< segundos simulados por avaliação (inclui assentamento)

    // ----- NEAT -----
    MutationRates mutation;
    int initialExtraNodesMax = 3;     ///< nós ocultos aleatórios iniciais (0..max)
    bool evolveAmplitude = false;     ///< força do músculo vira gene (senão: sim.muscleAmplitude fixo)
    int targetSpecies = 8;
    double compatThreshold = 1.0;     ///< ajustado automaticamente para manter ~targetSpecies
    double survivalFraction = 0.4;    ///< só os 40% melhores de cada espécie se reproduzem
    double crossoverProb = 0.7;
    int tournamentSize = 3;
    int speciesStagnation = 15;       ///< espécie sem melhora por tanto tempo é extinta (menos as 2 melhores)

    // ----- Operadores da disciplina (ligáveis para o experimento E2) -----
    bool variableMutation = true;
    int varMutPatience = 4;           ///< gerações sem melhora antes de aumentar a taxa
    double varMutFactor = 1.5;
    double varMutMax = 4.0;
    bool predationSynthesis = true;
    bool predationRandom = true;
    bool genocide = true;
    int genocidePatience = 20;        ///< gerações sem melhora global antes do genocídio
    int genocideKeep = 5;
};

struct Individual {
    Genome genome;
    double fitness = 0.0;
    bool valid = false;
    std::string reason;          ///< motivo de invalidez (corpo vazio, sem músculo, trapaça...)
    int voxels = 0, muscles = 0;
    int species = -1;
    int id = 0;
    std::string origin;          ///< "aleatório", "elite", "cruzamento", "mutação", "síntese", "predação", "genocídio"
    bool evaluated = false;      ///< elites mantêm a nota e não são simulados de novo
    EvalResult metrics;          ///< ficha completa (retidão, tempo no ar, energia...) da última avaliação
    double symmetry = 0.0;       ///< índice de simetria bilateral do corpo [0, 1]
};

/// Estatísticas de uma geração (uma linha do log CSV).
struct GenerationStats {
    int generation;
    double best, mean, median;
    int species, bestVoxels, bestMuscles, bestHidden, bestConns;
    double mutationScale, compatThreshold;
    long long evaluations;       ///< total acumulado de simulações
    double seconds;              ///< tempo acumulado
    std::string event;           ///< "genocídio", etc.
};

class Evolution {
public:
    explicit Evolution(const EvoConfig& cfg);

    /// Roda todas as gerações. `onGeneration` é chamado ao fim de cada uma.
    void run(const std::function<void(const GenerationStats&, const Evolution&)>& onGeneration);

    const std::vector<Individual>& population() const { return pop_; }
    const Individual& best() const;           ///< melhor da geração atual
    const Individual& bestEver() const { return bestEver_; }
    const EvoConfig& config() const { return cfg_; }

    /// Avalia um genoma isoladamente (também usada pelos programas de replay).
    static void evaluateOne(Individual& ind, const EvoConfig& cfg);

private:
    void evaluateAll(std::vector<Individual*>& todo);
    void applyOperators(GenerationStats& st);
    void speciate();
    void reproduce();
    Genome synthesize() const;                 ///< Predação por Síntese: genoma "consenso"
    Individual makeRandom();

    EvoConfig cfg_;
    Rng rng_;
    InnovationTracker tracker_;
    std::vector<Individual> pop_;
    struct Species { int id; Genome representative; double bestFitness; int lastImproved; std::vector<int> members; };
    std::vector<Species> species_;
    int nextSpeciesId_ = 0, nextId_ = 0, generation_ = 0;
    double mutationScale_ = 1.0;
    double bestSoFar_ = -1.0;
    int lastGlobalImprovement_ = 0;
    long long evaluations_ = 0;
    Individual bestEver_;
};

}  // namespace genese
