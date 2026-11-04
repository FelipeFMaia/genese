// =============================================================================
// neat.cpp — Implementação do algoritmo evolutivo (ver neat.hpp)
// =============================================================================
#include "neat.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <map>
#include <numeric>
#include <thread>

namespace genese {

// -----------------------------------------------------------------------------
// Avaliação
// -----------------------------------------------------------------------------
void Evolution::evaluateOne(Individual& ind, const EvoConfig& cfg) {
    const VoxelGrid grid = expressBody(ind.genome, cfg.body);
    ind.voxels = grid.countFilled();
    ind.muscles = grid.count(Material::Muscle);
    ind.symmetry = grid.bilateralSymmetry();
    ind.evaluated = true;
    if (ind.voxels == 0) { ind.valid = false; ind.fitness = 0.0; ind.reason = "corpo inviável"; return; }
    if (ind.muscles == 0) { ind.valid = false; ind.fitness = 0.0; ind.reason = "sem músculo"; return; }
    const EvalResult r = evaluate(grid, controllerFor(ind.genome, cfg.sim), cfg.sim, cfg.world, cfg.evalDuration);
    ind.valid = r.valid;
    ind.reason = r.reason;
    ind.fitness = r.valid ? r.fitness : 0.0;
    ind.metrics = r;
}

void Evolution::evaluateAll(std::vector<Individual*>& todo) {
    // Uma simulação por thread, sem estado compartilhado: o resultado não
    // depende do número de threads nem da ordem (determinístico).
    std::atomic<size_t> next{0};
    const int nt = std::max(1, std::min<int>(cfg_.threads, static_cast<int>(todo.size())));
    std::vector<std::thread> pool;
    for (int t = 0; t < nt; ++t)
        pool.emplace_back([&]() {
            for (size_t i = next++; i < todo.size(); i = next++) evaluateOne(*todo[i], cfg_);
        });
    for (auto& th : pool) th.join();
    evaluations_ += static_cast<long long>(todo.size());
}

// -----------------------------------------------------------------------------
// Construção
// -----------------------------------------------------------------------------
Evolution::Evolution(const EvoConfig& cfg) : cfg_(cfg), rng_(cfg.seed, 7u) {}

Individual Evolution::makeRandom() {
    Individual ind;
    ind.genome = Genome::random(rng_, tracker_, static_cast<int>(rng_.below(cfg_.initialExtraNodesMax + 1)),
                                cfg_.evolveAmplitude);
    ind.id = nextId_++;
    ind.origin = "aleatório";
    return ind;
}

const Individual& Evolution::best() const {
    return *std::max_element(pop_.begin(), pop_.end(),
                             [](const Individual& a, const Individual& b) { return a.fitness < b.fitness; });
}

// -----------------------------------------------------------------------------
// Predação por Síntese (Crocomo & Simões)
// No artigo, o cromossomo é binário e cada locus do pior indivíduo recebe "o
// resultado mais comum encontrado nos outros cromossomos" (votação por maioria).
// Adaptação para genomas NEAT (topologia variável):
//   • um gene de conexão (identificado pelo nº de inovação) entra no consenso
//     se está presente em MAIS DA METADE da população;
//   • peso = MEDIANA dos pesos desse gene (o "valor típico", robusto a extremos);
//   • habilitado = voto da maioria;
//   • ativação de cada nó oculto = a mais comum; frequência = mediana.
// Os genes entram do mais frequente para o menos frequente, e qualquer gene que
// criaria ciclo é pulado (a rede precisa continuar acíclica).
// -----------------------------------------------------------------------------
Genome Evolution::synthesize() const {
    struct Tally { int in = 0, out = 0, count = 0, enabledVotes = 0; std::vector<double> weights; };
    std::map<int, Tally> genes;                              // inovação → contagem
    std::map<int, std::map<int, int>> actVotes;              // nó → (ativação → votos)
    std::vector<double> freqs;
    for (const Individual& ind : pop_) {
        for (const ConnGene& c : ind.genome.conns) {
            Tally& t = genes[c.innov];
            t.in = c.in; t.out = c.out; ++t.count;
            t.enabledVotes += c.enabled ? 1 : 0;
            t.weights.push_back(c.weight);
        }
        for (const NodeGene& n : ind.genome.nodes)
            if (n.type == NodeType::Hidden) ++actVotes[n.id][static_cast<int>(n.act)];
        freqs.push_back(ind.genome.frequency);
    }
    auto median = [](std::vector<double> v) {
        std::sort(v.begin(), v.end());
        const size_t n = v.size();
        return n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
    };

    Genome g;
    for (int i = 0; i < kNumInputs; ++i) g.nodes.push_back({i, NodeType::Input, Activation::Identity});
    for (int o = 0; o < kNumOutputs; ++o) g.nodes.push_back({kNumInputs + o, NodeType::Output, Activation::Identity});
    g.frequency = median(freqs);

    // Genes da maioria, do mais frequente ao menos frequente (empate: inovação menor primeiro).
    std::vector<std::pair<int, int>> order;  // (−contagem, inovação)
    const int half = static_cast<int>(pop_.size()) / 2;
    for (auto& [innov, t] : genes)
        if (t.count > half) order.push_back({-t.count, innov});
    std::sort(order.begin(), order.end());

    auto ensureNode = [&](int id) {
        if (g.node(id)) return;
        int bestAct = 0, bestVotes = -1;
        for (auto [act, votes] : actVotes[id])
            if (votes > bestVotes) { bestVotes = votes; bestAct = act; }
        NodeGene n{id, NodeType::Hidden, static_cast<Activation>(bestAct)};
        g.nodes.insert(std::upper_bound(g.nodes.begin(), g.nodes.end(), id,
                                        [](int v, const NodeGene& x) { return v < x.id; }),
                       n);
    };
    for (auto [negCount, innov] : order) {
        const Tally& t = genes[innov];
        ensureNode(t.in);
        ensureNode(t.out);
        if (g.hasConn(t.in, t.out) || g.reaches(t.out, t.in)) continue;  // criaria ciclo
        ConnGene c{t.in, t.out, median(t.weights), 2 * t.enabledVotes > t.count, innov};
        g.conns.insert(std::upper_bound(g.conns.begin(), g.conns.end(), innov,
                                        [](int v, const ConnGene& x) { return v < x.innov; }),
                       c);
    }
    return g;
}

// -----------------------------------------------------------------------------
// Operadores da disciplina (aplicados depois da avaliação de cada geração)
// -----------------------------------------------------------------------------
void Evolution::applyOperators(GenerationStats& st) {
    std::vector<int> idx(pop_.size());
    std::iota(idx.begin(), idx.end(), 0);
    std::stable_sort(idx.begin(), idx.end(), [&](int a, int b) { return pop_[a].fitness < pop_[b].fitness; });

    std::vector<Individual*> todo;
    // Genocídio: muitas gerações sem progresso → só os melhores sobrevivem e o
    // resto é reiniciado (sacode a população para fora de um ótimo local).
    if (cfg_.genocide && generation_ - lastGlobalImprovement_ >= cfg_.genocidePatience) {
        const int keep = std::min<int>(cfg_.genocideKeep, static_cast<int>(pop_.size()));
        for (size_t r = 0; r + keep < idx.size(); ++r) {
            Individual fresh = makeRandom();
            fresh.origin = "genocídio";
            pop_[idx[r]] = fresh;
            todo.push_back(&pop_[idx[r]]);
        }
        lastGlobalImprovement_ = generation_;  // dá tempo para a nova população evoluir
        mutationScale_ = 1.0;
        st.event = "genocidio";
    } else {
        // Predação por Síntese: o PIOR vira o consenso da população.
        if (cfg_.predationSynthesis && !idx.empty()) {
            Individual s;
            s.genome = synthesize();
            s.id = nextId_++;
            s.origin = "síntese";
            pop_[idx[0]] = s;
            todo.push_back(&pop_[idx[0]]);
        }
        // Predação Randômica: o 2º PIOR é reiniciado aleatoriamente.
        if (cfg_.predationRandom && idx.size() > 1) {
            Individual r = makeRandom();
            r.origin = "predação";
            pop_[idx[1]] = r;
            todo.push_back(&pop_[idx[1]]);
        }
    }
    if (!todo.empty()) evaluateAll(todo);
}

// -----------------------------------------------------------------------------
// Especiação
// -----------------------------------------------------------------------------
void Evolution::speciate() {
    for (Species& s : species_) s.members.clear();
    for (size_t i = 0; i < pop_.size(); ++i) {
        Species* found = nullptr;
        for (Species& s : species_)
            if (Genome::distance(pop_[i].genome, s.representative) < cfg_.compatThreshold) { found = &s; break; }
        if (!found) {
            species_.push_back({nextSpeciesId_++, pop_[i].genome, -1.0, generation_, {}});
            found = &species_.back();
        }
        found->members.push_back(static_cast<int>(i));
        pop_[i].species = found->id;
    }
    species_.erase(std::remove_if(species_.begin(), species_.end(), [](const Species& s) { return s.members.empty(); }),
                   species_.end());
    // Limiar adaptativo: mantém o número de espécies perto do alvo.
    //    Passo proporcional (10% do limiar): converge rápido sem oscilar.
    if (static_cast<int>(species_.size()) < cfg_.targetSpecies) cfg_.compatThreshold = std::max(0.1, cfg_.compatThreshold * 0.9);
    else if (static_cast<int>(species_.size()) > cfg_.targetSpecies) cfg_.compatThreshold *= 1.1;
    // Representante = o melhor membro atual; registra a melhora de cada espécie.
    for (Species& s : species_) {
        int bestI = s.members[0];
        for (int m : s.members)
            if (pop_[m].fitness > pop_[bestI].fitness) bestI = m;
        s.representative = pop_[bestI].genome;
        if (pop_[bestI].fitness > s.bestFitness) { s.bestFitness = pop_[bestI].fitness; s.lastImproved = generation_; }
    }
}

// -----------------------------------------------------------------------------
// Reprodução
// -----------------------------------------------------------------------------
void Evolution::reproduce() {
    // Extinção de espécies estagnadas (as 2 melhores sempre ficam).
    std::vector<int> rank(species_.size());
    std::iota(rank.begin(), rank.end(), 0);
    std::sort(rank.begin(), rank.end(), [&](int a, int b) { return species_[a].bestFitness > species_[b].bestFitness; });
    std::vector<bool> alive(species_.size(), true);
    for (size_t r = 2; r < rank.size(); ++r)
        if (generation_ - species_[rank[r]].lastImproved > cfg_.speciesStagnation) alive[rank[r]] = false;

    // Fitness compartilhado: a "força" de uma espécie é a média de fitness dos membros.
    std::vector<double> strength(species_.size(), 0.0);
    double total = 0.0;
    for (size_t s = 0; s < species_.size(); ++s) {
        if (!alive[s]) continue;
        double sum = 0.0;
        for (int m : species_[s].members) sum += pop_[m].fitness;
        strength[s] = sum / species_[s].members.size() + 1e-6;
        total += strength[s];
    }
    // Número de filhos por espécie, proporcional à força (o resto do arredondamento vai para a mais forte).
    std::vector<int> quota(species_.size(), 0);
    int assigned = 0, strongest = rank[0];
    for (size_t s = 0; s < species_.size(); ++s) {
        if (!alive[s]) continue;
        quota[s] = static_cast<int>(std::floor(strength[s] / total * cfg_.populationSize));
        assigned += quota[s];
    }
    quota[strongest] += cfg_.populationSize - assigned;

    tracker_.newGeneration();
    std::vector<Individual> next;
    next.reserve(cfg_.populationSize);
    for (size_t s = 0; s < species_.size(); ++s) {
        if (quota[s] <= 0) continue;
        std::vector<int> members = species_[s].members;
        std::stable_sort(members.begin(), members.end(), [&](int a, int b) { return pop_[a].fitness > pop_[b].fitness; });
        // Elitismo: o campeão da espécie passa sem alteração (mantém a nota).
        Individual champ = pop_[members[0]];
        champ.origin = "elite";
        next.push_back(champ);
        const int poolSize = std::max(1, static_cast<int>(std::ceil(cfg_.survivalFraction * members.size())));
        auto tournament = [&]() {
            int bestM = members[rng_.below(poolSize)];
            for (int k = 1; k < cfg_.tournamentSize; ++k) {
                const int c = members[rng_.below(poolSize)];
                if (pop_[c].fitness > pop_[bestM].fitness) bestM = c;
            }
            return bestM;
        };
        for (int c = 1; c < quota[s]; ++c) {
            Individual child;
            child.id = nextId_++;
            const int p1 = tournament();
            if (poolSize >= 2 && rng_.chance(cfg_.crossoverProb)) {
                int p2 = tournament();
                for (int tries = 0; p2 == p1 && tries < 5; ++tries) p2 = tournament();
                const bool firstFitter = pop_[p1].fitness >= pop_[p2].fitness;
                child.genome = Genome::crossover(pop_[firstFitter ? p1 : p2].genome, pop_[firstFitter ? p2 : p1].genome, rng_);
                child.origin = "cruzamento";
                if (rng_.chance(0.8)) child.genome.mutate(rng_, tracker_, cfg_.mutation, mutationScale_);
            } else {
                child.genome = pop_[p1].genome;
                child.origin = "mutação";
                child.genome.mutate(rng_, tracker_, cfg_.mutation, mutationScale_);
            }
            next.push_back(std::move(child));
        }
    }
    pop_ = std::move(next);
}

// -----------------------------------------------------------------------------
// Laço principal
// -----------------------------------------------------------------------------
void Evolution::run(const std::function<void(const GenerationStats&, const Evolution&)>& onGeneration) {
    const auto t0 = std::chrono::steady_clock::now();
    pop_.clear();
    for (int i = 0; i < cfg_.populationSize; ++i) pop_.push_back(makeRandom());

    for (generation_ = 0; generation_ < cfg_.generations; ++generation_) {
        // 1) Avalia quem ainda não tem nota.
        std::vector<Individual*> todo;
        for (Individual& ind : pop_)
            if (!ind.evaluated) todo.push_back(&ind);
        evaluateAll(todo);

        // 2) Operadores da disciplina.
        GenerationStats st{};
        st.generation = generation_;
        if (generation_ > 0) applyOperators(st);

        // 3) Estatísticas, melhor de todos os tempos e mutação variável.
        std::vector<double> fit;
        for (const Individual& ind : pop_) fit.push_back(ind.fitness);
        std::sort(fit.begin(), fit.end());
        const Individual& b = best();
        if (b.fitness > bestSoFar_ + 1e-9) {
            bestSoFar_ = b.fitness;
            bestEver_ = b;
            lastGlobalImprovement_ = generation_;
            if (cfg_.variableMutation) mutationScale_ = 1.0;
        } else if (cfg_.variableMutation && (generation_ - lastGlobalImprovement_) % cfg_.varMutPatience == 0 &&
                   generation_ != lastGlobalImprovement_) {
            mutationScale_ = std::min(cfg_.varMutMax, mutationScale_ * cfg_.varMutFactor);
        }
        speciate();
        st.best = fit.back();
        st.mean = std::accumulate(fit.begin(), fit.end(), 0.0) / fit.size();
        st.median = fit[fit.size() / 2];
        st.species = static_cast<int>(species_.size());
        st.bestVoxels = b.voxels;
        st.bestMuscles = b.muscles;
        st.bestHidden = b.genome.hiddenCount();
        st.bestConns = b.genome.enabledConnCount();
        st.mutationScale = mutationScale_;
        st.compatThreshold = cfg_.compatThreshold;
        st.evaluations = evaluations_;
        st.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        onGeneration(st, *this);

        // 4) Próxima geração.
        if (generation_ + 1 < cfg_.generations) reproduce();
    }
}

}  // namespace genese
