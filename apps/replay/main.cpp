// =============================================================================
// genese-replay — Simula criaturas pré-definidas e grava replays JSON
// -----------------------------------------------------------------------------
// Uso:
//   genese-replay [--preset NOME|all] [--world plains|ice|moon|track|all] [--seconds T]
//                 [--outdir web/viewer/data]
//
// Para cada preset, gera <outdir>/<preset>_<world>.json e atualiza
// <outdir>/index.json com a lista de replays disponíveis (lida pelo visualizador).
// =============================================================================
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "body/presets.hpp"
#include "eval/evaluate.hpp"
#include "io/replay_writer.hpp"

using namespace genese;

// Ponto de entrada: simula as criaturas feitas à mão (lagarta, quadrúpede, bloco) nos mundos pedidos, grava um replay
// JSON por par criatura × mundo e atualiza o index.json lido pelo visualizador.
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
        worldName == "all" ? std::vector<std::string>{"plains", "ice", "moon", "track"} : std::vector<std::string>{worldName};
    const std::vector<std::string> names = preset == "all" ? presets::names() : std::vector<std::string>{preset};

    SimParams params;

    for (const std::string& wn : worlds) {
        const WorldParams world = worldByName(wn);
        for (const std::string& n : names) {
            VoxelGrid grid = presets::byName(n);
            if (grid.size() == 0) { std::fprintf(stderr, "preset desconhecido: %s\n", n.c_str()); return 1; }

            SoftBody body(grid, params, defaultController(params));
            Recorder rec;
            const EvalResult r = evaluate(body, params, world, seconds, &rec);

            const std::string file = n + "_" + world.name + ".json";
            static const std::map<std::string, std::string> titles = {
                {"lagarta", "Lagarta"}, {"quadrupede", "Quadrúpede"}, {"bloco", "Bloco (controle)"}};
            const ReplayMeta meta{n, titles.at(n), "criatura desenhada à mão · teste do motor de física", ""};
            if (!writeReplayJson(outdir + "/" + file, meta, world, params, body, rec, r)) {
                std::fprintf(stderr, "erro ao escrever %s/%s\n", outdir.c_str(), file.c_str());
                return 1;
            }
            std::printf("%-11s %-7s desloc=%5.2f m  caminho=%5.2f m  retidao=%.2f  no_ar=%3.0f%%  rotacao=%5.0f°  capotado=%3.0f%%  pes=%.2f  "
                        "trabalho=%6.1f J  custo_transp=%.3f  %s%s\n",
                        n.c_str(), world.name.c_str(), r.fitness, r.pathLength, r.straightness, 100 * r.airborne,
                        r.rotationDeg, 100 * r.tilted, r.feet, r.muscleWork, r.costOfTransport, r.valid ? "OK" : "INVALIDO: ", r.reason.c_str());
        }
    }

    // index.json: lista de todos os replays da pasta (o visualizador usa para montar o menu).
    writeReplayIndex(outdir);
    return 0;
}
