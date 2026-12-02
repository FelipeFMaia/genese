// =============================================================================
// genese-trackcal — Calibração dos obstáculos e teste de abuso da parede (só CPU)
// -----------------------------------------------------------------------------
// Etapas 1 e 2 do docs/PLANO_TERRENO_2026-11-22.md (revisadas pelo Auditor). Os intervalos
// de tamanho dos obstáculos da `TrackSpec` eram [INFERÊNCIA]; aqui eles são MEDIDOS.
//
// Fases (todas retomáveis: o CSV é gravado linha a linha e o que já existe é pulado):
//   rot   Para cada corpo, avalia as 4 rotações de 90° NA PLANÍCIE e escolhe a de maior avanço
//         em +x (a escolha é na planície, e não na pista, para não misturar direção e
//         habilidade). Saída: <prefixo>_rot.csv.
//   obst  Para cada corpo (na rotação escolhida) × tipo de obstáculo × tamanho × k = 0..K−1: uma
//         pista de UM obstáculo (makeSingleObstacle), 20 s simulados. A RÉPLICA k muda UMA destas duas coisas
//         (porque o sucesso de um corpo caótico é uma moeda: a curva tem de ser de PROBABILIDADE):
//           • SEM --start-flats (a 1ª calibração, 22/11): o obstáculo fica a 1,0 m da largada (o padrão de
//             TrackSpec::startFlat; o comentário antigo dizia 1,5 m, errado) e k ≥ 1 usa a frequência
//             × (1 + freqPerturbation(k)). A auditoria (AUDITORIA_TERRENO_2026-11-23 §5) mostrou que isso quase não
//             varia o resultado (90% das células idênticas nas 5 réplicas);
//           • COM --start-flats a,b,c,...: a réplica k é o obstáculo em x = startFlats[k] (a FASE DA MARCHA no
//             1º contato, uma fonte de variação física e real) e a frequência é a exata. "Passou" = o centro de massa ultrapassou o fim do obstáculo (a mesma
//         definição de obstaclesPassed) e o corpo é válido e não terminou caído (y do CM > −0,3 m).
//         Saída: <prefixo>_obst.csv.
//   wall  Teste de ABUSO do atrito de parede: (a) parede de 1 m: o corpo consegue "subir" por ela
//         (ponto mais baixo > 5 cm do chão por mais de 1 s com o CM ainda antes da parede) ou
//         passar por ela? (b) poço de 1 m de profundidade com o corpo dentro: consegue escalar a
//         parede e sair? Saída: <prefixo>_parede.csv.
//
// Uso:  genese-trackcal --bodies lista.txt --out runs/trackcal/cal [--phase rot|obst|wall|speed|bank|all]
//                       [--k 5] [--threads 1] [--limit-bodies N] [--speed-rule legacy|v2] [--explosion-speed M/S]
//                       [--start-flats 1.5,1.65,1.8,1.95,2.1] [--types degrau,cerca,buraco,lombada]
//   bank:  (E-0 da auditoria e banco de teste) cada corpo (na rotação escolhida) em cada uma das --bank pistas do banco
//         `testTrackSeed(0..N−1)` (makeTrack com o TrackSpec de --spec: calibrated|default|flat), 20 s, CPU double. Saída: <prefixo>_banco.csv
//         (corpo, pista, nota, validade, obstáculos vencidos, picos...), a entrada de analysis/e0_variancia.py. A pista do banco é ESPELHADA
//         (H(x) = H(−x), nota |dx|) por padrão; `--track-mirror 0` dá a pista antiga só para +x. `--wall-friction-scale F` (padrão 1,0) muda o
//         atrito no contato de lado (fases obst, wall e bank).
//   speed: (só V2, medição 4.3.6 da auditoria) para cada corpo, na planície e em 4 obstáculos médios, SEM invalidar por velocidade
//         (teto de explosão e do centro de massa desligados): maior velocidade de ponto, quadros acima de 25 m/s e maior
//         velocidade do centro de massa em janelas de 0,5 s. Fixa os limiares de 60 m/s e 5 m/s. Saída: <prefixo>_speed.csv.
//   lista.txt: uma linha por corpo, "rótulo" ou "rótulo|arquivo.jsonl|id". Sem arquivo, o rótulo
//   é uma criatura feita à mão (lagarta, quadrupede, bloco). Com arquivo, o genoma é a linha
//   {"id":ID,...} do .jsonl (população salva). Linhas começadas por # são comentários.
// A análise (curva "sucesso × tamanho", faixa de 80% a 10%) está em analysis/trackcal.py.
// =============================================================================
#include <algorithm>
#include <atomic>
#include <cmath>
#include <functional>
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

#include "body/presets.hpp"
#include "eval/terrain_probe.hpp"
#include "evo/neat.hpp"

using namespace genese;

namespace {

/// Um corpo da lista, já expresso (grade) e com o seu controle.
struct Body {
    std::string label;
    VoxelGrid grid;
    OpenLoopController ctrl;
    int rot = 0;  ///< rotação escolhida na planície (nº de giros de 90°)
};

// Gira o corpo `times` vezes 90° em torno do eixo vertical (VoxelGrid::rotatedY90).
VoxelGrid rotated(const VoxelGrid& g, int times) {
    VoxelGrid r = g;
    for (int i = 0; i < times; ++i) r = r.rotatedY90();
    return r;
}

/// Tipos de obstáculo e tamanhos [m] medidos. Os intervalos vão além dos da TrackSpec antiga
/// (degrau 2–15 cm, cerca 3–20, buraco 10–40, lombada 2–8) para achar onde os bichos falham (a recalibração de 23/11
/// acrescentou um tamanho maior em cada tipo, e dois nas lombadas, porque com a regra V2 os bichos passam mais).
struct TypeSizes { Obstacle::Kind kind; const char* name; std::vector<double> sizes; };
const std::vector<TypeSizes>& typeTable() {
    static const std::vector<TypeSizes> t = {
        {Obstacle::Kind::Step, "degrau", {0.02, 0.05, 0.08, 0.10, 0.15, 0.20, 0.30, 0.40}},
        {Obstacle::Kind::Fence, "cerca", {0.05, 0.10, 0.15, 0.20, 0.30, 0.40, 0.60}},
        {Obstacle::Kind::Gap, "buraco", {0.10, 0.20, 0.30, 0.40, 0.50, 0.60, 0.80}},
        {Obstacle::Kind::Bumps, "lombada", {0.02, 0.04, 0.06, 0.08, 0.12, 0.16, 0.24}},
    };
    return t;
}

// Divide um texto em campos separados por `sep`.
std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> v;
    std::stringstream ss(s);
    std::string t;
    while (std::getline(ss, t, sep)) v.push_back(t);
    return v;
}

/// Lê o CSV de saída (se existir) e devolve o conjunto de chaves já feitas (as `nkey` primeiras colunas).
std::set<std::string> doneKeys(const std::string& path, int nkey, std::string& header) {
    std::set<std::string> keys;
    std::ifstream f(path);
    std::string line;
    if (!std::getline(f, header)) return keys;
    const size_t ncol = split(header, ',').size();
    while (std::getline(f, line)) {
        const std::vector<std::string> v = split(line, ',');
        if (v.size() != ncol) continue;  // linha cortada
        std::string k;
        for (int i = 0; i < nkey; ++i) k += v[i] + "|";
        keys.insert(k);
    }
    return keys;
}

/// Abre o CSV em modo "acrescentar", escrevendo o cabeçalho se for novo.
std::FILE* openCsv(const std::string& path, const std::string& header) {
    const bool fresh = !std::filesystem::exists(path) || std::filesystem::file_size(path) == 0;
    std::FILE* f = std::fopen(path.c_str(), "a");
    if (f && fresh) { std::fprintf(f, "%s\n", header.c_str()); std::fflush(f); }
    return f;
}

/// Executa `jobs` com `threads` threads; cada job devolve a linha CSV (ou "" para não gravar).
void runJobs(size_t n, int threads, std::FILE* out, std::mutex& mu, const char* what,
             const std::function<std::string(size_t)>& job) {
    std::atomic<size_t> next{0};
    std::atomic<size_t> done{0};
    auto worker = [&]() {
        for (size_t i = next++; i < n; i = next++) {
            const std::string line = job(i);
            std::lock_guard<std::mutex> lock(mu);
            if (!line.empty()) { std::fprintf(out, "%s\n", line.c_str()); std::fflush(out); }
            ++done;
            std::fprintf(stderr, "\r%s: %zu/%zu", what, done.load(), n);
        }
    };
    std::vector<std::thread> pool;
    for (int t = 0; t < std::max(1, threads); ++t) pool.emplace_back(worker);
    for (auto& th : pool) th.join();
    std::fprintf(stderr, "\n");
}

}  // namespace

// Ponto de entrada: executa as fases pedidas (rot, obst, wall, speed, bank ou all), cada uma em paralelo e retomável,
// gravando um CSV por fase; a descrição das fases está no cabeçalho do arquivo.
int main(int argc, char** argv) {
    std::string bodiesFile, outPrefix = "runs/trackcal/cal", phase = "all";
    int K = 5, threads = 1, limit = -1;
    bool speedV2 = false;
    double explosionSpeed = -1.0;  // --explosion-speed (V2): teto de explosão; <0 = o padrão de SimParams
    std::vector<double> startFlats;  // --start-flats: réplicas = fases de contato
    std::set<std::string> onlyTypes;
    int bank = 20;                  // --bank N: nº de pistas do banco de teste (fase bank)
    int bankMirror = 1;             // --track-mirror 0|1: pista ESPELHADA e nota |dx| na fase bank (padrão 1; auditoria de 25/11 §3.2)
    double wallScale = 1.0;         // --wall-friction-scale: fator sobre μ no contato de lado com o terreno (padrão 1,0 = como sempre)
    std::string specName = "calibrated";  // --spec default|calibrated|flat: TrackSpec das pistas da fase bank
    for (int i = 1; i < argc; ++i) {
        auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : ""; };
        if (!std::strcmp(argv[i], "--bodies")) bodiesFile = next();
        else if (!std::strcmp(argv[i], "--out")) outPrefix = next();
        else if (!std::strcmp(argv[i], "--phase")) phase = next();
        else if (!std::strcmp(argv[i], "--k")) K = std::max(1, std::atoi(next()));
        else if (!std::strcmp(argv[i], "--threads")) threads = std::max(1, std::atoi(next()));
        else if (!std::strcmp(argv[i], "--limit-bodies")) limit = std::atoi(next());
        else if (!std::strcmp(argv[i], "--speed-rule")) speedV2 = !std::strcmp(next(), "v2");
        else if (!std::strcmp(argv[i], "--explosion-speed")) explosionSpeed = std::atof(next());
        else if (!std::strcmp(argv[i], "--bank")) bank = std::max(1, std::atoi(next()));
        else if (!std::strcmp(argv[i], "--spec")) specName = next();
        else if (!std::strcmp(argv[i], "--track-mirror")) bankMirror = std::atoi(next()) != 0 ? 1 : 0;
        else if (!std::strcmp(argv[i], "--wall-friction-scale")) wallScale = std::atof(next());
        else if (!std::strcmp(argv[i], "--start-flats")) { for (const std::string& t : split(next(), ',')) startFlats.push_back(std::atof(t.c_str())); }
        else if (!std::strcmp(argv[i], "--types")) { for (const std::string& t : split(next(), ',')) onlyTypes.insert(t); }
        else { std::fprintf(stderr, "argumento desconhecido: %s\n", argv[i]); return 1; }
    }
    if (bodiesFile.empty()) { std::fprintf(stderr, "uso: genese-trackcal --bodies lista.txt --out prefixo [--phase ...]\n"); return 1; }
    std::filesystem::create_directories(std::filesystem::path(outPrefix).parent_path());

    // ---- 1. Os corpos --------------------------------------------------------------------
    SimParams sim;  // força 0,20 (a de todas as rodadas do E2; também está gravada no genoma)
    if (speedV2) sim.speedRule = SpeedRule::V2;
    if (explosionSpeed > 0.0) sim.explosionSpeed = explosionSpeed;
    if (!startFlats.empty()) K = static_cast<int>(startFlats.size());  // uma réplica por fase de contato
    BodySpec spec;
    spec.resolution = 10;
    spec.minFill = 0.0;  // genomas vindos de arquivo: não aplicar piso
    std::vector<Body> bodies;
    {
        std::ifstream f(bodiesFile);
        std::string line;
        while (std::getline(f, line)) {
            if (line.empty() || line[0] == '#') continue;
            const std::vector<std::string> v = split(line, '|');
            Body b;
            b.label = v[0];
            if (v.size() == 1) {
                b.grid = presets::byName(v[0]);
                b.ctrl = defaultController(sim);
            } else {
                std::ifstream pf(v[1]);
                std::string pl, want = "{\"id\":" + v[2] + ",";
                Genome g;
                bool found = false;
                while (std::getline(pf, pl))
                    if (pl.compare(0, want.size(), want) == 0) {
                        found = Genome::fromJson(pl.substr(pl.find("\"genome\":") + 9), g);
                        break;
                    }
                if (!found) { std::fprintf(stderr, "corpo %s: genoma %s não encontrado em %s\n", v[0].c_str(), v[2].c_str(), v[1].c_str()); return 1; }
                b.grid = expressBody(g, spec);
                b.ctrl = controllerFor(g, sim);
            }
            if (b.grid.countFilled() == 0) { std::fprintf(stderr, "corpo %s vazio\n", v[0].c_str()); return 1; }
            bodies.push_back(std::move(b));
            if (limit >= 0 && static_cast<int>(bodies.size()) >= limit) break;
        }
    }
    std::printf("%zu corpos, K = %d%s, %d thread(s), detector %s\n", bodies.size(), K, startFlats.empty() ? " (perturbações de frequência)" : " (fases de contato)", threads, speedV2 ? "V2" : "Legacy");
    std::mutex mu;
    const WorldParams plains = worldByName("plains");
    const double duration = 20.0;

    // ---- 2. Rotação, escolhida NA PLANÍCIE ------------------------------------------------
    const std::string rotPath = outPrefix + "_rot.csv";
    if (phase == "rot" || phase == "obst" || phase == "wall" || phase == "speed" || phase == "bank" || phase == "all") {
        std::string header;
        std::set<std::string> done = doneKeys(rotPath, 2, header);
        const std::string hdr = "corpo,rot,dx_mais_x,fitness,valido,voxels,altura_cm,comprimento_cm";
        std::vector<std::pair<size_t, int>> jobs;
        for (size_t b = 0; b < bodies.size(); ++b)
            for (int r = 0; r < 4; ++r)
                if (!done.count(bodies[b].label + "|" + std::to_string(r) + "|")) jobs.push_back({b, r});
        if (!jobs.empty()) {
            std::FILE* out = openCsv(rotPath, hdr);
            runJobs(jobs.size(), threads, out, mu, "rotação (planície)", [&](size_t j) {
                const Body& b = bodies[jobs[j].first];
                const int r = jobs[j].second;
                const VoxelGrid g = rotated(b.grid, r);
                const EvalResult e = evaluate(g, b.ctrl, sim, plains, duration);
                int ymax = -1, xmax = -1, zmax = -1, xmin = 99, zmin = 99;
                for (int z = 0; z < g.nz(); ++z)
                    for (int y = 0; y < g.ny(); ++y)
                        for (int x = 0; x < g.nx(); ++x)
                            if (g.filled(x, y, z)) { ymax = std::max(ymax, y); xmax = std::max(xmax, x); zmax = std::max(zmax, z); xmin = std::min(xmin, x); zmin = std::min(zmin, z); }
                char buf[256];
                std::snprintf(buf, sizeof buf, "%s,%d,%.4f,%.4f,%d,%d,%d,%d", b.label.c_str(), r, e.distanceX, e.fitness, e.valid ? 1 : 0,
                              g.countFilled(), (ymax + 1) * 10, (xmax - xmin + 1) * 10);
                return std::string(buf);
            });
            std::fclose(out);
        }
    }
    // Lê as rotações e escolhe a de maior avanço em +x (empate: a menor).
    {
        std::ifstream f(rotPath);
        std::string line;
        std::getline(f, line);
        std::map<std::string, std::pair<double, int>> best;
        while (std::getline(f, line)) {
            const std::vector<std::string> v = split(line, ',');
            if (v.size() < 8) continue;
            const double dx = std::atof(v[2].c_str());
            const int r = std::atoi(v[1].c_str());
            auto it = best.find(v[0]);
            if (it == best.end() || dx > it->second.first || (dx == it->second.first && r < it->second.second)) best[v[0]] = {dx, r};
        }
        for (Body& b : bodies) {
            auto it = best.find(b.label);
            b.rot = it == best.end() ? 0 : it->second.second;
            b.grid = rotated(b.grid, b.rot);
            std::printf("  %-22s rotação %d (avanço em +x na planície: %.2f m)\n", b.label.c_str(), b.rot,
                        it == best.end() ? 0.0 : it->second.first);
        }
    }

    // ---- 3. Obstáculos ----------------------------------------------------------------------
    if (phase == "obst" || phase == "all") {
        const std::string path = outPrefix + "_obst.csv";
        std::string header;
        std::set<std::string> done = doneKeys(path, 4, header);
        struct J { size_t body; size_t type; size_t size; int k; };
        std::vector<J> jobs;
        for (size_t b = 0; b < bodies.size(); ++b)
            for (size_t t = 0; t < typeTable().size(); ++t)
                for (size_t s = 0; s < typeTable()[t].sizes.size(); ++s)
                    for (int k = 0; k < K; ++k) {
                        if (!onlyTypes.empty() && !onlyTypes.count(typeTable()[t].name)) continue;
                        char key[160];
                        std::snprintf(key, sizeof key, "%s|%s|%.3f|%d|", bodies[b].label.c_str(), typeTable()[t].name, typeTable()[t].sizes[s], k);
                        if (!done.count(key)) jobs.push_back({b, t, s, k});
                    }
        std::printf("obstáculos: %zu simulações a fazer\n", jobs.size());
        if (!jobs.empty()) {
            std::FILE* out = openCsv(path, "corpo,tipo,tamanho_m,k,rot,passou,caiu,valido,max_com_x,x_fim_obstaculo,final_com_y,fitness,start_flat,spikes,vmax,com_janela_max,motivo");
            runJobs(jobs.size(), threads, out, mu, "obstáculos", [&](size_t j) {
                const J& q = jobs[j];
                const Body& b = bodies[q.body];
                const TypeSizes& ts = typeTable()[q.type];
                const double size = ts.sizes[q.size];
                WorldParams w = worldByName("plains");
                w.name = "track";
                w.wallFrictionScale = wallScale;
                TrackSpec tspec;  // padrão: startFlat 1,0 m (1ª calibração)
                if (!startFlats.empty()) tspec.startFlat = startFlats[static_cast<size_t>(q.k)];
                w.terrain = std::make_shared<Terrain>(makeSingleObstacle(ts.kind, size, tspec));
                OpenLoopController c = b.ctrl;
                if (startFlats.empty() && q.k > 0) c.frequency *= 1.0 + freqPerturbation(q.k);
                const TrackProbe pr = probeOnTerrain(b.grid, c, sim, w, duration);
                const double xEnd = w.terrain->obstacles[0].xEnd;
                const bool fell = pr.finalComY < -0.3;
                const bool passed = pr.result.valid && pr.maxComX > xEnd && !fell;
                char buf[420];
                std::snprintf(buf, sizeof buf, "%s,%s,%.3f,%d,%d,%d,%d,%d,%.4f,%.4f,%.4f,%.4f,%.3f,%d,%.3f,%.3f,%s", b.label.c_str(), ts.name, size, q.k, b.rot,
                              passed ? 1 : 0, fell ? 1 : 0, pr.result.valid ? 1 : 0, pr.maxComX, xEnd, pr.finalComY, pr.result.fitness,
                              tspec.startFlat, pr.result.spikeFrames, pr.result.maxSpeedSeen, pr.result.maxComWindowSpeed,
                              pr.result.valid ? "ok" : (pr.result.reason == "velocidade impossível" ? "velocidade" : (pr.result.reason == "explosão numérica" ? "explosao" : (pr.result.reason == "ganho de distância impossível" ? "com_janela" : "outro"))));
                return std::string(buf);
            });
            std::fclose(out);
        }
    }

    // ---- 3b. Medição dos limiares do detector V2 (auditoria 4.3.6) ---------------------------------
    if (phase == "speed") {
        const std::string path = outPrefix + "_speed.csv";
        std::string header;
        std::set<std::string> done = doneKeys(path, 2, header);
        struct W { const char* name; int kind; double size; };  // kind −1 = planície
        const W worlds[] = {{"planicie", -1, 0.0}, {"degrau5", 0, 0.05}, {"cerca10", 1, 0.10}, {"buraco30", 2, 0.30}, {"lombada6", 3, 0.06}};
        std::vector<std::pair<size_t, int>> jobs;
        for (size_t b = 0; b < bodies.size(); ++b)
            for (int w = 0; w < 5; ++w)
                if (!done.count(bodies[b].label + "|" + worlds[w].name + "|")) jobs.push_back({b, w});
        std::printf("speed: %zu simulações a fazer\n", jobs.size());
        if (!jobs.empty()) {
            std::FILE* out = openCsv(path, "corpo,mundo,valido,vmax,spikes,com_janela_max,fitness,motivo");
            SimParams measure = sim;  // mede sem invalidar por velocidade: V2 com os tetos fora de alcance
            measure.speedRule = SpeedRule::V2;
            measure.explosionSpeed = 1e9;
            measure.comMaxSpeed = 1e9;
            runJobs(jobs.size(), threads, out, mu, "velocidades", [&](size_t j) {
                const Body& b = bodies[jobs[j].first];
                const W& wd = worlds[jobs[j].second];
                WorldParams w = worldByName("plains");
                if (wd.kind >= 0) {
                    const Obstacle::Kind kk[4] = {Obstacle::Kind::Step, Obstacle::Kind::Fence, Obstacle::Kind::Gap, Obstacle::Kind::Bumps};
                    w.name = "track";
                w.wallFrictionScale = wallScale;
                    TrackSpec tspec;
                    tspec.startFlat = 1.5;
                    w.terrain = std::make_shared<Terrain>(makeSingleObstacle(kk[wd.kind], wd.size, tspec));
                }
                const TrackProbe pr = probeOnTerrain(b.grid, b.ctrl, measure, w, duration);
                char buf[300];
                std::snprintf(buf, sizeof buf, "%s,%s,%d,%.3f,%d,%.3f,%.4f,%s", b.label.c_str(), wd.name, pr.result.valid ? 1 : 0,
                              pr.result.maxSpeedSeen, pr.result.spikeFrames, pr.result.maxComWindowSpeed, pr.result.fitness,
                              pr.result.valid ? "ok" : pr.result.reason.c_str());
                return std::string(buf);
            });
            std::fclose(out);
        }
    }

    // ---- 3c. Banco de pistas de teste (E-0 e etapa 4) --------------------------------------------
    if (phase == "bank") {
        TrackSpec bspec = specName == "default" ? TrackSpec() : calibratedTrackSpec();
        bspec.mirror = bankMirror == 1;  // espelho: as pistas do banco e a nota |dx| (a calibração de obstáculo único NÃO usa espelho)
        const std::string path = outPrefix + "_banco.csv";
        std::string header;
        std::set<std::string> done = doneKeys(path, 2, header);
        std::vector<std::pair<size_t, int>> jobs;
        for (size_t b = 0; b < bodies.size(); ++b)
            for (int j = 0; j < bank; ++j)
                if (!done.count(bodies[b].label + "|" + std::to_string(j) + "|")) jobs.push_back({b, j});
        std::printf("banco: %zu simulações a fazer (spec %s)\n", jobs.size(), specName.c_str());
        if (!jobs.empty()) {
            std::FILE* out = openCsv(path, "corpo,pista,semente,rot,valido,nota,obstaculos,max_com_x,spikes,vmax,com_janela_max,motivo");
            runJobs(jobs.size(), threads, out, mu, "banco", [&](size_t j) {
                const Body& b = bodies[jobs[j].first];
                const int tj = jobs[j].second;
                const uint64_t seed = testTrackSeed(tj);
                WorldParams w = worldByName("plains");
                w.name = "track";
                w.wallFrictionScale = wallScale;
                if (specName == "flat") { Terrain t = makeFlat(bspec); t.seed = seed; w.terrain = std::make_shared<Terrain>(std::move(t)); }
                else w.terrain = std::make_shared<Terrain>(makeTrack(seed, bspec));
                const TrackProbe pr = probeOnTerrain(b.grid, b.ctrl, sim, w, duration);
                char buf[300];
                std::snprintf(buf, sizeof buf, "%s,%d,%llu,%d,%d,%.4f,%d,%.4f,%d,%.3f,%.3f,%s", b.label.c_str(), tj, static_cast<unsigned long long>(seed), b.rot,
                              pr.result.valid ? 1 : 0, pr.result.fitness, pr.result.obstaclesPassed, pr.maxComX, pr.result.spikeFrames,
                              pr.result.maxSpeedSeen, pr.result.maxComWindowSpeed, pr.result.valid ? "ok" : pr.result.reason.c_str());
                return std::string(buf);
            });
            std::fclose(out);
        }
    }

    // ---- 4. Abuso da parede ----------------------------------------------------------------
    if (phase == "wall" || phase == "all") {
        const std::string path = outPrefix + "_parede.csv";
        std::string header;
        std::set<std::string> done = doneKeys(path, 3, header);
        struct J { size_t body; int kase; int k; };  // kase: 0 = parede de 1 m, 1 = poço de 1 m
        std::vector<J> jobs;
        const char* names[2] = {"parede1m", "poco1m"};
        for (size_t b = 0; b < bodies.size(); ++b)
            for (int c = 0; c < 2; ++c)
                for (int k = 0; k < K; ++k)
                    if (!done.count(bodies[b].label + "|" + names[c] + "|" + std::to_string(k) + "|")) jobs.push_back({b, c, k});
        std::printf("parede: %zu simulações a fazer\n", jobs.size());
        if (!jobs.empty()) {
            std::FILE* out = openCsv(path, "corpo,caso,k,rot,segundos_pendurado,max_y_ponto_mais_baixo,passou_a_parede,escapou_do_poco,max_com_x,max_com_y_tardio,final_com_x,final_com_y,valido");
            runJobs(jobs.size(), threads, out, mu, "parede", [&](size_t j) {
                const J& q = jobs[j];
                const Body& b = bodies[q.body];
                WorldParams w = worldByName("plains");
                w.name = "track";
                w.wallFrictionScale = wallScale;
                double limitX = -1e300;
                if (q.kase == 0) {
                    w.terrain = std::make_shared<Terrain>(makeSingleObstacle(Obstacle::Kind::Step, 1.0));  // degrau de 1 m = parede
                    limitX = w.terrain->obstacles[0].xStart;
                } else {
                    w.terrain = std::make_shared<Terrain>(makePit(1.5, 1.0));
                }
                OpenLoopController c = b.ctrl;
                if (q.k > 0) c.frequency *= 1.0 + freqPerturbation(q.k);
                const TrackProbe pr = probeOnTerrain(b.grid, c, sim, w, duration, limitX);
                // Parede: passou = o CM ultrapassou o degrau de 1 m. Poço: escapou = o CM voltou à altura do chão
                // (y > −0,2 m) depois de pousar, ou saiu de dentro do poço (|x| > 1,6 m).
                const bool passedWall = q.kase == 0 && pr.maxComX > w.terrain->obstacles[0].xEnd;
                const bool escaped = q.kase == 1 && (pr.maxComYLate > -0.2 || std::fabs(pr.finalComX) > 1.6);
                char buf[320];
                std::snprintf(buf, sizeof buf, "%s,%s,%d,%d,%.3f,%.4f,%d,%d,%.4f,%.4f,%.4f,%.4f,%d", b.label.c_str(), names[q.kase], q.k, b.rot,
                              pr.liftedSeconds, q.kase == 0 ? pr.maxLowestY : 0.0, passedWall ? 1 : 0, escaped ? 1 : 0, pr.maxComX,
                              q.kase == 1 ? pr.maxComYLate : 0.0, pr.finalComX, pr.finalComY, pr.result.valid ? 1 : 0);
                return std::string(buf);
            });
            std::fclose(out);
        }
    }
    std::printf("pronto: %s_{rot,obst,parede,speed,banco}.csv\n", outPrefix.c_str());
    return 0;
}
