// =============================================================================
// neat.cpp — Implementação do algoritmo evolutivo (ver neat.hpp)
// -----------------------------------------------------------------------------
// Dois modos de seleção sobre o mesmo genoma CPPN-NEAT (PROJETO_TECNICO §8):
//   • AG clássico (`Evolution::run`): especiação por distância de compatibilidade, fitness
//     compartilhado, elitismo por espécie, torneio dentro da espécie, reprodução por cruzamento
//     e mutação (Stanley & Miikkulainen 2002), mais os operadores do professor (mutação variável,
//     predação randômica, predação por síntese e genocídio), todos ligáveis um a um;
//   • AFPO com proteção do estreante (`Evolution::runAfpo`): μ pais → filhos (+ imigrante) →
//     seleção por frentes de Pareto em distância ↑, idade ↓ e energia ↓. É o modo das campanhas.
// Também estão aqui: a avaliação em CPU/GPU (`evaluateAll`), as notas robustas do recorde, o
// checkpoint com retomada exata (`saveState`/`loadState`) e o portão de identidade da evolução
// incremental. Determinismo: um único PCG32 com semente explícita, só std::map (nunca
// unordered_map) e desempates fixos; as simulações em threads não compartilham estado.
// =============================================================================
#include "neat.hpp"

#include "stage.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <numeric>
#include <set>
#include <sstream>
#include <thread>

namespace genese {

// -----------------------------------------------------------------------------
// Avaliação
// -----------------------------------------------------------------------------
void stampRunGenes(Genome& g, const EvoConfig& cfg) {
    g.bilateral = cfg.bilateral;
    g.falloff = cfg.body.centerFalloff;  // a queda radial da rodada vai no genoma (como a simetria)
    if (cfg.evolveAmplitude) return;
    g.amplitude = cfg.sim.muscleAmplitude;
    g.amplitudeFixed = true;
}

// Avalia UM indivíduo na CPU, em double: expressa o corpo a partir do genoma, conta voxels por material,
// e simula (makeCreature + evaluateCreature). Corpo vazio ou sem músculo: nota 0, sem simular. Não toca em
// estado compartilhado, por isso pode rodar em várias threads sem mudar o resultado.
void Evolution::evaluateOne(Individual& ind, const EvoConfig& cfg) {
    const VoxelGrid grid = expressBody(ind.genome, cfg.body);
    ind.voxels = grid.countFilled();
    ind.muscles = grid.count(Material::Muscle);
    ind.rigid = grid.count(Material::Rigid);
    ind.symmetry = grid.bilateralSymmetry();
    ind.evaluated = true;
    if (ind.voxels == 0) { ind.valid = false; ind.fitness = 0.0; ind.reason = "corpo inviável"; return; }
    if (ind.muscles == 0) { ind.valid = false; ind.fitness = 0.0; ind.reason = "sem músculo"; return; }
    Creature cr = makeCreature(ind.genome, grid, cfg.sim);  // corpo + ritmo + (se o genoma tem) cérebro
    const EvalResult r = evaluateCreature(cr, cfg.sim, cfg.world, cfg.evalDuration);
    ind.valid = r.valid;
    ind.reason = r.reason;
    ind.fitness = r.valid ? r.fitness : 0.0;
    ind.metrics = r;
}

// Desconta da nota os custos de tamanho e de material do AG clássico:
// nota × (1 − (C_tam·voxels + c_m·músculos + c_s·moles + c_r·ossos) ÷ N³), com piso em 0
// (Cheney et al. 2013 para o custo de tamanho). No AFPO a energia é um objetivo à parte e nada é descontado.
void Evolution::applyCosts(Individual& ind, const EvoConfig& cfg) {
    // No AFPO, a energia é um OBJETIVO separado (não desconta da nota): ver runAfpo.
    if (cfg.selection == Selection::Afpo) return;
    const bool anyCost = cfg.sizeCost > 0.0 || cfg.costMuscle > 0.0 || cfg.costSoft > 0.0 || cfg.costRigid > 0.0;
    if (!ind.valid || !anyCost) return;
    const int N = cfg.body.resolution;
    const double cells = static_cast<double>(N) * N * N;
    const int soft = ind.voxels - ind.muscles - ind.rigid;
    // Custo de tamanho (igual para todo voxel) + custo de manutenção de cada material.
    const double cost = (cfg.sizeCost * ind.voxels + cfg.costMuscle * ind.muscles + cfg.costSoft * soft +
                         cfg.costRigid * ind.rigid) / cells;
    ind.fitness = ind.metrics.fitness * std::max(0.0, 1.0 - cost);
}

// -----------------------------------------------------------------------------
// Nota robusta do recorde (--robust-record K)
// A dinâmica do corpo mole é caótica: a mesma criatura, deslocada 1 mm no início, pode
// andar 2 m ou 29 m (ver docs/AUDITORIA_CONSENSO_2026-11-12.md, achados 2 e 3), e a
// GPU (float) superestima justamente as elites (maldição do vencedor). Para que um
// recorde falso não trave o contador de estagnação, o candidato é reavaliado NA CPU
// (double) K vezes e vale a MÉDIA:
//   k = 0: a avaliação exata (o corpo como nasceu);
//   k >= 1: o mesmo corpo com uma translação rígida em x/z de módulo ~1 mm, sorteada por
//           um PCG32 de semente FIXA e fluxo k (sempre a mesma translação para o mesmo k).
// Cada nota é independente das outras; por isso o resultado não depende do nº de threads.
// -----------------------------------------------------------------------------
std::vector<double> Evolution::robustNotes(const Individual& ind, const EvoConfig& cfg, int threads) {
    const int K = std::max(1, cfg.robustRecordK);
    std::vector<double> notes(K, 0.0);
    const VoxelGrid grid = expressBody(ind.genome, cfg.body);
    if (grid.countFilled() == 0 || grid.count(Material::Muscle) == 0) return notes;  // inviável: 0
    auto one = [&](int k) {
        EvalResult r;
        if (k == 0) {
            Creature c = makeCreature(ind.genome, grid, cfg.sim);
            r = evaluateCreature(c, cfg.sim, cfg.world, cfg.evalDuration);
        } else {
            if (cfg.robustPerturb == RobustPerturb::Freq) {
                // --robust-perturb freq: a frequência do ritmo × (1 + d_k), |d_k| em [1e-9, 1e-8] (a mesma
                // perturbação da S2-f, `genese-reeval --perturb freq`). Perturba a DINÂMICA de verdade.
                Creature c = makeCreature(ind.genome, grid, cfg.sim, 1.0 + freqPerturbation(k));
                r = evaluateCreature(c, cfg.sim, cfg.world, cfg.evalDuration);
            } else {
                Rng rs(0x524F425553544B31ULL /* "ROBUSTK1" */, static_cast<uint64_t>(k));
                auto jitter = [&]() {  // sinal aleatório, módulo em [0,5; 1] × robustShift
                    const double m = cfg.robustShift * (0.5 + 0.5 * rs.uniform());
                    return rs.chance(0.5) ? m : -m;
                };
                const double dx = jitter(), dz = jitter();
                Creature c = makeCreature(ind.genome, grid, cfg.sim);
                c.body->translateXZ(dx, dz);
                r = evaluateCreature(c, cfg.sim, cfg.world, cfg.evalDuration);
            }
        }
        notes[k] = r.valid ? r.fitness : 0.0;
    };
    std::atomic<int> next{0};
    const int nt = std::max(1, std::min(threads, K));
    std::vector<std::thread> pool;
    for (int t = 0; t < nt; ++t)
        pool.emplace_back([&]() { for (int k = next++; k < K; k = next++) one(k); });
    for (auto& th : pool) th.join();
    return notes;
}

/// Conta, no modo pista, as simulações invalidadas (corpo viável) e as com picos de velocidade (métricas do log.csv), e as invalidações
/// POR MOTIVO (NaN, explosão, centro de massa, voxel invertido) mais os corpos inviáveis (vazio ou sem músculo). O motivo vem de
/// `Individual::reason`, o mesmo texto na CPU (evaluate.cpp) e na GPU (gpu_eval.cu).
void Evolution::countTrackSims(const std::vector<Individual*>& todo) {
    for (const Individual* ind : todo) {
        if (ind->voxels == 0 || ind->muscles == 0) { ++invNoBody_; continue; }
        if (!ind->valid) {
            ++invalidSims_;
            const std::string& r = ind->reason;
            if (r.find("NaN") != std::string::npos) ++invNan_;
            else if (r.find("explos") != std::string::npos || r.find("velocidade") != std::string::npos) ++invExplosion_;
            else if (r.find("ganho") != std::string::npos) ++invCom_;
            else if (r.find("voxel") != std::string::npos) ++invVoxel_;
            else ++invOther_;
        }
        if (ind->metrics.spikeFrames > 0) ++spikeSims_;
    }
}

// Avalia uma lista de indivíduos: tenta o avaliador em lote (GPU) e, se ele não existir, recusar ou falhar,
// cai para a CPU (uma simulação por thread, sem estado compartilhado). Em seguida aplica os custos e conta
// as avaliações gastas (o orçamento do experimento).
void Evolution::evaluateAll(std::vector<Individual*>& todo) {
    // Avaliador em lote (GPU), se houver. Se ele falhar, segue para a CPU abaixo.
    if (cfg_.batchEvaluator && !todo.empty() && cfg_.batchEvaluator(todo, cfg_)) {
        for (Individual* ind : todo) applyCosts(*ind, cfg_);
        evaluations_ += static_cast<long long>(todo.size());
        if (cfg_.trackPerGen > 0) countTrackSims(todo);
        return;
    }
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
    for (Individual* ind : todo) applyCosts(*ind, cfg_);
    evaluations_ += static_cast<long long>(todo.size());
    if (cfg_.trackPerGen > 0) countTrackSims(todo);
}

// -----------------------------------------------------------------------------
// Construção
// -----------------------------------------------------------------------------
namespace {
/// A pista de semente `seed` da rodada: makeTrack com o TrackSpec da rodada, ou, no braço de controle TR0 (--track-spec flat),
/// o chão PLANO sob o mesmo mecanismo (a semente fica gravada na pista, para o registro e os testes).
std::shared_ptr<const Terrain> trackFor(const EvoConfig& cfg, uint64_t seed) {
    if (cfg.trackFlat) {
        Terrain t = makeFlat(cfg.trackSpec);
        t.seed = seed;
        return std::make_shared<Terrain>(std::move(t));
    }
    return std::make_shared<Terrain>(makeTrack(seed, cfg.trackSpec));
}

/// Percentil de meio-empate de `raw` em `ref` (ordenado crescente, tamanho N): (L + E/2) / N, com L = nº de notas
/// estritamente menores e E = nº de iguais. `member` = a própria nota está em `ref` (E já a conta); senão ela entra como
/// mais uma ((L + (E+1)/2) / (N+1)). Fica em (0, 1): o pior é ~0,5/N, o melhor ~1 − 0,5/N.
double percentileOf(const std::vector<double>& ref, double raw, bool member) {
    const auto lo = std::lower_bound(ref.begin(), ref.end(), raw), hi = std::upper_bound(ref.begin(), ref.end(), raw);
    const double L = static_cast<double>(lo - ref.begin()), E = static_cast<double>(hi - lo), N = static_cast<double>(ref.size());
    return member ? (L + 0.5 * E) / N : (L + 0.5 * (E + 1.0)) / (N + 1.0);
}
}  // namespace

Evolution::Evolution(const EvoConfig& cfg) : cfg_(cfg), rng_(cfg.seed, 7u) {
    // Pista por geração (--track-per-gen): a reavaliação dos pais é a própria fonte de variação (a pista
    // muda a cada geração), o recorde vem das pistas de validação e não da auditoria por perturbação, e
    // as pistas de validação são criadas uma vez. Nada disso acontece com a opção desligada.
    if (cfg_.trackPerGen > 0 && cfg_.selection != Selection::Afpo) {
        std::fprintf(stderr, "AVISO: trackPerGen só vale com a seleção AFPO; ignorado.\n");
        cfg_.trackPerGen = 0;
    }
    if (cfg_.trackPerGen > 0) {
        cfg_.reevalSurvivors = true;
        cfg_.robustRecordK = 0;
        for (int j = 0; j < std::max(1, cfg_.trackValidation); ++j)
            valTracks_.push_back(trackFor(cfg_, validationTrackSeed(j)));
    }
}

// -----------------------------------------------------------------------------
// Notas de um indivíduo nas pistas FIXAS de validação (--track-per-gen). O recorde da rodada é a média
// destas notas: pistas em que ele NÃO foi selecionado (as de treino mudam a cada geração), e que são as
// mesmas em toda rodada, para o recorde ser comparável entre gerações. Cada pista é independente das
// outras, então o resultado não depende do nº de threads. As simulações não entram em evaluations_.
// -----------------------------------------------------------------------------
std::vector<double> Evolution::validateOnTracks(const Individual& ind) {
    const size_t n = valTracks_.size();
    std::vector<double> notes(n, 0.0);
    auto one = [&](size_t j, bool allowBatch) {
        EvoConfig c = cfg_;
        c.world.terrain = valTracks_[j];
        Individual copy;
        copy.genome = ind.genome;
        copy.id = ind.id;
        std::vector<Individual*> v{&copy};
        if (!(allowBatch && c.batchEvaluator && c.batchEvaluator(v, c))) evaluateOne(copy, c);
        notes[j] = copy.valid ? copy.fitness : 0.0;
    };
    if (cfg_.trackBatchEvaluator) {
        // Um lote só: n cópias do indivíduo, cada uma com a sua pista de validação (um perfil por criatura na GPU).
        std::vector<Individual> copies(n);
        std::vector<Individual*> v;
        std::vector<const Terrain*> terr;
        for (size_t j = 0; j < n; ++j) {
            copies[j].genome = ind.genome;
            copies[j].id = ind.id;
            v.push_back(&copies[j]);
            terr.push_back(valTracks_[j].get());
        }
        if (cfg_.trackBatchEvaluator(v, cfg_, terr)) {
            for (size_t j = 0; j < n; ++j) notes[j] = copies[j].valid ? copies[j].fitness : 0.0;
            return notes;
        }
        for (size_t j = 0; j < n; ++j) one(j, false);  // a GPU falhou: CPU, uma pista por vez
    } else if (cfg_.batchEvaluator) {
        for (size_t j = 0; j < n; ++j) one(j, true);  // a GPU não é thread-safe aqui: em fila
    } else {
        std::atomic<size_t> next{0};
        const int nt = std::max(1, std::min<int>(cfg_.threads, static_cast<int>(n)));
        std::vector<std::thread> pool;
        for (int t = 0; t < nt; ++t)
            pool.emplace_back([&]() { for (size_t j = next++; j < n; j = next++) one(j, false); });
        for (auto& th : pool) th.join();
    }
    return notes;
}

// Sorteia um indivíduo aleatório VIÁVEL (corpo com tamanho mínimo e músculo). Serve para a população inicial,
// os imigrantes do AFPO (a "predação randômica") e o genocídio. O cérebro inicial, se houver, vem de um fluxo
// PCG32 separado, para não consumir números do gerador principal.
Individual Evolution::makeRandom() {
    Individual ind;
    // Sorteia até o corpo ser viável (piso de tamanho e pelo menos um músculo),
    // como o add_random_individual do evosoro: nenhuma avaliação é gasta em "migalhas".
    ind.genome = randomViableGenome(rng_, tracker_, cfg_.initialExtraNodesMax, cfg_.evolveAmplitude, cfg_.body,
                                    cfg_.selection == Selection::Afpo);  // AFPO: corpo e ritmo separados
    stampRunGenes(ind.genome, cfg_);
    ind.id = nextId_++;
    ind.origin = "aleatório";
    if (cfg_.brainOn) {  // cérebro MUDO, de um fluxo PCG32 separado (semente da rodada, fluxo = id): não gasta o gerador principal
        ind.genome.brainSpec = cfg_.brainSpec;
        brainInit(cfg_.brainSpec, ind.genome.brain, cfg_.seed, static_cast<uint64_t>(ind.id));
    }
    return ind;
}

// O indivíduo de maior nota da população atual (empate: o primeiro na ordem do vetor).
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
    std::vector<const Individual*> from;
    if (cfg_.synthGroup) {
        // Síntese por grupo (--freeze-body): só o maior grupo de corpos idênticos entra no consenso.
        for (int i : largestBodyGroup(pop_)) from.push_back(&pop_[i]);
    } else {
        for (const Individual& ind : pop_) from.push_back(&ind);  // a população inteira, na ordem de sempre
    }
    Genome g = synthesizeOf(from);
    // O consenso tem de ter o corpo EXATO do grupo (o membro de menor id): a votação das ligações de corpo é por unanimidade, mas
    // um nó de corpo sem ligação não entraria no consenso, e a parte de corpo copiada do membro garante o corpo idêntico.
    if (cfg_.synthGroup && !from.empty()) {
        const Individual* lowest = from[0];
        for (const Individual* i : from) if (i->id < lowest->id) lowest = i;
        copyBodyPart(lowest->genome, g);
    }
    return g;
}

// Calcula o genoma de consenso de um conjunto de indivíduos (a adaptação ao NEAT da predação por síntese; ver
// o bloco acima): para cada gene de conexão (por nº de inovação) conta a presença, os votos de "habilitado"
// e os pesos; para cada nó oculto, o voto da ativação. Só std::map (ordem de iteração fixa), nada de unordered_map.
Genome Evolution::synthesizeOf(const std::vector<const Individual*>& from) const {
    struct Tally { int in = 0, out = 0, count = 0, enabledVotes = 0; std::vector<double> weights; };
    std::map<int, Tally> genes;                              // inovação → contagem
    std::map<int, std::map<int, int>> actVotes;              // nó → (ativação → votos)
    std::map<int, uint8_t> partOfNode;                       // nó → parte (corpo/ritmo), igual em todos
    std::vector<double> freqs, amps;
    for (const Individual* indp : from) {
        const Individual& ind = *indp;
        for (const ConnGene& c : ind.genome.conns) {
            Tally& t = genes[c.innov];
            t.in = c.in; t.out = c.out; ++t.count;
            t.enabledVotes += c.enabled ? 1 : 0;
            t.weights.push_back(c.weight);
        }
        for (const NodeGene& n : ind.genome.nodes)
            if (n.type == NodeType::Hidden) {
                ++actVotes[n.id][static_cast<int>(n.act)];
                partOfNode[n.id] = n.part;  // o mesmo nó (mesmo id) nasce sempre na mesma parte
            }
        freqs.push_back(ind.genome.frequency);
        if (ind.genome.amplitude >= 0.0) amps.push_back(ind.genome.amplitude);
    }
    auto median = [](std::vector<double> v) {
        std::sort(v.begin(), v.end());
        const size_t n = v.size();
        return n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
    };

    Genome g;
    g.separated = !from.empty() && from[0]->genome.separated;
    for (int i = 0; i < kNumInputs; ++i) g.nodes.push_back({i, NodeType::Input, Activation::Identity});
    for (int o = 0; o < kNumOutputs; ++o)
        g.nodes.push_back({kNumInputs + o, NodeType::Output, Activation::Identity,
                           static_cast<uint8_t>(o == kNumOutputs - 1 ? kRhythmPart : kBodyPart)});
    g.frequency = median(freqs);
    // Força do músculo (se a população a evolui): mediana, como a frequência. Antes de
    // 2026-11-06 este gene era esquecido e o consenso ficava com a força fixa padrão.
    if (!amps.empty()) g.amplitude = median(amps);
    g.amplitudeFixed = !from.empty() && from[0]->genome.amplitudeFixed;  // força fixa: continua fixa
    g.bilateral = !from.empty() && from[0]->genome.bilateral;            // simetria: continua
    g.falloff = !from.empty() ? from[0]->genome.falloff : 0.0;           // queda radial: continua
    if (!from.empty()) g.fixedGrid = from[0]->genome.fixedGrid;          // corpo pronto (--fixed-grid): continua
    if (!from.empty() && from[0]->genome.hasBrain()) {                   // cérebro: mediana elemento a elemento (plano §3.9)
        std::vector<const std::vector<double>*> brains;
        for (const Individual* ind : from) brains.push_back(&ind->genome.brain);
        g.brainSpec = from[0]->genome.brainSpec;
        g.brain = brainMedian(brains);
    }

    // Genes da maioria, do mais frequente ao menos frequente (empate: inovação menor primeiro).
    std::vector<std::pair<int, int>> order;  // (−contagem, inovação)
    const int half = static_cast<int>(from.size()) / 2;
    for (auto& [innov, t] : genes)
        if (t.count > half) order.push_back({-t.count, innov});
    std::sort(order.begin(), order.end());

    auto ensureNode = [&](int id) {
        if (g.node(id)) return;
        int bestAct = 0, bestVotes = -1;
        for (auto [act, votes] : actVotes[id])
            if (votes > bestVotes) { bestVotes = votes; bestAct = act; }
        NodeGene n{id, NodeType::Hidden, static_cast<Activation>(bestAct), partOfNode[id]};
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
// Especiação (Stanley & Miikkulainen 2002, seção 3.3): cada indivíduo entra na PRIMEIRA espécie cujo representante
// está a uma distância de compatibilidade (Genome::distance) menor que o limiar; se nenhuma serve, funda uma espécie
// nova. O limiar se adapta (±10% por geração) para manter perto de `targetSpecies` espécies; o representante de
// cada espécie passa a ser o seu melhor membro atual.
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
// Gera a próxima geração do AG clássico (NEAT): extingue as espécies estagnadas (as 2 melhores sempre ficam);
// calcula a "força" de cada espécie como a média de nota dos membros (fitness compartilhado: uma espécie grande não
// domina só por ter muitos membros, 2002 §3.3) e reparte os filhos em proporção a ela. Dentro da espécie, o campeão passa
// intacto (elitismo) e os demais filhos nascem por cruzamento (probabilidade `crossoverProb`) ou só por mutação, com os
// pais escolhidos por torneio de `tournamentSize` entre os `survivalFraction` melhores da espécie.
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
                if (cfg_.mutation.style == MutationStyle::Classic) {
                    if (rng_.chance(0.8)) child.genome.mutate(rng_, tracker_, cfg_.mutation, mutationScale_);
                } else {
                    // Estilo Small: o filho do cruzamento também recebe uma mutação pequena
                    // garantida (viável e diferente do resultado do cruzamento).
                    child.genome = varyGenome(child.genome, cfg_.body, rng_, tracker_, cfg_.mutation, mutationScale_);
                }
            } else {
                child.origin = "mutação";
                child.genome = varyGenome(pop_[p1].genome, cfg_.body, rng_, tracker_, cfg_.mutation, mutationScale_);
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
    if (cfg_.selection == Selection::Afpo) { runAfpo(onGeneration); return; }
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
        st.bestDistance = b.metrics.fitness;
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

// -----------------------------------------------------------------------------
// AFPO com proteção do estreante (passo 5; Schmidt & Lipson 2011; Cheney et al. 2018)
// -----------------------------------------------------------------------------
// A cada geração:
//   1. todos envelhecem 1;
//   2. cada um dos μ pais (em ordem sorteada) gera UM filho, mexendo SÓ no corpo ou
//      SÓ no ritmo (varyGenomeSeparated). O filho herda a idade do pai, mas, com a
//      proteção ligada, uma mudança de CORPO zera a idade: o corpo novo concorre como
//      "estreante" e tem algumas gerações para o ritmo se ajustar a ele;
//   3. entra 1 imigrante aleatório (idade 0) — a predação randômica do professor;
//   4. dos 2μ + 1 candidatos, ficam μ, escolhidos por PARETO entre três objetivos:
//        andar mais (↑) · ser mais jovem (↓) · gastar menos energia de manutenção (↓).
//      Alguém só é descartado se outro for pelo menos tão bom nos três. Por isso
//      convivem um bicho rápido e caro (muito músculo) e um lento e barato (mais osso
//      e tecido mole): nenhum vence o outro em tudo. Isso preserva VARIABILIDADE;
//   5. operadores do professor: síntese (o pior vira o consenso) e genocídio
//      (estagnação longa → só os melhores ficam); a mutação variável aumenta o
//      número de mutações seguidas por filho.
// -----------------------------------------------------------------------------
double Evolution::energyOf(const Individual& ind) const {
    const int N = cfg_.body.resolution;
    const double cells = static_cast<double>(N) * N * N;
    const int soft = ind.voxels - ind.muscles - ind.rigid;
    const bool anyMat = cfg_.costMuscle > 0.0 || cfg_.costSoft > 0.0 || cfg_.costRigid > 0.0;
    if (!anyMat) return ind.voxels / cells;  // sem custos definidos: "menos voxels" (evosoro)
    return (cfg_.costMuscle * ind.muscles + cfg_.costSoft * soft + cfg_.costRigid * ind.rigid) / cells;
}

namespace {
/// Objetivos do AFPO de um indivíduo: inválido = pior distância possível.
struct Obj { double dist; int age; double energy; int id; };

// Dominância de Pareto (Deb et al. 2002, NSGA-II): a domina b se é pelo menos tão bom nos três objetivos
// (distância ↑, idade ↓, energia ↓) e estritamente melhor em ao menos um.
bool dominates(const Obj& a, const Obj& b) {
    const bool geq = a.dist >= b.dist && a.age <= b.age && a.energy <= b.energy;
    const bool better = a.dist > b.dist || a.age < b.age || a.energy < b.energy;
    return geq && better;
}

/// Escolhe `mu` índices de `pool` por frentes de Pareto (como no NSGA). Na última
/// frente que não cabe inteira, desempata por distância (↓), depois idade (↑) e id
/// (mais novo primeiro). Tudo determinístico.
std::vector<int> paretoSelect(const std::vector<Obj>& o, int mu, int* frontSize) {
    const int n = static_cast<int>(o.size());
    std::vector<int> dominatedBy(n, 0);
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            if (i != j && dominates(o[j], o[i])) ++dominatedBy[i];
    std::vector<bool> taken(n, false);
    std::vector<int> chosen;
    bool first = true;
    while (static_cast<int>(chosen.size()) < mu) {
        // Frente atual: os ainda não escolhidos que não são dominados por nenhum outro restante.
        std::vector<int> front;
        for (int i = 0; i < n; ++i) {
            if (taken[i]) continue;
            bool dom = false;
            for (int j = 0; j < n && !dom; ++j)
                if (!taken[j] && j != i && dominates(o[j], o[i])) dom = true;
            if (!dom) front.push_back(i);
        }
        if (first && frontSize) *frontSize = static_cast<int>(front.size());
        first = false;
        // Dentro da frente, a ordem de preferência é: maior distância, depois mais jovem, depois id maior (mais novo).
        // Os desempates fixos tornam a seleção independente de qualquer ordem de memória.
        std::sort(front.begin(), front.end(), [&](int a, int b) {
            if (o[a].dist != o[b].dist) return o[a].dist > o[b].dist;
            if (o[a].age != o[b].age) return o[a].age < o[b].age;
            return o[a].id > o[b].id;
        });
        for (int i : front) {
            if (static_cast<int>(chosen.size()) >= mu) break;
            chosen.push_back(i);
            taken[i] = true;
        }
    }
    return chosen;
}
}  // namespace

// -----------------------------------------------------------------------------
// Checkpoint: gravar e retomar a rodada EXATAMENTE do ponto em que parou (docs/PLANO_INCREMENTAL_2026-11-29.md; decisão de estender 300 → 400)
// -----------------------------------------------------------------------------
// As populações salvas (--save-pop-at) NÃO bastam: a nota sai com 6 casas, a soma de percentis acumulada não é gravada, e o estado do gerador
// aleatório, do rastreador de inovações, do recorde e dos contadores nem existe no arquivo. O checkpoint grava tudo o que o laço do AFPO lê na
// geração seguinte; os doubles vão em hexadecimal exato (%a), os genomas com 17 dígitos (toJson). Formato: texto, "chave valor" por linha; um
// indivíduo por linha com campos separados por TAB e o genoma por último.
namespace {

std::string hexd(double v) { char b[64]; std::snprintf(b, sizeof b, "%a", v); return b; }

/// Um indivíduo em uma linha (todos os campos que o laço lê depois: ver Individual).
std::string individualLine(const char* tag, const Individual& i) {
    std::string t = tag;
    auto add = [&](const std::string& f) { t += '\t'; t += f; };
    add(std::to_string(i.id)); add(hexd(i.fitness)); add(i.valid ? "1" : "0"); add(i.reason);
    add(std::to_string(i.voxels)); add(std::to_string(i.muscles)); add(std::to_string(i.rigid)); add(std::to_string(i.age));
    add(hexd(i.energy)); add(std::to_string(i.species)); add(i.origin); add(i.evaluated ? "1" : "0"); add(hexd(i.symmetry));
    add(std::to_string(i.parentId)); add(std::to_string(i.nEval)); add(hexd(i.sumFit)); add(hexd(i.firstFitness)); add(hexd(i.robust));
    add(std::to_string(i.silhouetteHash)); add(std::to_string(i.bodyHash)); add(std::to_string(i.bornGen)); add(i.dead ? "1" : "0");
    add(hexd(i.sumRaw)); add(hexd(i.metrics.fitness)); add(std::to_string(i.metrics.spikeFrames));
    add(i.genome.toJson());
    return t;
}

// Inverso de individualLine: lê uma linha do checkpoint (27 campos separados por tab) e refaz o indivíduo.
// Os doubles estão em hexadecimal exato, então a retomada é idêntica bit a bit. Devolve false se o formato não bate.
bool parseIndividual(const std::string& line, Individual& i) {
    std::vector<std::string> f;
    size_t a = 0;
    for (;;) {
        const size_t b = line.find('\t', a);
        if (b == std::string::npos) { f.push_back(line.substr(a)); break; }
        f.push_back(line.substr(a, b - a));
        a = b + 1;
    }
    if (f.size() != 27) return false;  // tag + 25 campos + genoma
    size_t k = 1;
    auto I = [&]() { return std::atoi(f[k++].c_str()); };
    auto D = [&]() { return std::strtod(f[k++].c_str(), nullptr); };
    auto U = [&]() { return static_cast<uint64_t>(std::strtoull(f[k++].c_str(), nullptr, 10)); };
    i.id = I(); i.fitness = D(); i.valid = I() != 0; i.reason = f[k++];
    i.voxels = I(); i.muscles = I(); i.rigid = I(); i.age = I();
    i.energy = D(); i.species = I(); i.origin = f[k++]; i.evaluated = I() != 0; i.symmetry = D();
    i.parentId = I(); i.nEval = I(); i.sumFit = D(); i.firstFitness = D(); i.robust = D();
    i.silhouetteHash = U(); i.bodyHash = U(); i.bornGen = I(); i.dead = I() != 0;
    i.sumRaw = D(); i.metrics.fitness = D(); i.metrics.spikeFrames = I();
    return Genome::fromJson(f[k], i.genome);
}

}  // namespace

// Grava o checkpoint completo (gerador PCG32, rastreador de inovações, contadores, população e recorde) num
// arquivo temporário e o RENOMEIA no fim: um corte de energia no meio da escrita nunca deixa checkpoint pela metade.
bool Evolution::saveState(const std::string& path, std::string* err) const {
    auto fail = [&](const std::string& m) { if (err) *err = m; return false; };
    if (cfg_.selection != Selection::Afpo) return fail("checkpoint só no AFPO");
    std::string tmp = path + ".tmp";
    std::FILE* f = std::fopen(tmp.c_str(), "w");
    if (!f) return fail("não consegui escrever " + tmp);
    const Rng::State r = rng_.save();
    std::fprintf(f, "GENESE_CKPT 1\ngeneration %d\nseed %llu\npop %zu\nseconds %s\n", generation_, static_cast<unsigned long long>(cfg_.seed), pop_.size(), hexd(seconds_).c_str());
    std::fprintf(f, "rng %llu %llu %s %d\n", static_cast<unsigned long long>(r.state), static_cast<unsigned long long>(r.inc), hexd(r.spare).c_str(), r.hasSpare ? 1 : 0);
    std::fprintf(f, "tracker %s\n", tracker_.saveText().c_str());
    std::fprintf(f, "scalars %d %d %s %s %d %lld %lld %lld %lld %lld %lld %lld %lld %lld\n", nextId_, nextSpeciesId_, hexd(mutationScale_).c_str(), hexd(bestSoFar_).c_str(),
                 lastGlobalImprovement_, evaluations_, reevaluations_, invalidSims_, spikeSims_, invNan_, invExplosion_, invCom_, invVoxel_, invNoBody_);
    std::fprintf(f, "scalars2 %lld\n", invOther_);
    std::fprintf(f, "validated");
    for (int id : validated_) std::fprintf(f, " %d", id);
    std::fprintf(f, "\naudited");
    for (int id : audited_) std::fprintf(f, " %d", id);
    std::fprintf(f, "\n%s\n", individualLine("BEST", bestEver_).c_str());
    for (const Individual& i : pop_) std::fprintf(f, "%s\n", individualLine("IND", i).c_str());
    std::fprintf(f, "END\n");
    if (std::fclose(f) != 0) return fail("erro ao fechar " + tmp);
    if (std::rename(tmp.c_str(), path.c_str()) != 0) return fail("não consegui renomear " + tmp);
    return true;
}

// Lê o checkpoint e restaura TODO o estado do laço do AFPO (ver saveState). Qualquer inconsistência recusa a
// retomada em vez de continuar com um estado parcial.
bool Evolution::loadState(const std::string& path, std::string* err) {
    auto fail = [&](const std::string& m) { if (err) *err = path + ": " + m; return false; };
    std::ifstream in(path);
    if (!in) return fail("não abriu");
    std::string line;
    if (!std::getline(in, line) || line != "GENESE_CKPT 1") return fail("não é um checkpoint (versão 1)");
    int gen = -1;
    unsigned long long seed = 0;
    size_t popN = 0;
    std::vector<Individual> pop;
    Individual best;
    bool gotEnd = false, gotBest = false;
    Rng::State rs;
    std::set<int> val, aud;
    std::string trackerText;
    double secs = 0.0, mscale = 1.0, bsf = -1.0;
    int nextId = 0, nextSp = 0, lgi = 0;
    long long ev = 0, rev = 0, inv = 0, spk = 0, inan = 0, iex = 0, icom = 0, ivox = 0, inob = 0, ioth = 0;
    while (std::getline(in, line)) {
        std::istringstream ls(line);
        std::string key;
        ls >> key;
        if (key == "generation") ls >> gen;
        else if (key == "seed") ls >> seed;
        else if (key == "pop") ls >> popN;
        else if (key == "seconds") { std::string h; ls >> h; secs = std::strtod(h.c_str(), nullptr); }
        else if (key == "rng") { std::string h; int hs = 0; ls >> rs.state >> rs.inc >> h >> hs; rs.spare = std::strtod(h.c_str(), nullptr); rs.hasSpare = hs != 0; }
        else if (key == "tracker") trackerText = line.substr(8);
        else if (key == "scalars") {
            std::string a, b;
            ls >> nextId >> nextSp >> a >> b >> lgi >> ev >> rev >> inv >> spk >> inan >> iex >> icom >> ivox >> inob;
            mscale = std::strtod(a.c_str(), nullptr); bsf = std::strtod(b.c_str(), nullptr);
        }
        else if (key == "scalars2") ls >> ioth;
        else if (key == "validated") { int v; while (ls >> v) val.insert(v); }
        else if (key == "audited") { int v; while (ls >> v) aud.insert(v); }
        else if (key == "BEST") { if (!parseIndividual(line, best)) return fail("linha BEST ilegível"); gotBest = true; }
        else if (key == "IND") { Individual i; if (!parseIndividual(line, i)) return fail("linha IND ilegível"); pop.push_back(std::move(i)); }
        else if (key == "END") { gotEnd = true; break; }
    }
    if (!gotEnd || !gotBest || gen < 0) return fail("arquivo incompleto (sem END)");
    if (pop.size() != popN || static_cast<int>(pop.size()) != cfg_.populationSize) return fail("a população do checkpoint tem " + std::to_string(pop.size()) + " indivíduos e --pop é " + std::to_string(cfg_.populationSize));
    if (seed != cfg_.seed) return fail("a semente do checkpoint (" + std::to_string(seed) + ") difere da da rodada (" + std::to_string(cfg_.seed) + ")");
    if (cfg_.selection != Selection::Afpo) return fail("só no AFPO");
    if (!tracker_.loadText(trackerText)) return fail("registro de inovações ilegível");
    rng_.restore(rs);
    pop_ = std::move(pop);
    bestEver_ = std::move(best);
    nextId_ = nextId; nextSpeciesId_ = nextSp; mutationScale_ = mscale; bestSoFar_ = bsf; lastGlobalImprovement_ = lgi;
    evaluations_ = ev; reevaluations_ = rev; invalidSims_ = inv; spikeSims_ = spk; invNan_ = inan; invExplosion_ = iex; invCom_ = icom;
    invVoxel_ = ivox; invNoBody_ = inob; invOther_ = ioth;
    validated_ = std::move(val); audited_ = std::move(aud);
    seconds_ = secondsOffset_ = secs;
    resumed_ = true;
    resumeGen_ = gen + 1;
    return true;
}


// Portão de identidade da troca de etapa (evolução incremental): simula cada indivíduo ANTES e DEPOIS da
// transição de cérebro (mesma pista, mesmo avaliador) e exige nota e validade iguais bit a bit; se algum diferir,
// a rodada ABORTA. Os contadores de orçamento são restaurados: estas simulações não contam como avaliações.
void Evolution::verifyStageIdentity() {
    const size_t n = pop_.size();
    std::vector<Individual> before(n), after(n);
    std::vector<Individual*> pb, pa;
    for (size_t i = 0; i < n; ++i) {
        before[i].genome = cfg_.stage->fileGenomes[i];  // como veio do arquivo (sem cérebro, ou com a máscara antiga e sem zerar)
        before[i].id = pop_[i].id;
        after[i].genome = pop_[i].genome;               // o da etapa
        after[i].id = pop_[i].id;
        pb.push_back(&before[i]);
        pa.push_back(&after[i]);
    }
    // As simulações de verificação não são orçamento da população: guarda e devolve todos os contadores.
    const long long e0 = evaluations_, i0 = invalidSims_, s0 = spikeSims_, nan0 = invNan_, ex0 = invExplosion_, com0 = invCom_, vx0 = invVoxel_,
                    nb0 = invNoBody_, ot0 = invOther_;
    evaluateAll(pb);
    evaluateAll(pa);
    evaluations_ = e0; invalidSims_ = i0; spikeSims_ = s0; invNan_ = nan0; invExplosion_ = ex0; invCom_ = com0; invVoxel_ = vx0;
    invNoBody_ = nb0; invOther_ = ot0;
    std::string diff;
    int nd = 0;
    for (size_t i = 0; i < n; ++i) {
        const bool same = before[i].valid == after[i].valid && before[i].reason == after[i].reason &&
                          std::memcmp(&before[i].fitness, &after[i].fitness, sizeof(double)) == 0 &&
                          std::memcmp(&before[i].metrics.fitness, &after[i].metrics.fitness, sizeof(double)) == 0;
        if (same) continue;
        ++nd;
        char b[200];
        std::snprintf(b, sizeof b, "  id %d: antes %.17g (%s) depois %.17g (%s)\n", pop_[i].id, before[i].fitness, before[i].valid ? "válido" : before[i].reason.c_str(),
                      after[i].fitness, after[i].valid ? "válido" : after[i].reason.c_str());
        diff += b;
    }
    if (nd > 0) {
        std::fprintf(stderr, "ERRO (identidade da etapa): %d de %zu indivíduos mudaram de nota na troca de etapa (a transição de cérebro NÃO é neutra); rodada interrompida:\n%s",
                     nd, n, diff.c_str());
        std::abort();
    }
    stageIdentity_ = "OK n=" + std::to_string(n);
    std::printf("identidadeEtapa=%s (transição %s)\n", stageIdentity_.c_str(), cfg_.stage->release.c_str());
    std::fflush(stdout);
}

// Laço principal do AFPO com proteção do estreante (PROJETO_TECNICO §8.2b; Schmidt & Lipson 2011 para o
// AFPO, Cheney et al. 2018 para a proteção): por geração, cada pai gera um filho (mutação de corpo OU de ritmo
// OU de cérebro) mais um imigrante aleatório; avalia tudo; seleciona os μ melhores por frentes de
// Pareto em (distância, idade, energia); depois vêm a síntese e o genocídio do professor, o recorde e o ajuste
// da mutação variável. Pode começar de uma etapa anterior (--init-pop) ou de um checkpoint (--resume).
void Evolution::runAfpo(const std::function<void(const GenerationStats&, const Evolution&)>& onGeneration) {
    const auto t0 = std::chrono::steady_clock::now();
    const int mu = cfg_.populationSize;
    if (!resumed_) pop_.clear();  // retomada (loadState): a população vem do checkpoint
    // CORPO FIXO: (1) o rastreador de inovações precisa conhecer os números do genoma do arquivo (senão uma mutação de ritmo
    // reusa um id de nó ou uma inovação do corpo e o corpo muda ou some: defeito achado em 27/11 nas rodadas CF);
    // (2) a grade de materiais de referência, contra a qual TODO indivíduo a ser avaliado é conferido (ver evaluateNew).
    VoxelGrid fixedGrid;
    if (cfg_.fixedBody) {
        std::vector<std::array<int, 3>> cs;
        int maxNode = 0;
        for (const ConnGene& c : cfg_.fixedBodyGenome.conns) cs.push_back({c.in, c.out, c.innov});
        for (const NodeGene& n : cfg_.fixedBodyGenome.nodes) maxNode = std::max(maxNode, n.id);
        if (!resumed_) tracker_.reserveFor(cs, maxNode);
        fixedGrid = expressBody(cfg_.fixedBodyGenome, cfg_.body);
    }
    // ETAPA INCREMENTAL (--init-pop): a população vem pronta de buildStagePopulation. O rastreador reserva os números de TODOS os
    // genomas (senão uma mutação de ritmo reusa um id de nó ou uma inovação do corpo de outro indivíduo: o defeito do CF de 27/11) e
    // os ids novos começam acima do maior id do arquivo.
    if (cfg_.stage && !resumed_) {  // (numa retomada a população é a do checkpoint, e o gerador e o rastreador também)
        if (static_cast<int>(cfg_.stage->pop.size()) != mu) {
            std::fprintf(stderr, "ERRO (--init-pop): a população de origem tem %zu indivíduos e --pop é %d\n", cfg_.stage->pop.size(), mu);
            std::abort();
        }
        std::vector<std::array<int, 3>> cs;
        int maxNode = 0;
        for (const Individual& ind : cfg_.stage->pop) {
            for (const ConnGene& c : ind.genome.conns) cs.push_back({c.in, c.out, c.innov});
            for (const NodeGene& nd : ind.genome.nodes) maxNode = std::max(maxNode, nd.id);
        }
        tracker_.reserveFor(cs, maxNode);
        pop_ = cfg_.stage->pop;
        nextId_ = cfg_.stage->nextId;
    }
    for (int i = 0; i < mu && !cfg_.stage && !resumed_; ++i) {
        if (!cfg_.fixedBody) { pop_.push_back(makeRandom()); continue; }
        // Corpo FIXO: cópias do mesmo genoma (cada uma com o seu id e, se brainOn, o seu cérebro mudo).
        Individual ind;
        ind.genome = cfg_.fixedBodyGenome;
        ind.id = nextId_++;
        ind.origin = "corpo fixo";
        if (cfg_.brainOn) {
            ind.genome.brainSpec = cfg_.brainSpec;
            brainInit(cfg_.brainSpec, ind.genome.brain, cfg_.seed, static_cast<uint64_t>(ind.id));
        }
        pop_.push_back(std::move(ind));
    }
    // CORPO TRAVADO POR INDIVÍDUO (--freeze-body): as grades de MATERIAIS que existiam na geração 0 (as distintas). Servem de referência
    // para quem não tem pai (síntese); o filho de mutação é conferido contra a grade do PRÓPRIO pai (ver evaluateNew). A fase dos
    // músculos não entra: ela é do ritmo, que evolui.
    auto sameMaterials = [](const VoxelGrid& a, const VoxelGrid& b) {
        if (a.size() != b.size()) return false;
        for (int c = 0; c < a.size(); ++c)
            if (a.materialAt(c) != b.materialAt(c)) return false;
        return true;
    };
    std::vector<VoxelGrid> frozenGrids;
    if (cfg_.freezeBody)
        for (const Individual& ind : pop_) {
            const VoxelGrid g = expressBody(ind.genome, cfg_.body);
            bool known = false;
            for (const VoxelGrid& f : frozenGrids) known = known || sameMaterials(f, g);
            if (!known) frozenGrids.push_back(g);
        }
    // `extra` (opcional): cópias perturbadas dos pais para a REAVALIAÇÃO (--reeval-survivors). Vão no
    // MESMO lote que os novos (na GPU, uma criatura a mais por pai) e só recebem a nota: nada de
    // energia nem de hashes (não são indivíduos novos). Sem `extra`, o caminho é o de sempre.
    auto evaluateNew = [&](std::vector<Individual>& v, std::vector<Individual>* extra = nullptr) {
        std::vector<Individual*> todo;
        for (Individual& ind : v)
            if (!ind.evaluated) todo.push_back(&ind);
        // Corpo fixo: a grade de TODO indivíduo novo (ritmo, cérebro, síntese, qualquer operador) tem de ser a do arquivo.
        // Se não for, é um defeito do programa: para a rodada com mensagem em vez de simular outro corpo em silêncio.
        if (cfg_.fixedBody)
            for (const Individual* ind : todo) {
                const VoxelGrid g = expressBody(ind->genome, cfg_.body);
                bool same = g.size() == fixedGrid.size();
                for (int c = 0; same && c < g.size(); ++c) same = g.materialAt(c) == fixedGrid.materialAt(c);
                if (!same) {
                    std::fprintf(stderr, "ERRO (corpo fixo): o indivíduo %d (%s) tem outro corpo que o do arquivo; rodada interrompida\n",
                                 ind->id, ind->origin.c_str());
                    std::abort();
                }
            }
        // Corpo travado por indivíduo: o filho de mutação (ritmo ou cérebro) tem a grade de materiais do PAI (que ainda está em pop_);
        // quem não tem pai (síntese) tem uma grade da geração 0. Qualquer outra coisa é um defeito do programa: aborta.
        if (cfg_.freezeBody)
            for (const Individual* ind : todo) {
                const VoxelGrid g = expressBody(ind->genome, cfg_.body);
                bool ok = false;
                const Individual* parent = nullptr;
                if (ind->origin.rfind("mutação", 0) == 0)
                    for (const Individual& p : pop_) if (p.id == ind->parentId) parent = &p;
                if (parent) ok = sameMaterials(g, expressBody(parent->genome, cfg_.body));
                else if (ind->origin.rfind("mutação", 0) != 0)
                    for (const VoxelGrid& f : frozenGrids) ok = ok || sameMaterials(f, g);
                if (!ok) {
                    std::fprintf(stderr, "ERRO (corpo travado): o indivíduo %d (%s, pai %d) tem uma grade que não é a do pai nem a de nenhum corpo da geração 0; rodada interrompida\n",
                                 ind->id, ind->origin.c_str(), ind->parentId);
                    std::abort();
                }
            }
        const size_t nNew = todo.size();
        if (extra)
            for (Individual& ind : *extra) todo.push_back(&ind);
        evaluateAll(todo);
        todo.resize(nNew);  // o pós-processamento abaixo é só dos novos
        for (Individual* ind : todo) {
            ind->sumFit = ind->fitness;        // 1ª avaliação (a exata): início da média acumulada
            ind->firstFitness = ind->fitness;  // a nota da 1ª avaliação (GPU), guardada para a análise
            ind->nEval = 1;
            ind->bornGen = generation_;  // geração da 1ª avaliação (com --track-per-gen: a pista de nascimento)
            ind->dead = ind->voxels == 0 || ind->muscles == 0;  // corpo inviável: invalidez definitiva (só vale com --track-per-gen)
            ind->sumRaw = ind->fitness;                         // nota bruta da 1ª avaliação (inválida = 0)
            ind->energy = energyOf(*ind);
            // Hashes da silhueta e do corpo (lineage.csv, contagem de formas distintas). Não
            // consome números aleatórios e não altera nada da evolução.
            const VoxelGrid g = expressBody(ind->genome, cfg_.body);
            ind->silhouetteHash = g.silhouetteHash();
            ind->bodyHash = g.bodyHash();
        }
    };
    // Distância do Pareto: a da avaliação única (como sempre) ou, com --reeval-survivors, a MÉDIA acumulada.
    const bool reeval = cfg_.reevalSurvivors;
    // Com pista por geração (E3-2) a invalidez de UMA simulação é só nota 0 naquela pista: o indivíduo continua na briga
    // (e é reavaliado); só o corpo inviável (`dead`) morre de vez.
    const bool trackMode0 = cfg_.trackPerGen > 0;
    auto objOf = [reeval, trackMode0](const Individual& ind) {
        const bool alive = trackMode0 ? !ind.dead : ind.valid;
        return Obj{alive ? (reeval ? ind.fitness : ind.metrics.fitness) : -1.0, ind.age, ind.energy, ind.id};
    };

    for (generation_ = resumed_ ? resumeGen_ : 0; generation_ < cfg_.generations; ++generation_) {
        GenerationStats st{};
        st.generation = generation_;
        int frontSize = mu;
        const bool trackMode = cfg_.trackPerGen > 0;
        if (trackMode) {
            // A pista desta geração, comum a TODOS os que forem simulados nela (inclusive os pais reavaliados e
            // os que entram depois do Pareto). cfg_.world.terrain é o que o avaliador em lote (GPU) e a CPU leem.
            st.trackSeed = trackSeedOfRun(cfg_, generation_);
            cfg_.world.terrain = trackFor(cfg_, st.trackSeed);
        }
        if (generation_ == 0) {
            if (cfg_.stage && !resumed_) verifyStageIdentity();  // a pista da geração 0 já está posta (cfg_.world.terrain)
            evaluateNew(pop_);
            trackRef_.clear();
            if (trackMode && cfg_.trackNormalize) {  // a população inicial inteira é a referência da pista 0
                for (const Individual& k : pop_) if (!k.dead) trackRef_.push_back(k.valid ? k.fitness : 0.0);
                std::sort(trackRef_.begin(), trackRef_.end());
                for (Individual& k : pop_) k.sumFit = k.fitness = k.dead ? 0.0 : percentileOf(trackRef_, k.valid ? k.fitness : 0.0, true);
            }
        } else {
            for (Individual& ind : pop_) ++ind.age;
            // (1b) --afpo-newgen: zera o registro de divisões de nó, como o AG de espécies faz
            // a cada geração (neste caminho nunca foi chamado; ver EvoConfig::afpoNewGen).
            if (cfg_.afpoNewGen) tracker_.newGeneration();
            // (2) Um filho por pai, em ordem sorteada (Fisher-Yates com o nosso RNG).
            std::vector<int> order(pop_.size());
            std::iota(order.begin(), order.end(), 0);
            for (int i = static_cast<int>(order.size()) - 1; i > 0; --i)
                std::swap(order[i], order[rng_.below(static_cast<uint32_t>(i + 1))]);
            std::vector<Individual> kids;
            for (int k : order) {
                const Individual& parent = pop_[k];
                Individual child;
                bool bodyChanged = false;
                double occupancy = 0.0;  // fração de células cuja ocupação mudou (só mutação de corpo)
                child.genome = varyGenomeSeparated(parent.genome, cfg_.body, rng_, tracker_, cfg_.mutation,
                                                   mutationScale_, &bodyChanged, nullptr, &occupancy);
                // Proteção do estreante (Cheney 2018): a idade zera numa mutação de corpo. Com
                // protectThreshold = T > 0, só se mais de T das células mudaram de ocupação.
                const bool reset = cfg_.afpoProtection && bodyChanged &&
                                   (cfg_.protectThreshold <= 0.0 || occupancy > cfg_.protectThreshold);
                child.age = reset ? 0 : parent.age;
                if (bodyChanged) ++st.bodyMutations;
                if (reset) ++st.ageResets;
                child.parentId = parent.id;
                child.id = nextId_++;
                child.origin = bodyChanged ? "mutação (corpo)" : "mutação (ritmo)";
                if (parent.genome.hasBrain() && child.genome.brain != parent.genome.brain) child.origin = "mutação (cérebro)";  // só com cérebro
                kids.push_back(std::move(child));
            }
            // (3) Imigrantes aleatórios: a predação randômica do professor, no AFPO.
            if (cfg_.predationRandom)
                for (int r = 0; r < cfg_.afpoRandomPerGen; ++r) {
                    Individual im = makeRandom();
                    im.origin = "imigrante";
                    kids.push_back(std::move(im));
                }
            // (3b) --synth-mode pareto: o consenso da população é mais um CANDIDATO (não troca o
            // pior depois do Pareto, o que o faria entrar com idade 0 sem concorrer). A idade é a
            // mediana da população (padrão) ou a do mais velho; a nota e a energia, as dele.
            if (cfg_.predationSynthesis && cfg_.synthMode == SynthMode::Pareto) {
                std::vector<int> ages;
                for (const Individual& ind : pop_) ages.push_back(ind.age);
                std::sort(ages.begin(), ages.end());
                Individual sy;
                sy.genome = synthesize();
                sy.id = nextId_++;
                sy.origin = "síntese";
                sy.age = cfg_.synthAge == SynthAge::Oldest ? ages.back() : ages[ages.size() / 2];
                kids.push_back(std::move(sy));
            }
            // (3c) --reeval-survivors: cada pai válido ganha uma avaliação NOVA (frequência perturbada de
            // um jeito diferente a cada vez), no mesmo lote dos filhos; a nota dele passa a ser a média.
            std::vector<Individual> rev;  // cópias perturbadas dos pais
            std::vector<size_t> revOf;    // índice do pai em pop_
            if (reeval) {
                for (size_t i = 0; i < pop_.size(); ++i) {
                    const Individual& p = pop_[i];
                    if (trackMode ? p.dead : !p.valid) continue;             // inválido (exato): continua inválido; com pista, só o corpo inviável
                    if (cfg_.reevalMax > 0 && p.nEval >= cfg_.reevalMax) continue;  // já tem avaliações demais
                    Individual t;
                    t.genome = p.genome;
                    // Com pista por geração a fonte de variação é a PISTA: a frequência fica exata.
                    if (!trackMode) t.genome.frequency *= 1.0 + reevalPerturbation(cfg_.seed, p.id, p.nEval);
                    t.id = p.id;
                    rev.push_back(std::move(t));
                    revOf.push_back(i);
                }
            }
            evaluateNew(kids, reeval ? &rev : nullptr);
            // Nota BRUTA desta pista de cada simulado (inválida = 0) e, com --track-per-gen, a referência para o percentil.
            trackRef_.clear();
            if (trackMode && cfg_.trackNormalize) {
                for (const Individual& k : kids) if (!k.dead) trackRef_.push_back(k.valid ? k.fitness : 0.0);
                for (const Individual& r : rev) trackRef_.push_back(r.valid ? r.fitness : 0.0);
                std::sort(trackRef_.begin(), trackRef_.end());
                for (Individual& k : kids) {  // o filho começa com o percentil da 1ª pista (sumFit/fitness eram a nota bruta)
                    k.sumFit = k.fitness = k.dead ? 0.0 : percentileOf(trackRef_, k.valid ? k.fitness : 0.0, true);
                }
            }
            for (size_t j = 0; j < rev.size(); ++j) {
                Individual& p = pop_[revOf[j]];
                const double raw = rev[j].valid ? rev[j].fitness : 0.0;  // reavaliação inválida (anti-trapaça) vale 0
                p.sumRaw += raw;
                p.sumFit += trackMode && cfg_.trackNormalize ? percentileOf(trackRef_, raw, true) : raw;
                ++p.nEval;
                p.fitness = p.sumFit / static_cast<double>(p.nEval);
                ++reevaluations_;
            }
            // (4) Pareto entre pais + filhos + imigrantes (+ síntese, se --synth-mode pareto).
            std::vector<Individual> pool = pop_;
            pool.insert(pool.end(), kids.begin(), kids.end());
            std::vector<Obj> o;
            for (const Individual& ind : pool) o.push_back(objOf(ind));
            const std::vector<int> keep = paretoSelect(o, mu, &frontSize);
            std::vector<Individual> next;
            for (int i : keep) next.push_back(pool[i]);
            pop_ = std::move(next);
            // (5) Operadores do professor.
            std::vector<int> idx(pop_.size());
            std::iota(idx.begin(), idx.end(), 0);
            std::stable_sort(idx.begin(), idx.end(), [&](int a, int b) { return pop_[a].fitness < pop_[b].fitness; });
            std::vector<Individual> fresh;
            std::vector<int> slots;
            if (cfg_.genocide && generation_ - lastGlobalImprovement_ >= cfg_.genocidePatience) {
                const int keepN = std::min<int>(cfg_.genocideKeep, static_cast<int>(pop_.size()));
                for (size_t r = 0; r + keepN < idx.size(); ++r) {
                    Individual f = makeRandom();
                    f.origin = "genocídio";
                    fresh.push_back(std::move(f));
                    slots.push_back(idx[r]);
                }
                lastGlobalImprovement_ = generation_;
                mutationScale_ = 1.0;
                st.event = "genocidio";
            } else if (cfg_.predationSynthesis && cfg_.synthMode == SynthMode::Post && !idx.empty()) {
                Individual sy;
                sy.genome = synthesize();
                sy.id = nextId_++;
                sy.origin = "síntese";
                fresh.push_back(std::move(sy));
                slots.push_back(idx[0]);
            }
            if (!fresh.empty()) {
                evaluateNew(fresh);
                if (trackMode && cfg_.trackNormalize)  // entram na MESMA referência da pista da geração (como mais um simulado)
                    for (Individual& k : fresh)
                        k.sumFit = k.fitness = k.dead ? 0.0 : percentileOf(trackRef_, k.valid ? k.fitness : 0.0, false);
                for (size_t k = 0; k < fresh.size(); ++k) pop_[slots[k]] = fresh[k];
            }
        }
        // Estatísticas, melhor de todos e mutação variável (como no AG de espécies).
        std::vector<double> fit;
        for (const Individual& ind : pop_) fit.push_back(ind.fitness);
        std::sort(fit.begin(), fit.end());
        const Individual& b = best();
        if (trackMode) {
            // Recorde pelas pistas de VALIDAÇÃO (--track-per-gen). A nota de treino de uma geração não é comparável
            // com a de outra (a pista muda). Candidato = o melhor da geração (pela média acumulada); só é
            // validado se for um indivíduo NOVO no topo (cache por id) e válido. O recorde é a média das notas nas
            // pistas fixas de validação (inválida = 0); aceito se superar o recorde vigente. Registro: audit.csv.
            bool improved = false;
            if (!b.dead && !validated_.count(b.id)) {
                validated_.insert(b.id);
                AuditRecord ar;
                ar.generation = generation_;
                ar.id = b.id;
                ar.gpuFitness = b.fitness;  // aqui: a nota de treino (média acumulada) do candidato
                ar.recordBefore = bestSoFar_;
                ar.cpuValues = validateOnTracks(b);
                double sum = 0.0;
                for (double v : ar.cpuValues) sum += v;
                ar.mean = sum / static_cast<double>(ar.cpuValues.size());
                ar.accepted = ar.mean > bestSoFar_ + 1e-9;
                st.audits.push_back(ar);
                if (ar.accepted) {
                    bestSoFar_ = ar.mean;
                    bestEver_ = b;
                    bestEver_.robust = ar.mean;
                    improved = true;
                } else {
                    ++st.robustRejected;
                }
            }
            if (improved) {
                lastGlobalImprovement_ = generation_;
                if (cfg_.variableMutation) mutationScale_ = 1.0;
            } else if (cfg_.variableMutation && (generation_ - lastGlobalImprovement_) % cfg_.varMutPatience == 0 &&
                       generation_ != lastGlobalImprovement_) {
                mutationScale_ = std::min(cfg_.varMutMax, mutationScale_ * cfg_.varMutFactor);
            }
            st.robustRecord = bestSoFar_;
        } else if (cfg_.robustRecordK <= 0) {
            // Comportamento original: o recorde é a nota (GPU ou CPU) de uma avaliação só.
            if (b.fitness > bestSoFar_ + 1e-9) {
                bestSoFar_ = b.fitness;
                bestEver_ = b;
                lastGlobalImprovement_ = generation_;
                if (cfg_.variableMutation) mutationScale_ = 1.0;
            } else if (cfg_.variableMutation && (generation_ - lastGlobalImprovement_) % cfg_.varMutPatience == 0 &&
                       generation_ != lastGlobalImprovement_) {
                mutationScale_ = std::min(cfg_.varMutMax, mutationScale_ * cfg_.varMutFactor);
            }
        } else {
            // Recorde ROBUSTO (--robust-record K). Candidatos = indivíduos cuja nota do avaliador
            // da população supera o recorde robusto vigente e que ainda não foram auditados, do
            // melhor para o pior. Cada um é reavaliado na CPU K vezes; vale a média. Para no
            // primeiro aceito (mean > recorde): ele vira o recorde, zera a estagnação (genocídio
            // e mutação variável) e os demais candidatos, se ainda superarem o novo recorde,
            // são auditados nas gerações seguintes. Rejeitados nunca são auditados de novo.
            std::vector<int> order(pop_.size());
            std::iota(order.begin(), order.end(), 0);
            std::stable_sort(order.begin(), order.end(), [&](int a, int c) { return pop_[a].fitness > pop_[c].fitness; });
            bool improved = false;
            for (int i : order) {
                const Individual& c = pop_[i];
                if (c.fitness <= bestSoFar_ + 1e-9) break;  // ordenado: ninguém mais pode superar o recorde
                if (audited_.count(c.id)) continue;
                audited_.insert(c.id);
                AuditRecord ar;
                ar.generation = generation_;
                ar.id = c.id;
                ar.gpuFitness = c.fitness;
                ar.recordBefore = bestSoFar_;
                ar.cpuValues = robustNotes(c, cfg_, cfg_.robustThreads > 0 ? cfg_.robustThreads : cfg_.threads);
                // (as K simulações da auditoria NÃO entram em `evaluations_`: essa coluna é o
                // orçamento da população e tem de ser igual entre os braços; ver audit.csv.)
                double sum = 0.0;
                for (double v : ar.cpuValues) sum += v;
                ar.mean = sum / static_cast<double>(ar.cpuValues.size());
                ar.accepted = ar.mean > bestSoFar_ + 1e-9;
                st.audits.push_back(ar);
                if (ar.accepted) {
                    bestSoFar_ = ar.mean;
                    bestEver_ = c;
                    bestEver_.robust = ar.mean;
                    improved = true;
                    break;
                }
                ++st.robustRejected;
            }
            if (improved) {
                lastGlobalImprovement_ = generation_;
                if (cfg_.variableMutation) mutationScale_ = 1.0;
            } else if (cfg_.variableMutation && (generation_ - lastGlobalImprovement_) % cfg_.varMutPatience == 0 &&
                       generation_ != lastGlobalImprovement_) {
                mutationScale_ = std::min(cfg_.varMutMax, mutationScale_ * cfg_.varMutFactor);
            }
            st.robustRecord = bestSoFar_;
        }
        {   // Formas distintas na população (silhuetas e corpos completos): medem a diversidade.
            std::set<uint64_t> sil, bod;
            for (const Individual& ind : pop_) { sil.insert(ind.silhouetteHash); bod.insert(ind.bodyHash); }
            st.silhouettes = static_cast<int>(sil.size());
            st.bodies = static_cast<int>(bod.size());
        }
        st.best = fit.back();
        st.mean = std::accumulate(fit.begin(), fit.end(), 0.0) / fit.size();
        st.median = fit[fit.size() / 2];
        st.species = frontSize;  // no AFPO: tamanho da frente de Pareto
        st.bestDistance = b.metrics.fitness;
        st.bestVoxels = b.voxels;
        st.bestMuscles = b.muscles;
        st.bestHidden = b.genome.hiddenCount();
        st.bestConns = b.genome.enabledConnCount();
        st.bestAge = b.age;
        st.bestEnergy = b.energy;
        st.mutationScale = mutationScale_;
        st.compatThreshold = 0.0;
        st.evaluations = evaluations_;
        if (reeval) {
            st.reevaluations = reevaluations_;
            st.bestNEval = b.nEval;
            st.bestFirst = b.firstFitness;
            double sumN = 0.0;
            for (const Individual& ind : pop_) sumN += ind.nEval;
            st.meanNEval = sumN / static_cast<double>(pop_.size());
            st.bestRawMean = b.sumRaw / static_cast<double>(b.nEval);
            st.invalidSims = invalidSims_;
            st.spikeSims = spikeSims_;
            st.invNan = invNan_; st.invExplosion = invExplosion_; st.invCom = invCom_;
            st.invVoxel = invVoxel_; st.invNoBody = invNoBody_; st.invOther = invOther_;
        }
        st.seconds = secondsOffset_ + std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        seconds_ = st.seconds;
        onGeneration(st, *this);
    }
}

}  // namespace genese
