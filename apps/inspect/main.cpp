// =============================================================================
// genese-inspect — Reavalia as elites de um zoológico (archive.json) com todas as
// métricas de comportamento e escreve uma tabela CSV ("ficha biológica" de cada uma).
// Uso: genese-inspect runs/zoo1/archive.json [--duration 10] [--out runs/zoo1/fichas.csv]
//                     [--amp 0.2] [--replay X,Y --name NOME --viewer web/viewer/data]
//      Com --replay, só grava o replay da casa (X,Y) para o visualizador.
// =============================================================================
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "evo/neat.hpp"
#include "io/replay_writer.hpp"

using namespace genese;

// Ponto de entrada: reavalia as elites de um archive.json (em paralelo) com todas as métricas e escreve a tabela CSV;
// com --replay, só grava o replay JSON da casa escolhida para o visualizador.
int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "uso: genese-inspect archive.json [--duration T] [--out f.csv]\n"); return 1; }
    std::string path = argv[1], out, replayName, viewerDir = "web/viewer/data";
    double duration = 10.0, amp = 0.2;
    int rx = -1, ry = -1;
    for (int i = 2; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--duration") && i + 1 < argc) duration = std::atof(argv[++i]);
        else if (!std::strcmp(argv[i], "--out") && i + 1 < argc) out = argv[++i];
        else if (!std::strcmp(argv[i], "--amp") && i + 1 < argc) amp = std::atof(argv[++i]);
        else if (!std::strcmp(argv[i], "--replay") && i + 1 < argc) std::sscanf(argv[++i], "%d,%d", &rx, &ry);
        else if (!std::strcmp(argv[i], "--name") && i + 1 < argc) replayName = argv[++i];
        else if (!std::strcmp(argv[i], "--viewer") && i + 1 < argc) viewerDir = argv[++i];
    }
    if (out.empty()) out = path.substr(0, path.rfind('/') + 1) + "fichas.csv";
    std::ifstream in(path);
    std::stringstream ss;
    ss << in.rdbuf();
    const std::string js = ss.str();
    int resolution = 6;
    if (size_t p = js.find("\"resolution\":"); p != std::string::npos) resolution = std::atoi(js.c_str() + p + 13);

    // Cada elite é uma linha {"x":..,"y":..,...,"genome":{...}}.
    struct Row { int x, y; Genome g; EvalResult r; int voxels = 0, muscles = 0; };
    std::vector<Row> rows;
    std::istringstream lines(js);
    std::string line;
    while (std::getline(lines, line)) {
        const size_t gpos = line.find("\"genome\":");
        if (gpos == std::string::npos) continue;
        Row row{};
        row.x = std::atoi(line.c_str() + line.find("\"x\":") + 4);
        row.y = std::atoi(line.c_str() + line.find("\"y\":") + 4);
        if (!Genome::fromJson(line.substr(gpos + 9), row.g)) continue;
        rows.push_back(row);
    }
    EvoConfig cfg;
    cfg.body.resolution = resolution;
    // Reavalia arquivos ANTIGOS (feitos sem piso de tamanho): o piso não pode apagar
    // elites que já existem. TODO: gravar o minFill no archive.json e lê-lo aqui.
    cfg.body.minFill = 0.0;
    cfg.sim.muscleAmplitude = amp;
    if (rx >= 0) {  // modo replay: grava só a casa pedida
        for (const Row& row : rows) {
            if (row.x != rx || row.y != ry) continue;
            const VoxelGrid grid = expressBody(row.g, cfg.body);
            const OpenLoopController ctrl = controllerFor(row.g, cfg.sim);
            SoftBody body(grid, cfg.sim, ctrl);
            Recorder rec;
            const EvalResult r = evaluate(body, cfg.sim, worldByName("plains"), duration, &rec);
            char title[64], sub[200];
            std::snprintf(title, sizeof title, "Espécie %02d,%02d", rx, ry);
            std::snprintf(sub, sizeof sub, "%s · %d voxels · %.0f%% músculo · %.2f m em %.0f s · retidão %.2f · %.0f%% no ar",
                          replayName.c_str(), grid.countFilled(), 100.0 * grid.count(Material::Muscle) / grid.countFilled(),
                          r.fitness, duration, r.straightness, 100 * r.airborne);
            writeReplayJson(viewerDir + "/" + replayName + ".json", ReplayMeta{replayName, title, sub, row.g.toJson()},
                            worldByName("plains"), cfg.sim, body, rec, r);
            writeReplayIndex(viewerDir);
            std::printf("replay %s: %.2f m, retidão %.2f, no ar %.0f%%\n", replayName.c_str(), r.fitness, r.straightness,
                        100 * r.airborne);
            return 0;
        }
        std::fprintf(stderr, "casa (%d,%d) vazia\n", rx, ry);
        return 1;
    }
    std::atomic<size_t> next{0};
    std::vector<std::thread> pool;
    for (int t = 0; t < 4; ++t)
        pool.emplace_back([&]() {
            for (size_t i = next++; i < rows.size(); i = next++) {
                const VoxelGrid grid = expressBody(rows[i].g, cfg.body);
                rows[i].voxels = grid.countFilled();
                rows[i].muscles = grid.count(Material::Muscle);
                const OpenLoopController ctrl = controllerFor(rows[i].g, cfg.sim);
                rows[i].r = evaluate(grid, ctrl, cfg.sim, worldByName("plains"), duration);
            }
        });
    for (auto& th : pool) th.join();

    std::FILE* f = std::fopen(out.c_str(), "w");
    std::fprintf(f, "x,y,voxels,muscles,frequency,hidden,displacement,path,straightness,airborne,tilted,rotation_deg,"
                    "muscle_work,cost_of_transport,speed,valid\n");
    for (const Row& r : rows)
        std::fprintf(f, "%d,%d,%d,%d,%.3f,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.1f,%.2f,%.4f,%.4f,%d\n", r.x, r.y, r.voxels,
                     r.muscles, r.g.frequency, r.g.hiddenCount(), r.r.fitness, r.r.pathLength, r.r.straightness,
                     r.r.airborne, r.r.tilted, r.r.rotationDeg, r.r.muscleWork, r.r.costOfTransport, r.r.speed, r.r.valid);
    std::fclose(f);
    std::printf("%zu elites reavaliadas por %.0f s → %s\n", rows.size(), duration, out.c_str());
    return 0;
}
