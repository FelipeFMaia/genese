// =============================================================================
// genese-reeval — Reavaliação NA CPU, com K notas por indivíduo, das populações salvas
// de uma rodada (régua S2 e S3 do E2; docs/AUDITORIA_E2_2026-11-12.md, §5.2).
// -----------------------------------------------------------------------------
// Por que existe: a evolução na GPU (float) escolhe os melhores pela nota da GPU, que
// superestima as elites ("maldição do vencedor") e é caótica: um deslocamento de ~1 mm no
// corpo pode mudar a nota de 2 m para 29 m. A régua do E2 pede, por isso, a distância
// CONFIRMADA: cada indivíduo é reavaliado na CPU (double, a referência que bate com o WASM)
// com K = 10 notas, usando EXATAMENTE a função da evolução, `Evolution::robustNotes`:
// a avaliação exata + K−1 avaliações com o corpo deslocado em x/z por ~1 mm (translações
// de semente PCG32 fixa por k). A nota do indivíduo é a MÉDIA das K.
//
// Configuração: lida do `config.txt` da PRÓPRIA rodada (grade, mundo, duração, força do
// músculo, piso de tamanho, queda radial), para reavaliar o mesmo problema que a evolução
// resolveu. O genoma vem completo nas linhas do .jsonl (inclusive a força e a simetria).
//
// Uso (da raiz do repositório; rode sempre com nice):
//   nice ./build/genese-reeval runs/E2_atual_s6 [runs/E2_puro_s6 ...] [opções]
//
//   --k N               notas por indivíduo (padrão 10)
//   --threads N         indivíduos reavaliados ao mesmo tempo (uma thread por indivíduo; padrão 2)
//   --nice N            prioridade (padrão 10; 0 = não mexe)
//   --budget B          orçamento de avaliações que define g_B (padrão 12999)
//   --gens SPEC         que populações salvas usar (todas com geração <= g_B):
//                         near-gb  (padrão) só a mais próxima de g_B  -> régua S2
//                         all                todas                    -> candidatos da S3
//                         10,20,30           uma lista de gerações
//   --no-final          ignora population.jsonl (a população da última geração). Sem esta opção
//                       ele conta como a geração da última linha do log.csv (499), se <= g_B.
//   --dedupe-silhouette fica só 1 indivíduo por silhueta (o de maior nota registrada; empate: menor id)
//   --top N             depois da deduplicação, só os N de maior nota registrada (pré-filtro de custo)
//   --rank-by ARQ       ordena (e filtra) pelos resultados de um CSV anterior da mesma rodada (ARQ dentro de
//                       runs/<rodada>/, ex.: s3_k1.csv): fica só quem estava nele, do maior para o menor `media`.
//                       Permite DOIS ESTÁGIOS baratos na S3: todas as silhuetas com K = 1 e depois K = 10 só nas melhores
//   --ids a,b,c         só estes ids (útil para testes)
//   --limit N           só os N primeiros (testes e medições de tempo)
//   --perturb MODO      como as notas k = 1..K-1 são perturbadas (k = 0 é sempre a avaliação exata):
//                         translate (padrão) a MESMA de Evolution::robustNotes: translação rígida de ~1 mm em x/z. Só
//                                   muda o arredondamento (~1e-16): em muitos corpos as K notas saem quase iguais
//                         freq      frequência do ritmo × (1 + d), |d| uniforme em [1e-9, 1e-8], sinal aleatório, PCG32
//                                   de semente fixa por k (freqPerturbation, neat.hpp). Perturbação de verdade: revela
//                                   corpos sensíveis (caóticos). Saída própria (s2f_kK.csv / s3f_kK.csv) com colunas a mais
//                                   (mediana, cv, frac_invalidos) e resumo com a mediana das médias (S2-f)
//   --feet              acrescenta "pés no chão" (uma avaliação extra da CPU por indivíduo; +10% de tempo)
//   --out NOME          arquivo de saída dentro da rodada (padrão s2_kK.csv, ou s3_kK.csv se --gens != near-gb)
//   --progress ARQ      arquivo de progresso, reescrito a cada indivíduo (padrão runs/reeval_progresso.txt)
//   --dry-run           só lista o que faria e estima o tempo (não simula nada)
//   --sec-per-sim S     CPU de uma simulação de 20 s para a estimativa do --dry-run (padrão 4, medido em 19/11/2026 na CPU livre: 3,9 s)
//
// RETOMÁVEL: o CSV de saída recebe uma linha por indivíduo, gravada e descarregada assim
// que ele termina; ao rodar de novo, os ids já presentes são pulados (linhas incompletas,
// de uma morte no meio da escrita, são descartadas). Pode interromper com Ctrl+C.
//
// Saídas (em runs/<rodada>/):
//   <out>          rodada, ger_pop, id, nota_registrada, n0..n(K-1), media, silhueta, voxels, musculos,
//                  ramificacao, altura_comprimento, casco6 [, pes_cpu]
//   <out sem .csv>_resumo.csv   uma linha: rodada, g_B, população usada, quantos, completo?, MAIOR MÉDIA, id
// n0 é a avaliação exata (a mesma de `confirmacao_cpu.csv`); n1..n(K-1) são as deslocadas.
// =============================================================================
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "body/shape_metrics.hpp"
#include "evo/neat.hpp"

using namespace genese;
namespace fs = std::filesystem;

namespace {

/// Um indivíduo lido de uma população salva.
struct Item {
    int gen = 0;            ///< geração da população de onde veio (a primeira em que aparece)
    int id = 0;
    double recorded = 0.0;  ///< nota registrada pela evolução (GPU): campo "distance"
    Genome genome;
    uint64_t silhouette = 0;
};

/// Uma rodada: configuração, g_B, e a lista de indivíduos a reavaliar.
struct RunJob {
    std::string dir, name;
    EvoConfig cfg;
    int gB = -1, lastGen = -1;
    std::vector<Item> items;
    std::vector<int> usedGens;   ///< gerações das populações usadas (para o resumo)
};

/// config.txt (chave=valor) -> mapa.
std::map<std::string, std::string> readConfigTxt(const std::string& path) {
    std::map<std::string, std::string> m;
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
        const size_t eq = line.find('=');
        if (eq != std::string::npos) m[line.substr(0, eq)] = line.substr(eq + 1);
    }
    return m;
}

/// Número no cabeçalho de uma linha jsonl (antes de "genome"): "chave":valor. NaN se faltar.
double numberField(const std::string& head, const char* key) {
    const std::string k = std::string("\"") + key + "\":";
    const size_t p = head.find(k);
    if (p == std::string::npos) return -1e300;
    return std::strtod(head.c_str() + p + k.size(), nullptr);
}

/// Lê log.csv: g_B = primeira geração com `evaluations` >= orçamento (coluna "evaluations", a 12ª);
/// também devolve a última geração gravada.
bool readLog(const std::string& path, long long budget, int& gB, int& lastGen) {
    std::ifstream f(path);
    std::string line;
    if (!std::getline(f, line)) return false;
    std::vector<std::string> cols;
    { std::stringstream ss(line); std::string c; while (std::getline(ss, c, ',')) cols.push_back(c); }
    int cg = -1, ce = -1;
    for (size_t i = 0; i < cols.size(); ++i) { if (cols[i] == "generation") cg = static_cast<int>(i); if (cols[i] == "evaluations") ce = static_cast<int>(i); }
    if (cg < 0 || ce < 0) return false;
    gB = -1; lastGen = -1;
    while (std::getline(f, line)) {
        std::vector<std::string> v;
        { std::stringstream ss(line); std::string c; while (std::getline(ss, c, ',')) v.push_back(c); }
        if (static_cast<int>(v.size()) <= std::max(cg, ce)) continue;
        const int g = std::atoi(v[cg].c_str());
        const long long e = std::atoll(v[ce].c_str());
        lastGen = g;
        if (gB < 0 && e >= budget) gB = g;
    }
    return lastGen >= 0;
}

/// Monta a EvoConfig da rodada a partir do config.txt. Só entra o que afeta a AVALIAÇÃO
/// (os operadores da evolução não importam aqui).
EvoConfig configFrom(const std::map<std::string, std::string>& c, int K) {
    auto get = [&](const char* k, const char* def) { auto it = c.find(k); return it == c.end() ? std::string(def) : it->second; };
    EvoConfig cfg;
    cfg.body.resolution = std::atoi(get("grid", "10").c_str());
    cfg.body.minFill = std::atof(get("minFill", "0.25").c_str());
    cfg.body.centerFalloff = std::atof(get("centerFalloff", "0").c_str());
    cfg.sim.muscleAmplitude = std::atof(get("muscleAmp", "0.2").c_str());
    cfg.world = worldByName(get("world", "plains"));
    if (get("speedRule", "legacy") == "v2") cfg.sim.speedRule = SpeedRule::V2;
    cfg.sim.explosionSpeed = std::atof(get("explosionSpeed", "100").c_str());
    cfg.sim.comMaxSpeed = std::atof(get("comMaxSpeed", "5").c_str());
    cfg.sim.comWindow = std::atof(get("comWindow", "0.5").c_str());  // a regra do detector da rodada (config.txt)
    cfg.evalDuration = std::atof(get("duration", "20").c_str());
    cfg.robustRecordK = K;
    cfg.robustShift = std::atof(get("robustShift", "0.001").c_str());
    cfg.threads = 1;
    return cfg;
}

// Divide um texto em campos separados por `sep` (lista de opções da linha de comando).
std::vector<std::string> splitCsv(const std::string& s, char sep = ',') {
    std::vector<std::string> v;
    std::stringstream ss(s);
    std::string t;
    while (std::getline(ss, t, sep)) v.push_back(t);
    return v;
}

}  // namespace

// Ponto de entrada: para cada rodada pedida, lê o config.txt, reavalia na CPU as populações salvas com K notas por
// indivíduo (Evolution::robustNotes) e grava os CSVs da régua S2 e S3; retomável e com `nice`.
int main(int argc, char** argv) {
    std::vector<std::string> runs;
    int K = 10, threads = 2, niceVal = 10, limit = -1, topN = -1;
    long long budget = 12999;
    std::string gensSpec = "near-gb", outName, rankBy, progressPath = "runs/reeval_progresso.txt", idsSpec;
    bool noFinal = false, dedupe = false, feet = false, dryRun = false, perturbFreq = false;
    double secPerSim = 4.0;
    for (int i = 1; i < argc; ++i) {
        auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : "0"; };
        const char* a = argv[i];
        if (!std::strcmp(a, "--k")) K = std::max(1, std::atoi(next()));
        else if (!std::strcmp(a, "--threads")) threads = std::max(1, std::atoi(next()));
        else if (!std::strcmp(a, "--nice")) niceVal = std::atoi(next());
        else if (!std::strcmp(a, "--budget")) budget = std::atoll(next());
        else if (!std::strcmp(a, "--gens")) gensSpec = next();
        else if (!std::strcmp(a, "--no-final")) noFinal = true;
        else if (!std::strcmp(a, "--dedupe-silhouette")) dedupe = true;
        else if (!std::strcmp(a, "--top")) topN = std::atoi(next());
        else if (!std::strcmp(a, "--rank-by")) rankBy = next();
        else if (!std::strcmp(a, "--ids")) idsSpec = next();
        else if (!std::strcmp(a, "--limit")) limit = std::atoi(next());
        else if (!std::strcmp(a, "--feet")) feet = true;
        else if (!std::strcmp(a, "--perturb")) {
            const std::string m = next();
            if (m == "freq") perturbFreq = true;
            else if (m == "translate") perturbFreq = false;
            else { std::fprintf(stderr, "--perturb deve ser translate ou freq\n"); return 1; }
        }
        else if (!std::strcmp(a, "--out")) outName = next();
        else if (!std::strcmp(a, "--progress")) progressPath = next();
        else if (!std::strcmp(a, "--dry-run")) dryRun = true;
        else if (!std::strcmp(a, "--sec-per-sim")) secPerSim = std::atof(next());
        else if (a[0] == '-') { std::fprintf(stderr, "argumento desconhecido: %s\n(veja o bloco do topo de apps/reeval/main.cpp)\n", a); return 1; }
        else runs.push_back(a);
    }
    if (runs.empty()) { std::fprintf(stderr, "uso: genese-reeval runs/<rodada> [...] [opções]\n"); return 1; }
    if (niceVal != 0 && nice(niceVal) == -1) { /* sem permissão para mudar: segue com a prioridade atual */ }
    if (outName.empty()) outName = std::string(gensSpec == "near-gb" ? (perturbFreq ? "s2f_k" : "s2_k") : (perturbFreq ? "s3f_k" : "s3_k")) + std::to_string(K) + ".csv";
    std::set<int> onlyIds;
    for (const std::string& t : splitCsv(idsSpec)) if (!t.empty()) onlyIds.insert(std::atoi(t.c_str()));

    // ---------------------------------------------------------------------------------
    // 1. Para cada rodada: lê a configuração, acha g_B e reúne os indivíduos a reavaliar.
    // ---------------------------------------------------------------------------------
    std::vector<RunJob> jobs;
    for (std::string r : runs) {
        while (r.size() > 1 && r.back() == '/') r.pop_back();
        if (!fs::is_directory(r)) continue;  // aceita globs como runs/E2_*_s* (que casam arquivos .out etc.)
        RunJob job;
        job.dir = r;
        job.name = fs::path(r).filename().string();
        const auto cfgMap = readConfigTxt(r + "/config.txt");
        if (cfgMap.empty() || !readLog(r + "/log.csv", budget, job.gB, job.lastGen)) {
            std::fprintf(stderr, "%s: sem config.txt ou log.csv legível; pulada\n", r.c_str());
            continue;
        }
        if (job.gB < 0) { std::fprintf(stderr, "%s: nunca chegou a %lld avaliações; pulada\n", r.c_str(), budget); continue; }
        job.cfg = configFrom(cfgMap, K);

        // Populações salvas disponíveis: (geração, caminho), em ordem crescente de geração.
        std::map<int, std::string> pops;
        for (const auto& e : fs::directory_iterator(r)) {
            const std::string fn = e.path().filename().string();
            int g;
            if (std::sscanf(fn.c_str(), "population_g%d.jsonl", &g) == 1) pops[g] = e.path().string();
        }
        if (!noFinal && fs::exists(r + "/population.jsonl")) pops[job.lastGen] = r + "/population.jsonl";  // a da última geração
        std::vector<int> chosen;
        if (gensSpec == "near-gb") {
            int best = -1;
            for (const auto& kv : pops) if (kv.first <= job.gB) best = kv.first;
            if (best >= 0) chosen.push_back(best);
        } else if (gensSpec == "all") {
            for (const auto& kv : pops) if (kv.first <= job.gB) chosen.push_back(kv.first);
        } else {
            for (const std::string& t : splitCsv(gensSpec)) {
                const int g = std::atoi(t.c_str());
                if (pops.count(g) && g <= job.gB) chosen.push_back(g);
            }
        }
        // Lê as populações; o mesmo id (o mesmo indivíduo, vivo em várias gerações) entra uma vez só.
        std::set<int> seen;
        for (int g : chosen) {
            std::ifstream f(pops[g]);
            std::string line;
            while (std::getline(f, line)) {
                const size_t gp = line.find("\"genome\":");
                if (gp == std::string::npos) continue;
                const std::string head = line.substr(0, gp);
                Item it;
                it.gen = g;
                it.id = static_cast<int>(numberField(head, "id"));
                double d = numberField(head, "distance");
                if (d < -1e299) d = numberField(head, "fitness");
                it.recorded = d;
                if (seen.count(it.id)) continue;
                if (!onlyIds.empty() && !onlyIds.count(it.id)) continue;
                if (!Genome::fromJson(line.substr(gp + 9), it.genome)) { std::fprintf(stderr, "%s g%d id %d: genoma ilegível\n", r.c_str(), g, it.id); continue; }
                it.silhouette = expressBody(it.genome, job.cfg.body).silhouetteHash();
                seen.insert(it.id);
                job.items.push_back(std::move(it));
            }
            job.usedGens.push_back(g);
        }
        // Uma silhueta por indivíduo (o de maior nota registrada; empate: menor id) e/ou os N melhores.
        if (dedupe) {
            std::map<uint64_t, size_t> bestOf;
            for (size_t i = 0; i < job.items.size(); ++i) {
                auto it = bestOf.find(job.items[i].silhouette);
                if (it == bestOf.end()) bestOf[job.items[i].silhouette] = i;
                else {
                    const Item& cur = job.items[it->second];
                    const Item& cand = job.items[i];
                    if (cand.recorded > cur.recorded || (cand.recorded == cur.recorded && cand.id < cur.id)) it->second = i;
                }
            }
            std::vector<size_t> keep;
            for (const auto& kv : bestOf) keep.push_back(kv.second);
            std::sort(keep.begin(), keep.end());
            std::vector<Item> kept;
            for (size_t i : keep) kept.push_back(std::move(job.items[i]));
            job.items = std::move(kept);
        }
        if (topN >= 0 || dedupe || gensSpec != "near-gb") {
            // Ordem de reavaliação: maior nota registrada primeiro (se interromper, o mais importante já saiu).
            std::stable_sort(job.items.begin(), job.items.end(), [](const Item& a, const Item& b) {
                return a.recorded != b.recorded ? a.recorded > b.recorded : a.id < b.id; });
        }
        if (!rankBy.empty()) {
            // Ordena pela média de um CSV anterior (colunas: id = 3ª; media = a coluna "media" do cabeçalho).
            std::ifstream rf(r + "/" + rankBy);
            std::string hl;
            std::map<int, double> meanOf;
            if (std::getline(rf, hl)) {
                const std::vector<std::string> hc = splitCsv(hl);
                const auto mi = std::find(hc.begin(), hc.end(), "media") - hc.begin();
                std::string ln;
                while (std::getline(rf, ln)) {
                    const std::vector<std::string> v = splitCsv(ln);
                    if (v.size() == hc.size()) meanOf[std::atoi(v[2].c_str())] = std::atof(v[mi].c_str());
                }
            }
            std::vector<Item> ranked;
            for (Item& it : job.items) if (meanOf.count(it.id)) ranked.push_back(std::move(it));
            std::stable_sort(ranked.begin(), ranked.end(), [&](const Item& a, const Item& b) {
                return meanOf[a.id] != meanOf[b.id] ? meanOf[a.id] > meanOf[b.id] : a.id < b.id; });
            job.items = std::move(ranked);
        }
        if (topN >= 0 && static_cast<int>(job.items.size()) > topN) job.items.resize(topN);
        if (limit >= 0 && static_cast<int>(job.items.size()) > limit) job.items.resize(limit);
        jobs.push_back(std::move(job));
    }

    // ---------------------------------------------------------------------------------
    // 2. Cabeçalho do CSV, retomada (pula ids prontos) e estimativa de tempo.
    // ---------------------------------------------------------------------------------
    std::string header = "rodada,ger_pop,id,nota_registrada";
    for (int k = 0; k < K; ++k) header += ",n" + std::to_string(k);
    header += ",media";
    if (perturbFreq) header += ",mediana,cv,frac_invalidos";  // cv = desvio amostral (n−1) ÷ média; nan se a média <= 0
    header += ",silhueta,voxels,musculos,ramificacao,altura_comprimento,casco6";
    if (feet) header += ",pes_cpu";
    const size_t nCols = splitCsv(header).size();

    std::vector<std::set<int>> done(jobs.size());
    long long totalTodo = 0, totalAll = 0;
    for (size_t j = 0; j < jobs.size(); ++j) {
        const std::string path = jobs[j].dir + "/" + outName;
        if (fs::exists(path)) {
            std::ifstream f(path);
            std::string line;
            std::getline(f, line);
            if (line != header) { std::fprintf(stderr, "%s: cabeçalho diferente do esperado (outro K ou --feet?); apague ou use --out\n", path.c_str()); return 1; }
            std::vector<std::string> good;
            while (std::getline(f, line)) {
                const std::vector<std::string> v = splitCsv(line);
                if (v.size() == nCols && !f.eof()) { good.push_back(line); done[j].insert(std::atoi(v[2].c_str())); }
            }
            // Regrava só as linhas completas (uma linha cortada por uma morte no meio da escrita sai).
            std::ofstream o(path, std::ios::trunc);
            o << header << "\n";
            for (const std::string& l : good) o << l << "\n";
        }
        totalAll += static_cast<long long>(jobs[j].items.size());
        for (const Item& it : jobs[j].items) if (!done[j].count(it.id)) ++totalTodo;
    }
    {
        const double sims = static_cast<double>(totalTodo) * K * (feet ? 1.0 + 1.0 / K : 1.0);
        std::printf("%zu rodada(s); %lld indivíduos no total, %lld a fazer (%lld já prontos); K = %d; %.0f simulações de 20 s.\n"
                    "Estimativa com %d thread(s) a %.0f s por simulação: %.1f h (a CPU livre; o relógio real depende da carga da máquina).\n",
                    jobs.size(), totalAll, totalTodo, totalAll - totalTodo, K, sims, threads, secPerSim,
                    sims * secPerSim / threads / 3600.0);
        for (size_t j = 0; j < jobs.size(); ++j) {
            std::string gl;
            for (int g : jobs[j].usedGens) gl += (gl.empty() ? "" : ",") + std::to_string(g);
            std::printf("  %-14s g_B=%d (última %d); populações usadas: %s; %zu indivíduos, %zu prontos\n", jobs[j].name.c_str(),
                        jobs[j].gB, jobs[j].lastGen, gl.c_str(), jobs[j].items.size(), done[j].size());
        }
    }
    if (dryRun) return 0;

    // ---------------------------------------------------------------------------------
    // 3. Reavaliação. Cada thread pega um indivíduo e chama robustNotes com UMA thread (o
    //    resultado de cada nota independe de threads); a paralelização é entre indivíduos.
    // ---------------------------------------------------------------------------------
    struct Task { size_t job; size_t item; };
    std::vector<Task> tasks;
    for (size_t j = 0; j < jobs.size(); ++j)
        for (size_t i = 0; i < jobs[j].items.size(); ++i)
            if (!done[j].count(jobs[j].items[i].id)) tasks.push_back({j, i});
    std::mutex mu;
    std::atomic<size_t> nextTask{0};
    long long finished = 0;
    const auto t0 = std::chrono::steady_clock::now();
    std::vector<std::FILE*> outs(jobs.size(), nullptr);
    for (size_t j = 0; j < jobs.size(); ++j) {
        const std::string path = jobs[j].dir + "/" + outName;
        const bool fresh = !fs::exists(path);
        outs[j] = std::fopen(path.c_str(), "a");
        if (!outs[j]) { std::fprintf(stderr, "não consegui abrir %s\n", path.c_str()); return 1; }
        if (fresh) { std::fprintf(outs[j], "%s\n", header.c_str()); std::fflush(outs[j]); }
    }
    auto writeProgress = [&](const std::string& what) {
        const double el = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        const double eta = finished > 0 ? el / finished * (static_cast<double>(tasks.size()) - finished) : 0.0;
        if (std::FILE* pf = std::fopen(progressPath.c_str(), "w")) {
            std::fprintf(pf, "reavaliação K=%d: %lld/%zu indivíduos feitos; %.0f s decorridos; ETA ~%.1f h; último: %s\n", K, finished,
                         tasks.size(), el, eta / 3600.0, what.c_str());
            std::fclose(pf);
        }
    };
    writeProgress("(início)");

    auto worker = [&]() {
        for (size_t t = nextTask++; t < tasks.size(); t = nextTask++) {
            RunJob& job = jobs[tasks[t].job];
            const Item& it = job.items[tasks[t].item];
            Individual ind;
            ind.genome = it.genome;
            ind.id = it.id;
            // A MESMA função da evolução (recorde robusto): n0 = exata; n1.. = deslocadas ~1 mm.
            std::vector<double> notes;
            int invalids = 0;
            if (!perturbFreq) {
                notes = Evolution::robustNotes(ind, job.cfg, 1);
            } else {
                // Perturbação de FREQUÊNCIA: k = 0 igual à exata de robustNotes (mesmo código); k >= 1 com a
                // frequência × (1 + freqPerturbation(k)). Inválida (anti-trapaça ou corpo sem músculo) = nota 0.
                notes.assign(K, 0.0);
                const VoxelGrid g0 = expressBody(it.genome, job.cfg.body);
                if (g0.countFilled() == 0 || g0.count(Material::Muscle) == 0) invalids = K;
                else
                    for (int k = 0; k < K; ++k) {
                        OpenLoopController c = controllerFor(it.genome, job.cfg.sim);
                        if (k > 0) c.frequency *= 1.0 + freqPerturbation(k);
                        const EvalResult r = evaluate(g0, c, job.cfg.sim, job.cfg.world, job.cfg.evalDuration);
                        notes[k] = r.valid ? r.fitness : 0.0;
                        if (!r.valid) ++invalids;
                    }
            }
            double sum = 0.0;
            for (double v : notes) sum += v;
            const double mean = sum / static_cast<double>(notes.size());
            double median = 0.0, cv = 0.0;
            if (perturbFreq) {
                std::vector<double> sorted = notes;
                std::sort(sorted.begin(), sorted.end());
                const size_t n = sorted.size();
                median = n % 2 ? sorted[n / 2] : 0.5 * (sorted[n / 2 - 1] + sorted[n / 2]);
                double ss = 0.0;
                for (double v : notes) ss += (v - mean) * (v - mean);
                cv = (mean > 0.0 && n > 1) ? std::sqrt(ss / static_cast<double>(n - 1)) / mean : std::nan("");
            }
            const VoxelGrid grid = expressBody(it.genome, job.cfg.body);
            const shape::ShapeStats st = shape::measure(grid);
            double pes = 0.0;
            if (feet && grid.countFilled() > 0 && grid.count(Material::Muscle) > 0) {
                const EvalResult r = evaluate(grid, controllerFor(it.genome, job.cfg.sim), job.cfg.sim, job.cfg.world, job.cfg.evalDuration);
                pes = r.feet;
                const double exact = r.valid ? r.fitness : 0.0;
                if (exact != notes[0]) std::fprintf(stderr, "AVISO: %s id %d: avaliação exata (%.9f) difere de n0 (%.9f)\n", job.name.c_str(), it.id, exact, notes[0]);
            }
            std::lock_guard<std::mutex> lock(mu);
            std::FILE* f = outs[tasks[t].job];
            std::fprintf(f, "%s,%d,%d,%.6f", job.name.c_str(), it.gen, it.id, it.recorded);
            for (double v : notes) std::fprintf(f, ",%.6f", v);
            std::fprintf(f, ",%.6f", mean);
            if (perturbFreq) std::fprintf(f, ",%.6f,%.6f,%.2f", median, cv, static_cast<double>(invalids) / static_cast<double>(K));
            std::fprintf(f, ",%016llx,%d,%d,%.6f,%.6f,%lld", static_cast<unsigned long long>(it.silhouette), st.voxels,
                         grid.count(Material::Muscle), st.branching, st.heightOverLength, st.hull6);
            if (feet) std::fprintf(f, ",%.4f", pes);
            std::fprintf(f, "\n");
            std::fflush(f);
            ++finished;
            char what[160];
            std::snprintf(what, sizeof what, "%s id %d: média %.3f (registrada %.3f)", job.name.c_str(), it.id, mean, it.recorded);
            writeProgress(what);
            std::printf("[%lld/%zu] %s\n", finished, tasks.size(), what);
            std::fflush(stdout);
        }
    };
    std::vector<std::thread> pool;
    for (int t = 0; t < threads; ++t) pool.emplace_back(worker);
    for (auto& th : pool) th.join();
    for (std::FILE* f : outs) if (f) std::fclose(f);

    // ---------------------------------------------------------------------------------
    // 4. Resumo por rodada: o MAIOR valor médio (S2).
    // ---------------------------------------------------------------------------------
    for (size_t j = 0; j < jobs.size(); ++j) {
        std::ifstream f(jobs[j].dir + "/" + outName);
        std::string line;
        std::getline(f, line);
        double best = -1.0, invSum = 0.0;
        int bestId = -1;
        size_t rows = 0;
        std::vector<double> means;
        while (std::getline(f, line)) {
            const std::vector<std::string> v = splitCsv(line);
            if (v.size() != nCols) continue;
            ++rows;
            const double mean = std::atof(v[4 + K].c_str());
            if (mean > best) { best = mean; bestId = std::atoi(v[2].c_str()); }
            means.push_back(mean);
            if (perturbFreq) invSum += std::atof(v[7 + K].c_str());
        }
        std::sort(means.begin(), means.end());
        const double medOfMeans = means.empty() ? 0.0 : (means.size() % 2 ? means[means.size() / 2] : 0.5 * (means[means.size() / 2 - 1] + means[means.size() / 2]));
        std::string gl;
        for (int g : jobs[j].usedGens) gl += (gl.empty() ? "" : ";") + std::to_string(g);
        const std::string sumPath = jobs[j].dir + "/" + outName.substr(0, outName.rfind(".csv")) + "_resumo.csv";
        if (std::FILE* sf = std::fopen(sumPath.c_str(), "w")) {
            std::fprintf(sf, "rodada,g_B,populacoes,indiv_esperados,indiv_feitos,completo,maior_media,id_do_maior%s\n",
                         perturbFreq ? ",mediana_das_medias,frac_invalidos_media" : "");
            std::fprintf(sf, "%s,%d,%s,%zu,%zu,%d,%.6f,%d", jobs[j].name.c_str(), jobs[j].gB, gl.c_str(), jobs[j].items.size(), rows,
                         rows >= jobs[j].items.size() ? 1 : 0, best, bestId);
            if (perturbFreq) std::fprintf(sf, ",%.6f,%.4f", medOfMeans, rows ? invSum / static_cast<double>(rows) : 0.0);
            std::fprintf(sf, "\n");
            std::fclose(sf);
        }
        std::printf("%s: %zu/%zu indivíduos; MAIOR MÉDIA (K=%d) = %.3f m (id %d)\n", jobs[j].name.c_str(), rows, jobs[j].items.size(), K, best, bestId);
    }
    return 0;
}
