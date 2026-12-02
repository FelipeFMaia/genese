// =============================================================================
// genese-mutstats — O que uma mutação faz com o CORPO? (medição, sem física)
// -----------------------------------------------------------------------------
// Pergunta (ver docs/ESTUDO_EVOSORO.md §2.3): quantas das nossas mutações geram
// um filho IDÊNTICO ao pai? Cada filho assim custa uma simulação inteira (4 a 5 s
// em 10³) para avaliar de novo o mesmo bicho. O evosoro repete a mutação até o
// corpo mudar; nós não.
//
// Também mede o OUTRO extremo: mutações que mudam o corpo inteiro. Se o filho não
// se parece com o pai, a evolução perde a "herança" e vira sorteio.
//
// Para cada pai, gera vários filhos e classifica cada um:
//   inválido     → corpo vazio ou sem músculo (seria descartado sem simular)
//   clone        → mesmos materiais, mesmas fases dos músculos, mesmos genes
//                  globais: simular de novo é desperdício puro
//   só ritmo     → mesmo corpo, mas a fase de algum músculo, a frequência ou a
//                  força mudou (o "cérebro" mudou, o corpo não)
//   corpo mudou  → algum voxel mudou de material. Medimos QUANTO mudou:
//                  d = células que mudaram ÷ células ocupadas no pai OU no filho
//                  (0 = igual, 1 = nada em comum)
//
// Pais de dois tipos:
//   aleatórios: genomas recém-criados (como no início de uma rodada)
//   arquivo:    as elites de um zoológico (redes já evoluídas)
//
// E dois modos de mutação:
//   "antiga": o estilo Classic (todas as chances de MutationRates juntas)
//   um operador por vez: só pesos, só ligação nova, só nó novo, etc.
//   "UM peso": emulação da mutação de peso do evosoro
//   "NOVA": a mutação atual de verdade (varyGenome, estilo Small, com piso)
//
// Uso: genese-mutstats [--grid 10] [--parents 200] [--children 20] [--seed 1]
//                      [--archive runs/zooB/archive.json] [--floor 0.25]
//
// Modo --occupancy (calibração do limiar da proteção do estreante do AFPO, `--protect-threshold`;
// docs/AUDITORIA_CONSENSO_2026-11-12.md §3): usa a mutação ATUAL do AFPO (varyGenomeSeparated:
// estilo small, genoma separado em corpo e ritmo, piso de tamanho --floor, padrão 0,10) e mede,
// em cada MUTAÇÃO DE CORPO, a fração de células da grade cuja OCUPAÇÃO mudou (voxel que
// apareceu ou sumiu; troca de material NÃO conta), igual ao que o AFPO usa para decidir se a
// idade zera. Imprime p50, p75 e p90 (o limiar sugerido é o p75). Pais: genomas separados
// aleatórios e, com --pop-file runs/X/population.jsonl, os de uma população final evoluída.
//   genese-mutstats --occupancy [--grid 10] [--parents 200] [--children 40] [--floor 0.10]
//                   [--pop-file runs/M_plains_s7/population.jsonl]
// =============================================================================
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "genome/cppn.hpp"

using namespace genese;

namespace {

/// Contadores de um experimento (um tipo de pai × um modo de mutação).
struct Tally {
    int total = 0, invalid = 0, clone = 0, rhythmOnly = 0, bodyChanged = 0;
    int belowFloor = 0;          ///< filhos válidos abaixo do piso de tamanho
    std::vector<double> d;       ///< quanto o corpo mudou (só "corpo mudou")
};

/// Compara pai e filho e devolve a categoria (atualiza o contador).
void classify(const Genome& pg, const VoxelGrid& pb, const Genome& cg, const VoxelGrid& cb, int floorVoxels, Tally& t) {
    ++t.total;
    if (cb.countFilled() == 0 || cb.count(Material::Muscle) == 0) { ++t.invalid; return; }
    if (cb.countFilled() < floorVoxels) ++t.belowFloor;
    int diff = 0, uni = 0;
    bool phaseDiff = false;
    for (int i = 0; i < pb.size(); ++i) {
        const Material a = pb.materialAt(i), b = cb.materialAt(i);
        if (a != Material::Empty || b != Material::Empty) ++uni;
        if (a != b) ++diff;
        else if (a == Material::Muscle && pb.phaseAt(i) != cb.phaseAt(i)) phaseDiff = true;
    }
    if (diff > 0) {
        ++t.bodyChanged;
        t.d.push_back(static_cast<double>(diff) / std::max(1, uni));
        return;
    }
    const bool globalsDiff = pg.frequency != cg.frequency || pg.amplitude != cg.amplitude;
    if (phaseDiff || globalsDiff) ++t.rhythmOnly;
    else ++t.clone;
}

// Percentil q ∈ [0, 1] de um vetor (posto mais próximo; copia e ordena).
double percentile(std::vector<double> v, double q) {
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    const size_t k = std::min(v.size() - 1, static_cast<size_t>(q * (v.size() - 1) + 0.5));
    return v[k];
}

// Imprime uma linha da tabela: % de filhos inválidos, clones, só-ritmo e com corpo mudado; a distribuição do
// tamanho da mudança (< 5%, 5 a 20%, > 20% das células) e a mediana e o p90.
void printRow(const char* label, const Tally& t) {
    auto pct = [&](int n) { return 100.0 * n / std::max(1, t.total); };
    int small = 0, mid = 0, big = 0;
    for (double x : t.d) (x < 0.05 ? small : (x <= 0.20 ? mid : big))++;
    const double nb = std::max<size_t>(1, t.d.size());
    std::printf("  %-18s %6.1f%% %6.1f%% %6.1f%% %6.1f%% | %5.1f%% %5.1f%% %5.1f%% | mediana %4.1f%%  p90 %4.1f%%\n", label,
                pct(t.invalid), pct(t.clone), pct(t.rhythmOnly), pct(t.bodyChanged), 100.0 * small / nb, 100.0 * mid / nb,
                100.0 * big / nb, 100.0 * percentile(t.d, 0.5), 100.0 * percentile(t.d, 0.9));
}

/// Lê os genomas de um archive.json (uma elite por linha, campo "genome").
std::vector<Genome> loadArchive(const std::string& path) {
    std::vector<Genome> out;
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
        const size_t gpos = line.find("\"genome\":");
        if (gpos == std::string::npos) continue;
        Genome g;
        if (Genome::fromJson(line.substr(gpos + 9), g)) out.push_back(g);
    }
    return out;
}

/// Os genomas do arquivo vieram de outra rodada, com outra numeração de nós e de
/// inovações. Para que as mutações aqui não criem ids repetidos, "gastamos" os
/// números do registro até passar do maior id existente (chaves negativas que
/// nunca coincidem com conexões reais).
void advanceTracker(InnovationTracker& tr, const std::vector<Genome>& gs) {
    int maxNode = 0, maxInnov = 0;
    for (const Genome& g : gs) {
        for (const NodeGene& n : g.nodes) maxNode = std::max(maxNode, n.id);
        for (const ConnGene& c : g.conns) maxInnov = std::max(maxInnov, c.innov);
    }
    for (int k = 1; tr.nextNodeId() <= maxNode; ++k) tr.splitNode(-k);
    for (int k = 1; tr.connInnov(-k, -k) < maxInnov; ++k) {}
}

/// Calibração da ocupação mudada nas mutações de corpo do AFPO (ver cabeçalho, --occupancy).
void occupancyStudy(int grid, int parents, int children, uint64_t seed, double floorFrac, const std::string& popFile) {
    BodySpec spec;
    spec.resolution = grid;
    spec.minFill = floorFrac;
    const MutationRates rates;  // a mutação atual: estilo Small
    Rng rng(seed, 13u);
    InnovationTracker tracker;
    std::vector<Genome> evolved;
    if (!popFile.empty()) evolved = loadArchive(popFile);
    advanceTracker(tracker, evolved);
    std::vector<Genome> randomParents;
    for (int p = 0; p < parents; ++p)
        randomParents.push_back(randomViableGenome(rng, tracker, 3, false, spec, true));  // separado, como no AFPO

    std::printf("Grade %d³ (%d células), mutação atual (small, separada), piso de tamanho %.0f%%, escala 1,0.\n"
                "Medida: fração das %d células cuja OCUPAÇÃO mudou, nas mutações de CORPO.\n\n", grid, grid * grid * grid,
                100 * floorFrac, grid * grid * grid);
    struct Pool { const char* name; std::vector<Genome>* g; };
    std::vector<double> allOcc;
    for (Pool pool : {Pool{"PAIS ALEATÓRIOS (separados)", &randomParents}, Pool{"PAIS = POPULAÇÃO EVOLUÍDA", &evolved}}) {
        if (pool.g->empty()) continue;
        std::vector<double> occ;
        int bodyMut = 0, total = 0;
        for (const Genome& pg : *pool.g) {
            if (!viableBody(expressBody(pg, spec))) continue;
            for (int c = 0; c < children; ++c) {
                bool bodyChanged = false;
                double o = 0.0;
                varyGenomeSeparated(pg, spec, rng, tracker, rates, 1.0, &bodyChanged, nullptr, &o);
                ++total;
                if (bodyChanged) { ++bodyMut; occ.push_back(o); allOcc.push_back(o); }
            }
        }
        int zero = 0, above[3] = {0, 0, 0};
        const double lim[3] = {0.02, 0.05, 0.20};
        for (double o : occ) {
            if (o == 0.0) ++zero;
            for (int k = 0; k < 3; ++k) if (o > lim[k]) ++above[k];
        }
        const double nb = std::max<size_t>(1, occ.size());
        std::printf("%s: %zu pais, %d filhos, %d mutações de corpo\n", pool.name, pool.g->size(), total, bodyMut);
        std::printf("  ocupação mudada: p50 = %.4f  p75 = %.4f  p90 = %.4f  (max %.4f)\n", percentile(occ, 0.5),
                    percentile(occ, 0.75), percentile(occ, 0.9), percentile(occ, 1.0));
        std::printf("  só troca de material (ocupação igual): %.1f%%; > 2%%: %.1f%%; > 5%%: %.1f%%; > 20%%: %.1f%%\n",
                    100.0 * zero / nb, 100.0 * above[0] / nb, 100.0 * above[1] / nb, 100.0 * above[2] / nb);
        std::vector<double> changed;  // só as que mudaram a silhueta (ocupação > 0)
        for (double o : occ) if (o > 0.0) changed.push_back(o);
        std::printf("  entre as que mudaram a silhueta (%zu): p50 = %.4f  p75 = %.4f  p90 = %.4f\n\n", changed.size(),
                    percentile(changed, 0.5), percentile(changed, 0.75), percentile(changed, 0.9));
    }
    std::printf("TODAS as mutações de corpo juntas (%zu): p50 = %.4f  p75 = %.4f  p90 = %.4f\n", allOcc.size(),
                percentile(allOcc, 0.5), percentile(allOcc, 0.75), percentile(allOcc, 0.9));
    std::vector<double> allChanged;
    for (double o : allOcc) if (o > 0.0) allChanged.push_back(o);
    std::printf("Só as que mudaram a silhueta (%zu): p50 = %.4f  p75 = %.4f  p90 = %.4f\n", allChanged.size(),
                percentile(allChanged, 0.5), percentile(allChanged, 0.75), percentile(allChanged, 0.9));
}

}  // namespace

// Ponto de entrada: sorteia pais, aplica as mutações (estilos classic e small), expressa pai e filho e tabula quantos
// filhos são inválidos, clones, só-ritmo ou com o corpo mudado, e o tamanho da mudança. Sem física.
int main(int argc, char** argv) {
    int grid = 10, parents = 200, children = 20;
    uint64_t seed = 1;
    double floorFrac = 0.25;
    std::string archive = "runs/zooB/archive.json", popFile;
    bool occupancy = false;
    bool floorGiven = false;
    for (int i = 1; i < argc; ++i) {
        const char* a = argv[i];
        auto next = [&]() { return i + 1 < argc ? argv[++i] : ""; };
        if (!std::strcmp(a, "--grid")) grid = std::atoi(next());
        else if (!std::strcmp(a, "--parents")) parents = std::atoi(next());
        else if (!std::strcmp(a, "--children")) children = std::atoi(next());
        else if (!std::strcmp(a, "--seed")) seed = std::strtoull(next(), nullptr, 10);
        else if (!std::strcmp(a, "--archive")) archive = next();
        else if (!std::strcmp(a, "--floor")) { floorFrac = std::atof(next()); floorGiven = true; }
        else if (!std::strcmp(a, "--occupancy")) occupancy = true;
        else if (!std::strcmp(a, "--pop-file")) popFile = next();
        else { std::fprintf(stderr, "opção desconhecida: %s\n", a); return 1; }
    }
    if (occupancy) {  // calibração do limiar de proteção: piso de 10% (o das rodadas atuais) por padrão
        occupancyStudy(grid, parents, children, seed, floorGiven ? floorFrac : 0.10, popFile);
        return 0;
    }
    // Corpos comparados SEM piso (para medir também os que ficariam abaixo dele).
    // A mutação nova (varyGenome) recebe a versão COM piso, como na evolução.
    BodySpec spec;
    spec.resolution = grid;
    spec.minFill = 0.0;
    BodySpec specFloor = spec;
    specFloor.minFill = floorFrac;
    const int floorVoxels = static_cast<int>(std::ceil(floorFrac * grid * grid * grid));

    // Modos de mutação: a "completa" de hoje e cada operador isolado (chance 1).
    // singleWeight: emula a mutação de peso do evosoro (UM peso habilitado, sorteado,
    // recebe + N(0; 0,5)), que não existe no nosso Genome::mutate.
    // vary: a mutação NOVA de verdade (varyGenome, estilo Small, com piso).
    struct Mode { const char* name; MutationRates r; bool singleWeight = false; bool vary = false; };
    std::vector<Mode> modes;
    MutationRates classic;
    classic.style = MutationStyle::Classic;
    modes.push_back({"antiga (classic)", classic});
    auto only = [](double MutationRates::*field) {
        MutationRates r;
        r.style = MutationStyle::Classic;
        r.weightPerturb = r.addConn = r.addNode = r.changeAct = r.toggleEnable = r.freqPerturb = 0.0;
        r.*field = 1.0;
        return r;
    };
    modes.push_back({"só pesos (todos)", only(&MutationRates::weightPerturb)});
    modes.push_back({"só ligação nova", only(&MutationRates::addConn)});
    modes.push_back({"só nó novo", only(&MutationRates::addNode)});
    modes.push_back({"só ativação", only(&MutationRates::changeAct)});
    modes.push_back({"só liga/desliga", only(&MutationRates::toggleEnable)});
    modes.push_back({"só freq./força", only(&MutationRates::freqPerturb)});
    modes.push_back({"UM peso (evosoro)", MutationRates{}, true});
    modes.push_back({"NOVA (varyGenome)", MutationRates{}, false, true});

    // Pais.
    Rng rng(seed, 11u);
    InnovationTracker tracker;
    std::vector<Genome> randomParents, archiveParents = loadArchive(archive);
    advanceTracker(tracker, archiveParents);
    for (int p = 0; p < parents; ++p)
        randomParents.push_back(Genome::random(rng, tracker, static_cast<int>(rng.below(4)), true));  // 0..3 nós, como hoje

    std::printf("Grade %d³ (%d células). Piso de tamanho testado: %.0f%% = %d voxels. %d filhos por pai.\n\n", grid,
                grid * grid * grid, 100 * floorFrac, floorVoxels, children);

    struct Pool { const char* name; std::vector<Genome>* g; };
    for (Pool pool : {Pool{"PAIS ALEATÓRIOS", &randomParents}, Pool{"PAIS = ELITES DO ARQUIVO", &archiveParents}}) {
        // Pais válidos (com corpo e músculo) e o tamanho deles.
        std::vector<std::pair<Genome, VoxelGrid>> valid;
        int below = 0;
        std::vector<double> fills;
        for (const Genome& g : *pool.g) {
            VoxelGrid b = expressBody(g, spec);
            if (b.countFilled() == 0 || b.count(Material::Muscle) == 0) continue;
            fills.push_back(static_cast<double>(b.countFilled()) / b.size());
            if (b.countFilled() < floorVoxels) ++below;
            valid.push_back({g, std::move(b)});
        }
        std::printf("%s: %zu de %zu válidos. Ocupação da grade: mediana %.0f%%, p10 %.0f%%, p90 %.0f%%. "
                    "Abaixo do piso: %d (%.0f%%)\n",
                    pool.name, valid.size(), pool.g->size(), 100 * percentile(fills, 0.5), 100 * percentile(fills, 0.1),
                    100 * percentile(fills, 0.9), below, 100.0 * below / std::max<size_t>(1, valid.size()));
        if (valid.empty()) { std::printf("\n"); continue; }
        std::printf("  %-18s %7s %7s %7s %7s | quanto o corpo mudou (só 'corpo mudou')\n", "mutação", "inválid",
                    "clone", "ritmo", "corpo");
        std::printf("  %-18s %7s %7s %7s %7s | %6s %6s %6s\n", "", "", "", "", "", "<5%", "5-20%", ">20%");
        for (const Mode& m : modes) {
            Tally t;
            std::vector<double> tries;
            for (const auto& [pg, pb] : valid)
                for (int c = 0; c < children; ++c) {
                    Genome cg = pg;
                    if (m.vary) {
                        int nt = 0;
                        cg = varyGenome(pg, specFloor, rng, tracker, m.r, 1.0, &nt);
                        tries.push_back(nt);
                    } else if (m.singleWeight) {
                        std::vector<int> on;
                        for (size_t k = 0; k < cg.conns.size(); ++k)
                            if (cg.conns[k].enabled) on.push_back(static_cast<int>(k));
                        if (!on.empty()) {
                            double& w = cg.conns[on[rng.below(static_cast<uint32_t>(on.size()))]].weight;
                            w = std::max(-6.0, std::min(6.0, w + rng.normal(0.0, 0.5)));  // mesmo limite de cppn.cpp
                        }
                    } else {
                        cg.mutate(rng, tracker, m.r, 1.0);
                    }
                    classify(pg, pb, cg, expressBody(cg, spec), floorVoxels, t);
                }
            printRow(m.name, t);
            if (!tries.empty())
                std::printf("  %-18s tentativas por filho: mediana %.0f, p90 %.0f, máximo %.0f\n", "", percentile(tries, 0.5),
                            percentile(tries, 0.9), percentile(tries, 1.0));
        }
        std::printf("\n");
    }
    return 0;
}
