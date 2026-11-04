// =============================================================================
// genese-replay — Simula criaturas pré-definidas e grava replays JSON
// -----------------------------------------------------------------------------
// Uso:
//   genese-replay [--preset NOME|all] [--world plains|ice|moon] [--seconds T]
//                 [--outdir web/viewer/data]
//
// Para cada preset, gera <outdir>/<preset>_<world>.json e atualiza
// <outdir>/index.json com a lista de replays disponíveis (lida pelo visualizador).
// =============================================================================
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "body/presets.hpp"
#include "eval/evaluate.hpp"
#include "io/replay_writer.hpp"

using namespace genese;

int main(int argc, char** argv) {
    std::string preset = "all", worldName = "plains", outdir = "web/viewer/data";
    double seconds = 10.0;
    for (int i = 1; i < argc; ++i) {
        auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
        if (!std::strcmp(argv[i], "--preset")) preset = next();
        else if (!std::strcmp(argv[i], "--world")) worldName = next();
        else if (!std::strcmp(argv[i], "--seconds")) seconds = std::atof(next().c_str());
        else if (!std::strcmp(argv[i], "--outdir")) outdir = next();
        else { std::fprintf(stderr, "argumento desconhecido: %s\n", argv[i]); return 1; }
    }

    const std::vector<std::string> worlds =
        worldName == "all" ? std::vector<std::string>{"plains", "ice", "moon"} : std::vector<std::string>{worldName};
    const std::vector<std::string> names = preset == "all" ? presets::names() : std::vector<std::string>{preset};

    SimParams params;
    std::vector<std::string> written;

    for (const std::string& wn : worlds) {
        const WorldParams world = worldByName(wn);
        for (const std::string& n : names) {
            VoxelGrid grid = presets::byName(n);
            if (grid.size() == 0) { std::fprintf(stderr, "preset desconhecido: %s\n", n.c_str()); return 1; }

            SoftBody body(grid, params, defaultController(params));
            Recorder rec;
            const EvalResult r = evaluate(body, params, world, seconds, &rec);

            const std::string file = n + "_" + world.name + ".json";
            if (!writeReplayJson(outdir + "/" + file, n, world, params, body, rec, r)) {
                std::fprintf(stderr, "erro ao escrever %s/%s\n", outdir.c_str(), file.c_str());
                return 1;
            }
            written.push_back(file);
            std::printf("%-11s %-7s voxels=%3d pontos=%4d  distancia=%.3f m  (x=%+.3f)  vmax=%.2f m/s  vol_min=%.2f  %s%s\n",
                        n.c_str(), world.name.c_str(), body.numVoxels(), body.numPoints(), r.fitness, r.distanceX,
                        r.maxSpeedSeen, r.minVolumeSeen, r.valid ? "OK" : "INVALIDO: ", r.reason.c_str());
        }
    }

    // index.json: lista simples que o visualizador usa para montar o menu.
    std::FILE* idx = std::fopen((outdir + "/index.json").c_str(), "w");
    if (idx) {
        std::fprintf(idx, "[");
        for (size_t i = 0; i < written.size(); ++i) std::fprintf(idx, "%s\"%s\"", i ? "," : "", written[i].c_str());
        std::fprintf(idx, "]\n");
        std::fclose(idx);
    }
    return 0;
}
