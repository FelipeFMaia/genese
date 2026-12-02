// =============================================================================
// terreno_cpu.cpp — Avaliação SÓ NA CPU (double) dos genomas de uma rodada de terreno, em qualquer pista
//                  (ferramenta de ANÁLISE da campanha TR × TR0; só lê arquivos, não muda nada do núcleo)
// -----------------------------------------------------------------------------
// Por que existe: a régua do experimento de terreno (docs/AUDITORIA_TERRENO_2_2026-11-25.md §6) pede tudo
// "em CPU double, regra V2". A ferramenta que fazia isso no piloto, `genese-gpu-check --track-seeds`, simula
// SEMPRE nos dois avaliadores (CPU double e GPU float), e a GPU está ocupada pelas rodadas das sementes 13 e 14.
// Este programa faz a MESMA conta da CPU que o `genese-gpu-check` faz (gpu/check_eval.cpp, modo pistas):
//   - a configuração vem do `config.txt` da rodada, pelo leitor único `run_config.hpp` (grade, piso, queda
//     radial, força do músculo, duração, detector V2, TrackSpec, espelho, atrito de parede), com o piso de
//     tamanho desligado (genomas de arquivo), exatamente como no `gpu-check --config`;
//   - a pista é `trackOf(cfg, semente)`, a MESMA função da evolução (plana no braço TR0 ou com --track-spec flat);
//   - a simulação é a de `Evolution::evaluateOne`: expressBody → makeCreature (a fábrica única, core/eval/creature.hpp; com
//     CÉREBRO se o genoma o tem) → evaluate (k = 0).
// A conferência de que o resultado é bit a bit o do `gpu-check` está no relatório (reprodução do piloto TR_p11).
//
// Acrescenta o que a régua pede e o gpu-check não dá:
//   - réplicas com a frequência do ritmo perturbada (S2-f): nota k ≥ 1 = a mesma simulação com a frequência
//     × (1 + freqPerturbation(k)) (neat.hpp), como no `genese-reeval --perturb freq`; k = 0 é a exata;
//   - "pés no chão" (EvalResult::feet), o maior degrau (subida) e a maior cerca VENCIDOS na pista;
//   - o modo `forma`: composição, energia de manutenção, ramificação (1 − V/V_casco), altura ÷ comprimento,
//     hash da silhueta e a ocupação (para as famílias de forma), SEM simular.
//
// Compilação (fora do build do projeto; liga a biblioteca do núcleo do executável congelado da campanha,
// build-cuda-coder/libgenese_core.a, de 25/11 03:49, o mesmo código de runs/bin_terreno):
//   g++ -O2 -std=c++17 -fno-fast-math -ffp-contract=off -Icore analysis/terreno_cpu.cpp  (continua:)
//       build-cuda-coder/libgenese_core.a -lpthread -o <tmp>/terreno_cpu
// (experiments/terreno_analise.sh faz isso sozinho.)
//
// Uso:
//   terreno_cpu forma   --config runs/X/config.txt --genomas arq.jsonl
//   terreno_cpu simular --config runs/X/config.txt --genomas arq.jsonl --pistas P [--k-de A --k-ate B]
//               [--track-spec config|calibrated|flat] [--track-mirror 0|1] [--wall-friction-scale F] [--threads N]
//   terreno_cpu spec    --config runs/X/config.txt       (confere se o TrackSpec do config = calibratedTrackSpec())
//     P = bank:A-B (pistas testTrackSeed(A..B) do banco inédito), seeds:s1,s2,... (sementes explícitas, ex. as pistas
//         pequenas do site) ou plana (pista plana espelhada da rodada; a semente não importa e sai como 0).
//     --k-de/--k-ate: índices das réplicas S2-f (padrão 0 a 0 = só a exata).
//     --track-set campo=valor,...: sobrescreve campos do TrackSpec DEPOIS de --track-spec (os mesmos nomes e a mesma regra do genese-evolve: length, startFlat,
//         behind, gapMin, gapMax, stepMin, stepMax, fenceMin, fenceMax, fenceThickMin, fenceThickMax, holeMin, holeMax, holeDepth, bumpMin, bumpMax, maxLevel,
//         easy). Serve ao BANCO DIFÍCIL da evolução incremental (as metades de cima das faixas calibradas; docs/PLANO_INCREMENTAL_2026-11-29.md §4.1).
//     --lesao a,b,...: LESÕES do cérebro (plano de sentidos §5.6; só valem para genomas com cérebro e só aqui, na CPU):
//         visao = a visão recebe a faixa da pista PLANA (zeros) enquanto o corpo anda na pista real; tato = tato zerado;
//         mensagens = mensagens dos vizinhos zeradas; delta = δ = 0 (cérebro desligado: o bicho vira o cego).
//         Sem a opção, o cérebro está intacto.
//   O arquivo de genomas é JSONL; cada linha precisa de "id" e "genome" (as populações salvas já têm).
// Saída (stdout, CSV), uma linha por (genoma, pista, k), na ORDEM de entrada (independe do nº de threads):
//   simular: id,pista,k,nota,valido,motivo,dx,obst,max_degrau,max_cerca,max_buraco,maxcomx,pes,no_ar,picos,vmax
//   forma:   id,silhueta,voxels,musculos,osso,mole,energia,ramificacao,alt_comp,ext_x,ext_y,ext_z,ocupacao_hex
// =============================================================================
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "body/shape_metrics.hpp"
#include "evo/neat.hpp"
#include "evo/run_config.hpp"

using namespace genese;

namespace {

/// Um genoma lido do JSONL, com o id da rodada.
struct Item { int id = -1; Genome genome; };

/// Uma simulação a fazer: genoma i, pista t, réplica k.
struct Task { size_t item, track; int k; };

/// Resultado de uma simulação, mais as medidas de obstáculo que calculamos aqui.
struct Out {
    EvalResult r;
    bool valid = false;
    double nota = 0.0;
    std::string reason;
    double maxStep = 0.0, maxFence = 0.0, maxGap = 0.0;  ///< maior degrau (subida), cerca e buraco VENCIDOS [m]
    int obstCount = 0;                                  ///< obstáculos vencidos contados aqui (conferido contra r.obstaclesPassed)
};

// Valor da opção `name` na linha de comando (ou `def` se ela não existir); só procura a partir do 2º argumento.
const char* argOf(int argc, char** argv, const char* name, const char* def) {
    for (int i = 2; i + 1 < argc; ++i)
        if (!std::strcmp(argv[i], name)) return argv[i + 1];
    return def;
}

/// Lê "id" e "genome" de cada linha do JSONL (o mesmo leitor de genoma da evolução: Genome::fromJson).
std::vector<Item> readItems(const std::string& path) {
    std::vector<Item> v;
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
        const size_t g = line.find("\"genome\":");
        const size_t i = line.find("\"id\":");
        if (g == std::string::npos || i == std::string::npos) continue;
        Item it;
        it.id = std::atoi(line.c_str() + i + 5);
        if (!Genome::fromJson(line.substr(g + 9), it.genome)) { std::fprintf(stderr, "genoma ilegível (id %d)\n", it.id); std::exit(1); }
        v.push_back(it);
    }
    return v;
}

/// Lê a lista de lesões de --lesao (ver o topo do arquivo).
BrainLesion lesionOf(const std::string& list) {
    BrainLesion l;
    std::string tok, all = list + ",";
    for (char ch : all) {
        if (ch != ',') { tok += ch; continue; }
        if (tok == "visao") l.flatVision = true;
        else if (tok == "tato") l.zeroTouch = true;
        else if (tok == "mensagens") l.zeroMessages = true;
        else if (tok == "delta") l.zeroDelta = true;
        else if (!tok.empty()) { std::fprintf(stderr, "--lesao: desconhecida '%s' (visao, tato, mensagens, delta)\n", tok.c_str()); std::exit(1); }
        tok.clear();
    }
    return l;
}

/// A EvoConfig de AVALIAÇÃO da rodada: o mesmo bloco do `genese-gpu-check --config` (gpu/check_eval.cpp).
EvoConfig configOf(const std::string& path, const std::string& specName, int mirrorOpt, double wallOpt) {
    EvoConfig cfg;
    cfg.body.resolution = 10;
    cfg.evalDuration = 20.0;
    EvoConfig fromRun;
    applyRunConfig(readRunConfig(path), fromRun);
    const double dur = cfg.evalDuration;
    cfg.body = fromRun.body; cfg.body.minFill = 0.0;  // genomas de arquivo: não aplicar o piso (como o gpu-check)
    cfg.sim = fromRun.sim; cfg.trackSpec = fromRun.trackSpec; cfg.trackFlat = fromRun.trackFlat; cfg.seed = fromRun.seed;
    if (fromRun.world.terrain || fromRun.trackPerGen > 0) cfg.world.name = "track";
    cfg.world.wallFrictionScale = fromRun.world.wallFrictionScale;
    cfg.evalDuration = fromRun.evalDuration > 0 ? fromRun.evalDuration : dur;
    if (fromRun.trackPerGen <= 0) { std::fprintf(stderr, "%s não é uma rodada com --track-per-gen\n", path.c_str()); std::exit(1); }
    if (specName == "calibrated") { cfg.trackSpec = calibratedTrackSpec(); cfg.trackFlat = false; }  // TR0 nas pistas COM obstáculos
    else if (specName == "flat") cfg.trackFlat = true;                                                // TR na pista plana
    else if (specName != "config") { std::fprintf(stderr, "--track-spec deve ser config, calibrated ou flat\n"); std::exit(1); }
    if (mirrorOpt >= 0) cfg.trackSpec.mirror = mirrorOpt == 1;
    if (wallOpt >= 0.0) cfg.world.wallFrictionScale = wallOpt;
    return cfg;
}

/// --track-set campo=valor,... (a mesma lista de campos e o mesmo erro de apps/evolve/main.cpp): aplicado ao TrackSpec já escolhido.
void applyTrackSet(TrackSpec& ts, const std::string& list) {
    struct Field { const char* name; double* ptr; };
    const Field fields[] = {{"length", &ts.length}, {"startFlat", &ts.startFlat}, {"behind", &ts.behind},
                            {"gapMin", &ts.gapMin}, {"gapMax", &ts.gapMax}, {"stepMin", &ts.stepMin}, {"stepMax", &ts.stepMax},
                            {"fenceMin", &ts.fenceMin}, {"fenceMax", &ts.fenceMax}, {"fenceThickMin", &ts.fenceThickMin},
                            {"fenceThickMax", &ts.fenceThickMax}, {"holeMin", &ts.holeMin}, {"holeMax", &ts.holeMax},
                            {"holeDepth", &ts.holeDepth}, {"bumpMin", &ts.bumpMin}, {"bumpMax", &ts.bumpMax},
                            {"maxLevel", &ts.maxLevel}, {"easy", &ts.easy}};
    std::string tok;
    for (char ch : list + ",") {
        if (ch != ',') { tok += ch; continue; }
        if (tok.empty()) continue;
        const size_t eq = tok.find('=');
        bool ok = false;
        if (eq != std::string::npos)
            for (const Field& f : fields)
                if (tok.compare(0, eq, f.name) == 0 && std::strlen(f.name) == eq) { *f.ptr = std::atof(tok.c_str() + eq + 1); ok = true; }
        if (!ok) { std::fprintf(stderr, "--track-set: campo desconhecido ou mal formado: '%s'\n", tok.c_str()); std::exit(1); }
        tok.clear();
    }
}

/// Obstáculos vencidos e os maiores de cada tipo. Mesma regra de Evaluation::finish (core/eval/evaluate.cpp): na pista
/// espelhada, maxComX já é o |x| mais longe do lado do deslocamento líquido, e os obstáculos são simétricos, então basta
/// olhar os de x ≥ 0 com fim antes de maxComX.
void obstacleStats(const Terrain& t, Out& o) {
    if (!o.r.valid) return;
    for (const Obstacle& ob : t.obstacles) {
        if (ob.xStart < 0.0 || !(ob.xEnd < o.r.maxComX)) continue;
        ++o.obstCount;
        if (ob.kind == Obstacle::Kind::Step) o.maxStep = std::max(o.maxStep, ob.size);  // size < 0 = descida: não conta
        else if (ob.kind == Obstacle::Kind::Fence) o.maxFence = std::max(o.maxFence, ob.size);
        else if (ob.kind == Obstacle::Kind::Gap) o.maxGap = std::max(o.maxGap, ob.size);
    }
}

// Modo `spec`: confere se o TrackSpec da rodada é IGUAL ao calibratedTrackSpec() e imprime também o espelho,
// a pista plana e o atrito de parede. Código de saída 0 se igual, 2 se diferente (usado por experiments/terreno_analise.sh).
int modeSpec(const EvoConfig& cfg) {
    const TrackSpec a = cfg.trackSpec, b = calibratedTrackSpec();
    const double va[] = {a.length, a.startFlat, a.behind, a.gapMin, a.gapMax, a.stepMin, a.stepMax, a.fenceMin, a.fenceMax,
                         a.fenceThickMin, a.fenceThickMax, a.holeMin, a.holeMax, a.holeDepth, a.bumpMin, a.bumpMax, a.maxLevel, a.easy};
    const double vb[] = {b.length, b.startFlat, b.behind, b.gapMin, b.gapMax, b.stepMin, b.stepMax, b.fenceMin, b.fenceMax,
                         b.fenceThickMin, b.fenceThickMax, b.holeMin, b.holeMax, b.holeDepth, b.bumpMin, b.bumpMax, b.maxLevel, b.easy};
    int diff = 0;
    for (size_t i = 0; i < sizeof(va) / sizeof(va[0]); ++i) diff += va[i] != vb[i];
    std::printf("trackspec_igual_calibrada=%d espelho=%d plana=%d parede=%.17g\n", diff == 0 ? 1 : 0, cfg.trackSpec.mirror ? 1 : 0,
                cfg.trackFlat ? 1 : 0, cfg.world.wallFrictionScale);
    return diff == 0 ? 0 : 2;
}

// Modo `forma`: sem simular, imprime por indivíduo a composição (voxels, músculo, osso, mole), a energia de manutenção,
// a ramificação, altura ÷ comprimento, a caixa envolvente, o hash da silhueta e a ocupação em hexadecimal.
int modeShape(const EvoConfig& cfg, const std::map<std::string, std::string>& raw, const std::vector<Item>& items) {
    auto num = [&](const char* k, double d) { auto it = raw.find(k); return it == raw.end() ? d : std::atof(it->second.c_str()); };
    const double cm = num("costMuscle", 0.0), cs = num("costSoft", 0.0), cr = num("costRigid", 0.0);
    std::printf("id,silhueta,voxels,musculos,osso,mole,energia,ramificacao,alt_comp,ext_x,ext_y,ext_z,ocupacao_hex\n");
    for (const Item& it : items) {
        const VoxelGrid g = expressBody(it.genome, cfg.body);
        const shape::ShapeStats st = shape::measure(g);
        const int nm = g.count(Material::Muscle), nr = g.count(Material::Rigid), nv = g.countFilled(), ns = nv - nm - nr;
        const double cells = static_cast<double>(g.size());
        // Energia de manutenção do AFPO (Evolution::energyOf): Σ custo_material × voxels ÷ células.
        const double energy = (cm > 0 || cs > 0 || cr > 0) ? (cm * nm + cs * ns + cr * nr) / cells : nv / cells;
        std::string hex;
        for (int i = 0; i < g.size(); i += 4) {  // 4 células por dígito, índice x + N(y + N z) (como analysis/forma_ocupacao.cpp)
            int d = 0;
            for (int b = 0; b < 4 && i + b < g.size(); ++b) d |= (g.materialAt(i + b) != Material::Empty ? 1 : 0) << b;
            hex += "0123456789abcdef"[d];
        }
        std::printf("%d,%016llx,%d,%d,%d,%d,%.6f,%.6f,%.6f,%d,%d,%d,%s\n", it.id, static_cast<unsigned long long>(g.silhouetteHash()), nv, nm, nr,
                    ns, energy, st.branching, st.heightOverLength, st.extentX, st.extentY, st.extentZ, hex.c_str());
    }
    return 0;
}

}  // namespace

// Ponto de entrada: escolhe o modo (forma, simular ou spec), lê o config.txt da rodada pelo leitor único
// run_config.hpp e executa; as opções estão no cabeçalho do arquivo.
int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "uso: terreno_cpu forma|simular|spec --config runs/X/config.txt [...] (ver o topo do arquivo)\n"); return 1; }
    const std::string mode = argv[1];
    const std::string cfgPath = argOf(argc, argv, "--config", "");
    if (cfgPath.empty()) { std::fprintf(stderr, "falta --config\n"); return 1; }
    const std::string specName = argOf(argc, argv, "--track-spec", "config");
    const int mirrorOpt = std::atoi(argOf(argc, argv, "--track-mirror", "-1"));
    const double wallOpt = std::atof(argOf(argc, argv, "--wall-friction-scale", "-1"));
    EvoConfig cfg = configOf(cfgPath, specName, mirrorOpt, wallOpt);
    const std::string trackSet = argOf(argc, argv, "--track-set", "");
    if (!trackSet.empty()) applyTrackSet(cfg.trackSpec, trackSet);
    if (mode == "spec") return modeSpec(cfg);

    const std::vector<Item> items = readItems(argOf(argc, argv, "--genomas", ""));
    if (mode == "forma") return modeShape(cfg, readRunConfig(cfgPath), items);
    if (mode != "simular") { std::fprintf(stderr, "modo desconhecido: %s\n", mode.c_str()); return 1; }

    // Pistas pedidas.
    const std::string P = argOf(argc, argv, "--pistas", "");
    std::vector<uint64_t> seeds;
    if (P == "plana") {
        seeds.push_back(0);
    } else if (P.rfind("bank:", 0) == 0) {
        int a = 0, b = -1;
        if (std::sscanf(P.c_str() + 5, "%d-%d", &a, &b) != 2 || b < a) { std::fprintf(stderr, "--pistas bank:A-B\n"); return 1; }
        for (int j = a; j <= b; ++j) seeds.push_back(testTrackSeed(j));
    } else if (P.rfind("seeds:", 0) == 0) {
        std::string tok, all = P.substr(6) + ",";
        for (char ch : all) { if (ch == ',') { if (!tok.empty()) seeds.push_back(std::strtoull(tok.c_str(), nullptr, 10)); tok.clear(); } else tok += ch; }
    } else { std::fprintf(stderr, "--pistas deve ser bank:A-B, seeds:a,b ou plana\n"); return 1; }
    EvoConfig cfgRun = cfg;
    if (P == "plana") cfgRun.trackFlat = true;  // a pista plana (espelhada) da rodada, para qualquer braço
    std::vector<std::shared_ptr<const Terrain>> tracks;
    for (uint64_t s : seeds) tracks.push_back(trackOf(cfgRun, s));

    const BrainLesion lesion = lesionOf(argOf(argc, argv, "--lesao", ""));
    const int kFrom = std::atoi(argOf(argc, argv, "--k-de", "0")), kTo = std::atoi(argOf(argc, argv, "--k-ate", "0"));
    int threads = std::max(1, std::atoi(argOf(argc, argv, "--threads", "1")));
    std::vector<Task> tasks;
    for (size_t i = 0; i < items.size(); ++i)
        for (size_t t = 0; t < tracks.size(); ++t)
            for (int k = kFrom; k <= kTo; ++k) tasks.push_back({i, t, k});
    std::vector<Out> outs(tasks.size());
    std::atomic<size_t> next{0};
    std::vector<std::thread> pool;
    for (int th = 0; th < threads; ++th)
        pool.emplace_back([&]() {
            for (size_t n = next++; n < tasks.size(); n = next++) {
                const Task& tk = tasks[n];
                EvoConfig c1 = cfgRun;
                c1.world.terrain = tracks[tk.track];
                Out& o = outs[n];
                const Genome& gen = items[tk.item].genome;
                // Igual a Evolution::evaluateOne (core/evo/neat.cpp): corpo vazio ou sem músculo = inviável, nota 0.
                const VoxelGrid grid = expressBody(gen, c1.body);
                if (grid.countFilled() == 0) { o.reason = "corpo inviável"; continue; }
                if (grid.count(Material::Muscle) == 0) { o.reason = "sem músculo"; continue; }
                // S2-f (genese-reeval --perturb freq): a frequência × (1 + d_k); o relógio do cérebro usa a mesma frequência.
                Creature cr = makeCreature(gen, grid, c1.sim, tk.k > 0 ? 1.0 + freqPerturbation(tk.k) : 1.0);
                if (cr.brain) cr.brain->setLesion(lesion);
                o.r = evaluateCreature(cr, c1.sim, c1.world, c1.evalDuration);
                o.valid = o.r.valid;
                o.reason = o.r.valid ? "ok" : o.r.reason;
                o.nota = o.r.valid ? o.r.fitness : 0.0;
                obstacleStats(*tracks[tk.track], o);
                if (o.r.valid && o.obstCount != o.r.obstaclesPassed)
                    std::fprintf(stderr, "AVISO: id %d pista %llu: obstáculos contados aqui (%d) != os da avaliação (%d)\n", items[tk.item].id,
                                 static_cast<unsigned long long>(seeds[tk.track]), o.obstCount, o.r.obstaclesPassed);
            }
        });
    for (auto& th : pool) th.join();

    std::printf("id,pista,k,nota,valido,motivo,dx,obst,max_degrau,max_cerca,max_buraco,maxcomx,pes,no_ar,picos,vmax\n");
    for (size_t n = 0; n < tasks.size(); ++n) {
        const Task& tk = tasks[n];
        const Out& o = outs[n];
        std::printf("%d,%llu,%d,%.17g,%d,%s,%.6f,%d,%.4f,%.4f,%.4f,%.6f,%.4f,%.4f,%d,%.3f\n", items[tk.item].id,
                    static_cast<unsigned long long>(seeds[tk.track]), tk.k, o.nota, o.valid ? 1 : 0, o.reason.c_str(),
                    o.valid ? o.r.distanceX : 0.0, o.valid ? o.r.obstaclesPassed : 0, o.maxStep, o.maxFence, o.maxGap,
                    o.valid ? o.r.maxComX : 0.0, o.valid ? o.r.feet : 0.0, o.valid ? o.r.airborne : 0.0, o.r.spikeFrames, o.r.maxSpeedSeen);
    }
    return 0;
}
