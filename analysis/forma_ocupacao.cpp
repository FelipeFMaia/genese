// =============================================================================
// forma_ocupacao.cpp — Ocupação dos corpos das populações salvas (ferramenta de ANÁLISE, só leitura).
// -----------------------------------------------------------------------------
// Para que serve: as réguas do SH_f8 e da validação RE (DIARIO, 22/11) pedem medidas que dependem da
// OCUPAÇÃO de cada corpo (quais das N³ células estão cheias), e não só do hash da silhueta:
//   - famílias de forma (componentes por ligação simples com distância de Hamming ≤ r entre silhuetas),
//     o método do antigo `hamm_sl.cpp` da campanha longa (que se perdeu com o diretório temporário);
//   - a verificação do tratamento do SH_f8: fração dos voxels na casca externa da grade e se o corpo
//     encosta nas DUAS paredes de algum eixo.
// Este programa NÃO simula nada: lê os genomas das populações salvas, expressa o corpo com o mesmo
// `expressBody` da evolução (core/genome/cppn.cpp) e imprime uma linha CSV por indivíduo. As contas
// estatísticas ficam em Python (analysis/re_sh_forma.py).
//
// Detalhe importante (casca "antes" e "depois" de apoiar no chão): `expressBody` termina com
// `dropToFloor`, que desce o corpo no eixo y até encostar na camada 0. Depois disso TODO corpo toca
// a camada y = 0, e a "casca" em y deixa de dizer se a CPPN cortou o corpo no chão da grade. A queda
// radial age nas coordenadas da CPPN, ANTES da descida; por isso a medida principal da casca é a
// "pré" (refazemos aqui a expressão sem a descida e conferimos que, descendo, dá exatamente o corpo do
// `expressBody`). A extensão em cada eixo não muda com a descida, então "encosta nas duas paredes de
// algum eixo" = "a extensão em algum eixo é N", igual antes e depois.
//
// Compilação (fora do build do projeto; liga só o código da CPPN e da grade):
//   g++ -O2 -std=c++17 -fno-fast-math -ffp-contract=off -I. analysis/forma_ocupacao.cpp \
//       core/genome/cppn.cpp core/body/voxel_grid.cpp -o <tmp>/forma_ocupacao
// Uso:
//   forma_ocupacao runs/<rodada> g1,g2,...    (gerações das populações; "fim" = population.jsonl)
// Saída (stdout), uma linha por indivíduo de cada população pedida:
//   rodada,ger,id,fitness,distance,first,nEval,valid,silhueta,voxels,musculos,ext_x,ext_y,ext_z,
//   casca_pre,casca_pos,ocupacao_hex
//   (ocupacao_hex: os N³ bits da ocupação DEPOIS da descida, índice x + N(y + N z), 4 bits por dígito.)
// =============================================================================
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "core/genome/cppn.hpp"
#include "core/math/detmath.hpp"

using namespace genese;

namespace {

// Lê um campo numérico "chave":valor do trecho do JSON antes do genoma (como o genese-reeval).
double numberField(const std::string& head, const std::string& key, double def) {
    const std::string k = "\"" + key + "\":";
    const size_t p = head.find(k);
    if (p == std::string::npos) return def;
    return std::strtod(head.c_str() + p + k.size(), nullptr);
}

// Lê o config.txt de uma rodada (linhas chave=valor) num mapa de texto.
std::map<std::string, std::string> readConfig(const std::string& path) {
    std::map<std::string, std::string> m;
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
        const size_t eq = line.find('=');
        if (eq != std::string::npos) m[line.substr(0, eq)] = line.substr(eq + 1);
    }
    return m;
}

// Expressão SEM a descida ao chão: cópia fiel das linhas de expressBody (cppn.cpp) até
// keepLargestComponent. Conferida contra expressBody no main (descendo, tem de dar o mesmo corpo).
VoxelGrid expressNoDrop(const Genome& g, const BodySpec& spec) {
    const double falloff = g.falloff != 0.0 ? g.falloff : spec.centerFalloff;
    const int N = spec.resolution;
    VoxelGrid grid(N, N, N);
    CppnNetwork net(g);
    double in[kNumInputs], out[kNumOutputs];
    for (int z = 0; z < N; ++z)
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x) {
                in[0] = 2.0 * (x + 0.5) / N - 1.0;
                in[1] = 2.0 * (y + 0.5) / N - 1.0;
                in[2] = 2.0 * (z + 0.5) / N - 1.0;
                in[3] = std::sqrt(in[0] * in[0] + in[1] * in[1] + in[2] * in[2]) / std::sqrt(3.0);
                in[4] = 1.0;
                net.eval(in, out);
                if (g.bilateral && in[0] < 0.0) {
                    const double phaseOut = out[4];
                    in[0] = -in[0];
                    net.eval(in, out);
                    in[0] = -in[0];
                    out[4] = phaseOut;
                }
                if (!(out[0] - falloff * in[3] * in[3] > 0.0)) continue;
                Material m = Material::Soft;
                if (out[2] > out[1] && out[2] >= out[3]) m = Material::Rigid;
                else if (out[3] > out[1] && out[3] > out[2]) m = Material::Muscle;
                grid.set(x, y, z, m, det::PI * det::tanh(out[4]));
            }
    grid.keepLargestComponent();
    return grid;
}

// Fração dos voxels cheios com alguma coordenada na primeira ou na última camada da grade.
double shellFraction(const VoxelGrid& v) {
    const int N = v.nx();
    int filled = 0, shell = 0;
    for (int z = 0; z < N; ++z)
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x) {
                if (!v.filled(x, y, z)) continue;
                ++filled;
                if (x == 0 || x == N - 1 || y == 0 || y == N - 1 || z == 0 || z == N - 1) ++shell;
            }
    return filled ? static_cast<double>(shell) / filled : 0.0;
}

}  // namespace

// Para cada geração pedida, lê a população salva, expressa cada corpo (e a versão SEM a descida ao chão, conferida
// contra expressBody) e imprime uma linha CSV com forma, ocupação e casca; nada é simulado.
int main(int argc, char** argv) {
    if (argc < 3) { std::fprintf(stderr, "uso: forma_ocupacao runs/<rodada> g1,g2,...|fim\n"); return 1; }
    const std::string run = argv[1];
    std::string name = run;
    while (!name.empty() && name.back() == '/') name.pop_back();
    name = name.substr(name.find_last_of('/') + 1);
    auto cfg = readConfig(run + "/config.txt");
    BodySpec spec;
    spec.resolution = std::atoi(cfg.count("grid") ? cfg["grid"].c_str() : "10");
    spec.minFill = std::atof(cfg.count("minFill") ? cfg["minFill"].c_str() : "0.25");
    spec.centerFalloff = std::atof(cfg.count("centerFalloff") ? cfg["centerFalloff"].c_str() : "0");
    const int N = spec.resolution;

    std::vector<std::string> gens;
    { std::stringstream ss(argv[2]); std::string t; while (std::getline(ss, t, ',')) gens.push_back(t); }
    long mismatches = 0;
    for (const std::string& gs : gens) {
        char fn[64];
        if (gs == "fim") std::snprintf(fn, sizeof fn, "population.jsonl");
        else std::snprintf(fn, sizeof fn, "population_g%03d.jsonl", std::atoi(gs.c_str()));
        std::ifstream f(run + "/" + fn);
        if (!f) { std::fprintf(stderr, "%s/%s ausente\n", run.c_str(), fn); continue; }
        std::string line;
        while (std::getline(f, line)) {
            const size_t gp = line.find("\"genome\":");
            if (gp == std::string::npos) continue;
            const std::string head = line.substr(0, gp);
            Genome g;
            if (!Genome::fromJson(line.substr(gp + 9), g)) { std::fprintf(stderr, "genoma ilegível\n"); continue; }
            const VoxelGrid body = expressBody(g, spec);  // o corpo que a evolução e o reeval usam
            VoxelGrid pre = expressNoDrop(g, spec);
            const double shellPre = shellFraction(pre);
            const int floorFill = static_cast<int>(std::ceil(spec.minFill * N * N * N));
            VoxelGrid dropped = pre;
            dropped.dropToFloor();
            // Corpo abaixo do piso: expressBody devolve a grade vazia; a pré também deve contar como vazia.
            const bool tooSmall = dropped.countFilled() < std::max(spec.minVoxels, floorFill);
            if (tooSmall) dropped = VoxelGrid(N, N, N);
            if (!dropped.sameAs(body)) ++mismatches;  // conferência: a cópia da expressão = expressBody
            int lo[3] = {N, N, N}, hi[3] = {-1, -1, -1};
            std::string bits((N * N * N + 3) / 4, '0');
            for (int z = 0; z < N; ++z)
                for (int y = 0; y < N; ++y)
                    for (int x = 0; x < N; ++x) {
                        if (!body.filled(x, y, z)) continue;
                        const int c[3] = {x, y, z};
                        for (int a = 0; a < 3; ++a) { lo[a] = std::min(lo[a], c[a]); hi[a] = std::max(hi[a], c[a]); }
                        const int i = body.index(x, y, z);
                        const int d = (bits[i / 4] >= 'a' ? bits[i / 4] - 'a' + 10 : bits[i / 4] - '0') | (1 << (i % 4));
                        bits[i / 4] = "0123456789abcdef"[d];
                    }
            std::printf("%s,%s,%d,%.6f,%.6f,%.6f,%d,%d,%016llx,%d,%d,%d,%d,%d,%.6f,%.6f,%s\n", name.c_str(),
                        gs.c_str(), static_cast<int>(numberField(head, "id", -1)), numberField(head, "fitness", 0),
                        numberField(head, "distance", 0), numberField(head, "first", numberField(head, "distance", 0)),
                        static_cast<int>(numberField(head, "nEval", 1)), static_cast<int>(numberField(head, "valid", 1)),
                        static_cast<unsigned long long>(body.silhouetteHash()), body.countFilled(),
                        body.count(Material::Muscle), hi[0] - lo[0] + 1, hi[1] - lo[1] + 1, hi[2] - lo[2] + 1,
                        tooSmall ? 0.0 : shellPre, shellFraction(body), bits.c_str());
        }
    }
    std::fprintf(stderr, "%s: %ld divergências entre a expressão sem descida (descida depois) e expressBody\n",
                 name.c_str(), mismatches);
    return mismatches ? 2 : 0;
}
