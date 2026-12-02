// =============================================================================
// stage.cpp — Evolução incremental: leitura da população de origem e montagem da geração 0 da etapa (ver stage.hpp)
// -----------------------------------------------------------------------------
// Na evolução incremental (docs/PLANO_INCREMENTAL_2026-11-29.md) cada etapa começa da população
// FINAL da anterior (`--init-pop`), em vez de sorteios novos. Este arquivo lê essa população,
// confere que ela é coerente (ids, registro de inovações, cérebros) e a transforma na geração 0
// da etapa, aplicando a transição de cérebro. Também traz as ferramentas do corpo travado
// (`--freeze-body`): a chave de corpo, o maior grupo de corpos idênticos e a cópia da parte de corpo.
// =============================================================================
#include "stage.hpp"

#include "../control/brain.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <set>

namespace genese {

namespace {

/// Número que vem depois da chave `"nome":` no TRECHO de chaves da linha (antes de "genome":). `found` diz se a chave existe.
double numberAfter(const std::string& head, const char* key, bool* found) {
    const std::string k = std::string("\"") + key + "\":";
    const size_t p = head.find(k);
    if (found) *found = p != std::string::npos;
    return p == std::string::npos ? 0.0 : std::atof(head.c_str() + p + k.size());
}

}  // namespace

// Lê um arquivo de população (população salva ou best.jsonl de outra rodada) como lista de StageRecord.
bool readStageRecords(const std::string& path, std::vector<StageRecord>& out, std::string* err) {
    std::ifstream f(path);
    if (!f) { if (err) *err = "não abriu " + path; return false; }
    return readStageRecordsFrom(f, path, out, err);
}

// O mesmo, sobre um fluxo já aberto (os testes usam um texto sintético). Cada linha precisa de "id" e "genome";
// a nota de origem é o `rawMean` (ou, na falta dele, o `fitness`). Recusa linha malformada com mensagem.
bool readStageRecordsFrom(std::istream& f, const std::string& path, std::vector<StageRecord>& out, std::string* err) {
    auto fail = [&](const std::string& m) { if (err) *err = m; return false; };
    out.clear();
    std::string line;
    int lineNo = 0;
    while (std::getline(f, line)) {
        ++lineNo;
        if (line.find_first_not_of(" \t\r\n") == std::string::npos) continue;
        const size_t gp = line.find("\"genome\":");
        if (gp == std::string::npos) return fail(path + ": linha " + std::to_string(lineNo) + " sem \"genome\":");
        const std::string head = line.substr(0, gp);  // as chaves vêm ANTES de "genome" (população gravada por genese-evolve)
        StageRecord r;
        bool hasId = false, hasRaw = false;
        r.id = static_cast<int>(numberAfter(head, "id", &hasId));
        if (!hasId) return fail(path + ": linha " + std::to_string(lineNo) + " sem \"id\":");
        r.rawMean = numberAfter(head, "rawMean", &hasRaw);
        if (!hasRaw) r.rawMean = numberAfter(head, "fitness", nullptr);
        numberAfter(head, "bornGen", &r.trackRun);
        if (!Genome::fromJson(line.substr(gp + 9), r.genome))
            return fail(path + ": genoma ilegível na linha " + std::to_string(lineNo) + " (id " + std::to_string(r.id) + ")");
        out.push_back(std::move(r));
    }
    if (out.empty()) return fail(path + ": nenhum indivíduo");
    return true;
}

// Monta a geração 0 da etapa a partir da população de origem. Confere: tamanho = --pop, ids únicos, registro
// de inovações coerente (um par entrada→saída por inovação) e cérebros todos no mesmo estado. Aplica a transição
// de cérebro (cérebro mudo se não havia; brainRelease se havia) e troca cada corpo inviável por uma cópia do
// indivíduo vivo de maior `rawMean` (id novo, origem "cópia (etapa)"). Todos entram com idade 0 e são reavaliados.
bool buildStagePopulation(const std::vector<StageRecord>& records, const EvoConfig& cfg, StagePopulation& out, std::string* err) {
    auto fail = [&](const std::string& m) { if (err) *err = m; return false; };
    const int n = static_cast<int>(records.size());
    if (n != cfg.populationSize)
        return fail("--init-pop tem " + std::to_string(n) + " indivíduos, mas --pop é " + std::to_string(cfg.populationSize));

    // Ids únicos e o maior id (os ids novos das cópias começam acima dele).
    std::set<int> ids;
    int maxId = -1;
    for (const StageRecord& r : records) {
        if (!ids.insert(r.id).second) return fail("id repetido no arquivo: " + std::to_string(r.id));
        maxId = std::max(maxId, r.id);
    }

    // Registro de inovações do arquivo: o rastreador novo (InnovationTracker::reserveFor) guarda UMA inovação por par (entrada, saída)
    // e UM par por inovação. Se o arquivo violar isso, as mutações de ritmo poderiam colidir com o corpo (o defeito do CF de 27/11).
    {
        std::map<std::pair<int, int>, int> innovOfPair;
        std::map<int, std::pair<int, int>> pairOfInnov;
        for (const StageRecord& r : records)
            for (const ConnGene& c : r.genome.conns) {
                const std::pair<int, int> pr{c.in, c.out};
                auto a = innovOfPair.emplace(pr, c.innov);
                if (!a.second && a.first->second != c.innov)
                    return fail("registro de inovações inconsistente: o par " + std::to_string(c.in) + "->" + std::to_string(c.out) +
                                " tem as inovações " + std::to_string(a.first->second) + " e " + std::to_string(c.innov));
                auto b = pairOfInnov.emplace(c.innov, pr);
                if (!b.second && b.first->second != pr)
                    return fail("registro de inovações inconsistente: a inovação " + std::to_string(c.innov) + " liga pares diferentes");
            }
    }

    // O CÉREBRO: o arquivo inteiro tem de estar no MESMO estado (todos sem cérebro, ou todos com o mesmo nível de máscara), e a transição
    // para a máscara da etapa só pode LIBERAR (ver brainRelease). Sem --brain na etapa, o arquivo não pode ter cérebro.
    const bool fileBrain = records[0].genome.hasBrain();
    int fromLevel = 0;
    for (const StageRecord& r : records) {
        if (r.genome.hasBrain() != fileBrain) return fail("o arquivo mistura genomas com e sem cérebro");
        if (r.genome.hasBrain()) {
            const int lv = brainMaskLevel(r.genome.brainSpec);
            if (&r == &records[0]) fromLevel = lv;
            else if (lv != fromLevel) return fail("o arquivo mistura cérebros com máscaras diferentes");
        }
    }
    if (fileBrain && !cfg.brainOn) return fail("o arquivo tem genomas COM cérebro: passe --brain (a etapa seguinte não pode jogar o cérebro fora)");
    const std::string fromName = fileBrain ? brainMaskName(fromLevel) : "nobrain";
    const std::string toName = cfg.brainOn ? brainMaskName(brainMaskLevel(cfg.brainSpec)) : "nobrain";
    if (cfg.brainOn) {
        const char* chk = cfg.brainSpec.check();
        if (*chk) return fail(chk);
    }

    // Viabilidade pelo corpo que a EXPRESSÃO do genoma desenha com o piso da rodada (a mesma conta de Evolution::evaluateOne).
    std::vector<bool> viable(n, false);
    int best = -1;  // o vivo de maior rawMean (empate: o primeiro do arquivo)
    for (int i = 0; i < n; ++i) {
        const VoxelGrid g = expressBody(records[i].genome, cfg.body);
        viable[i] = g.countFilled() > 0 && g.count(Material::Muscle) > 0;
        if (viable[i] && (best < 0 || records[i].rawMean > records[best].rawMean)) best = i;
    }
    if (best < 0) return fail("nenhum corpo viável no arquivo de origem");

    out = StagePopulation();
    out.release = fromName + "->" + toName;
    out.fromTrackRun = records[0].trackRun;
    for (const StageRecord& r : records) if (r.trackRun != out.fromTrackRun) return fail("o arquivo mistura linhas de rodada em pista e de rodada comum");
    int nextId = maxId + 1;
    for (int i = 0; i < n; ++i) {
        const StageRecord& src = records[viable[i] ? i : best];
        Individual ind;
        ind.genome = src.genome;
        out.fileGenomes.push_back(src.genome);
        ind.age = 0;
        ind.evaluated = false;  // todos são reavaliados na pista da geração 0
        if (viable[i]) {
            ind.id = records[i].id;
            ind.origin = "herdado";
            ind.parentId = records[i].id;  // costura a linhagem entre as etapas
        } else {
            ind.id = nextId++;
            ind.origin = "cópia (etapa)";
            ind.parentId = src.id;
            ++out.replaced;
        }
        // Transição de cérebro: sem cérebro → cérebro MUDO (camada de saída em zero, o resto Xavier do fluxo = id, como um indivíduo novo;
        // o bicho é bit a bit o cego); com cérebro → liberar as entradas (as colunas novas em zero). O fluxo é o id DO INDIVÍDUO NOVO.
        if (cfg.brainOn) {
            if (!ind.genome.hasBrain()) {
                ind.genome.brainSpec = cfg.brainSpec;
                brainInit(cfg.brainSpec, ind.genome.brain, cfg.seed, static_cast<uint64_t>(ind.id));
            } else {
                const std::string e = brainRelease(ind.genome.brainSpec, cfg.brainSpec, ind.genome.brain, cfg.seed, static_cast<uint64_t>(ind.id));
                if (!e.empty()) return fail("indivíduo " + std::to_string(ind.id) + ": " + e);
                ind.genome.brainSpec = cfg.brainSpec;
            }
        }
        out.pop.push_back(std::move(ind));
    }
    out.nextId = nextId;
    return true;
}

// Chave textual do CORPO de um genoma: os nós ocultos e as ligações que chegam a nós da parte de corpo,
// com os pesos em 17 dígitos. Dois genomas com a mesma chave expressam o mesmo corpo.
std::string bodyKey(const Genome& g) {
    std::string k;
    char buf[96];
    for (const NodeGene& n : g.nodes)
        if (n.type == NodeType::Hidden && n.part == kBodyPart) {
            std::snprintf(buf, sizeof buf, "n%d,%d;", n.id, static_cast<int>(n.act));
            k += buf;
        }
    for (const ConnGene& c : g.conns) {
        const NodeGene* o = g.node(c.out);
        if (!o || o->part != kBodyPart) continue;  // só as ligações que chegam a um nó de corpo (saídas de corpo ou ocultos de corpo)
        std::snprintf(buf, sizeof buf, "c%d,%d,%.17g,%d,%d;", c.in, c.out, c.weight, c.enabled ? 1 : 0, c.innov);
        k += buf;
    }
    return k;
}

// Agrupa a população por bodyKey e devolve os índices do maior grupo (empate: o grupo de menor id mínimo).
// Usado pela síntese por grupo do corpo travado. std::map garante a ordem de iteração fixa.
std::vector<int> largestBodyGroup(const std::vector<Individual>& pop) {
    // chave do corpo → índices (std::map: ordem de iteração fixa)
    std::map<std::string, std::vector<int>> groups;
    for (size_t i = 0; i < pop.size(); ++i) groups[bodyKey(pop[i].genome)].push_back(static_cast<int>(i));
    const std::vector<int>* best = nullptr;
    int bestMinId = 0;
    for (const auto& kv : groups) {
        int minId = pop[kv.second[0]].id;
        for (int i : kv.second) minId = std::min(minId, pop[i].id);
        if (!best || kv.second.size() > best->size() || (kv.second.size() == best->size() && minId < bestMinId)) {
            best = &kv.second;
            bestMinId = minId;
        }
    }
    return best ? *best : std::vector<int>();
}

// Copia a parte de CORPO do genoma `src` para `dst`, mantendo o ritmo (e o cérebro) de `dst`. Nós e ligações
// voltam ordenados por id e por nº de inovação, a ordem canônica do genoma.
void copyBodyPart(const Genome& src, Genome& dst) {
    auto isBodyOut = [](const Genome& g, const ConnGene& c) { const NodeGene* o = g.node(c.out); return o && o->part == kBodyPart; };
    auto isBodyHidden = [](const NodeGene& n) { return n.type == NodeType::Hidden && n.part == kBodyPart; };
    std::vector<NodeGene> nodes;
    for (const NodeGene& n : dst.nodes) if (!isBodyHidden(n)) nodes.push_back(n);
    for (const NodeGene& n : src.nodes) if (isBodyHidden(n)) nodes.push_back(n);
    std::sort(nodes.begin(), nodes.end(), [](const NodeGene& a, const NodeGene& b) { return a.id < b.id; });
    std::vector<ConnGene> conns;
    for (const ConnGene& c : dst.conns) if (!isBodyOut(dst, c)) conns.push_back(c);
    for (const ConnGene& c : src.conns) if (isBodyOut(src, c)) conns.push_back(c);
    std::sort(conns.begin(), conns.end(), [](const ConnGene& a, const ConnGene& b) { return a.innov < b.innov; });
    dst.nodes = std::move(nodes);
    dst.conns = std::move(conns);
}

}  // namespace genese
