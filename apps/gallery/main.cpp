// =============================================================================
// genese-gallery — Galeria de corpos gerados por CPPNs aleatórias (sem física)
// -----------------------------------------------------------------------------
// Responde à pergunta: "a nossa fórmula (CPPN) CONSEGUE desenhar estruturas
// interessantes?" Para isso, gera genomas aleatórios de dois tamanhos e desenha
// CADA genoma em várias resoluções (a CPPN independe da resolução: é a mesma
// fórmula avaliada numa grade mais fina).
//
//   rede pequena: como as elites atuais (0 a 2 nós ocultos)
//   rede grande:  6 a 10 nós ocultos e conexões extras
//
// Uso: genese-gallery [--count 12] [--seed 7] [--out web/gallery/data/gallery.json]
// =============================================================================
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "genome/cppn.hpp"

using namespace genese;

/// Genoma "grande": várias divisões de nó e conexões novas, com pesos variados.
static Genome bigGenome(Rng& rng, InnovationTracker& tr) {
    Genome g = Genome::random(rng, tr, 6 + static_cast<int>(rng.below(5)));
    MutationRates conns;
    conns.weightPerturb = conns.addNode = conns.changeAct = conns.toggleEnable = conns.freqPerturb = 0.0;
    conns.addConn = 1.0;
    for (int k = 0; k < 8; ++k) g.mutate(rng, tr, conns, 1.0);
    return g;
}

/// Genoma "grande e balanceado": igual ao grande, mas as ligações DIRETAS
/// entrada→saída ficam fracas (×0,25) e as que passam por nós ocultos ficam fortes.
/// Hipótese testada: com ligações diretas fortes, a fórmula vira um "plano
/// inclinado" que corta a grade (cunhas e caixas), e os nós ocultos, que fariam
/// curvas, repetições e apêndices, quase não influenciam.
static Genome balancedGenome(Rng& rng, InnovationTracker& tr) {
    Genome g = bigGenome(rng, tr);
    for (ConnGene& c : g.conns) {
        const bool direct = c.in < kNumInputs && c.out >= kNumInputs && c.out < kNumInputs + kNumOutputs;
        c.weight = direct ? c.weight * 0.25 : rng.normal(0.0, 2.5);
    }
    return g;
}

/// Fórmulas FEITAS À MÃO, para testar se o gerador desenha exatamente o que a
/// fórmula diz. Se a esfera não sair esfera, o gerador tem bug.
///   esfera:      presença = 0,5 − d
///   contas:      presença = sen(10·z) − 1,5·d + 0,9       (segmentos ao longo de z)
///   placa+pernas: presença = gauss(6·y) + gauss(5·x)·gauss(5·z)·... (ver código)
static Genome handGenome(int which, InnovationTracker& tr) {
    Rng dummy(1);
    Genome g = Genome::random(dummy, tr, 0);
    for (ConnGene& c : g.conns) c.weight = 0.0;  // zera tudo; só liga o que a fórmula pede
    auto setW = [&](int in, int out, double w) {
        for (ConnGene& c : g.conns) if (c.in == in && c.out == out) c.weight = w;
    };
    auto hidden = [&](Activation a) {
        const int id = tr.splitNode(100000 + static_cast<int>(g.nodes.size()) + 1000 * which);
        g.nodes.push_back({id, NodeType::Hidden, a});
        std::sort(g.nodes.begin(), g.nodes.end(), [](const NodeGene& x, const NodeGene& y) { return x.id < y.id; });
        return id;
    };
    const int X = 0, Y = 1, Z = 2, D = 3, B = 4, PRES = 5, SOFT = 6, MUSC = 8;
    if (which == 0) { setW(B, PRES, 0.5); setW(D, PRES, -1.0); setW(B, MUSC, 1.0); }
    else if (which == 1) {
        const int h = hidden(Activation::Sin);
        g.addConnection(Z, h, 10.0, tr); g.addConnection(h, PRES, 1.0, tr);
        setW(D, PRES, -1.5); setW(B, PRES, 0.9);
        g.addConnection(h, MUSC, 2.0, tr); setW(B, SOFT, 0.5);  // anéis alternando músculo e mole
    } else {
        // Corpo de "mesa": uma placa no alto (gauss em torno de y = 0,5) + 4 pernas nas quinas
        // (|x| e |z| grandes). Gauss(x·k) é a "lombada" centrada; usamos y deslocado pelo bias.
        const int top = hidden(Activation::Gauss), lx = hidden(Activation::Abs), lz = hidden(Activation::Abs), leg = hidden(Activation::Gauss);
        g.addConnection(Y, top, 4.0, tr); g.addConnection(B, top, -2.0, tr);          // placa perto de y = 0,5
        g.addConnection(X, lx, 3.0, tr); g.addConnection(Z, lz, 3.0, tr);             // |x|, |z| (centrados)
        g.addConnection(lx, leg, 1.5, tr); g.addConnection(lz, leg, 1.5, tr); g.addConnection(B, leg, -3.0, tr);
        g.addConnection(top, PRES, 1.0, tr); g.addConnection(leg, PRES, 1.0, tr); setW(B, PRES, 0.1);
        setW(D, PRES, -0.6);
        g.addConnection(leg, MUSC, 3.0, tr); setW(B, SOFT, 1.0);
    }
    return g;
}

// Desenha UM genoma na resolução `res` (sem piso de tamanho) e o escreve como JSON: número de nós ocultos, de
// conexões, de voxels, simetria e a lista (x, y, z, material) das células ocupadas. É o que web/gallery/ lê.
static void writeBody(std::FILE* f, const Genome& g, int res, bool first, double falloff = 0.0) {
    BodySpec spec;
    spec.resolution = res;
    spec.minFill = 0.0;  // a galeria mostra o que a CPPN desenha, sem o piso de tamanho da evolução
    spec.centerFalloff = falloff;
    const VoxelGrid grid = expressBody(g, spec);
    std::fprintf(f, "%s{\"resolution\":%d,\"hidden\":%d,\"conns\":%d,\"voxels\":%d,\"symmetry\":%.3f,\"cells\":[",
                 first ? "" : ",", res, g.hiddenCount(), g.enabledConnCount(), grid.countFilled(), grid.bilateralSymmetry());
    bool firstCell = true;
    for (int z = 0; z < res; ++z)
        for (int y = 0; y < res; ++y)
            for (int x = 0; x < res; ++x) {
                const Material m = grid.material(x, y, z);
                if (m == Material::Empty) continue;
                std::fprintf(f, "%s%d,%d,%d,%d", firstCell ? "" : ",", x, y, z, static_cast<int>(m));
                firstCell = false;
            }
    std::fprintf(f, "]}");
}

// Sorteia genomas de redes pequenas e grandes, desenha cada um em várias resoluções e grava a galeria.
int main(int argc, char** argv) {
    int count = 12;
    uint64_t seed = 7;
    std::string out = "web/gallery/data/gallery.json";
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--count") && i + 1 < argc) count = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--seed") && i + 1 < argc) seed = std::strtoull(argv[++i], nullptr, 10);
        else if (!std::strcmp(argv[i], "--out") && i + 1 < argc) out = argv[++i];
    }
    std::filesystem::create_directories(std::filesystem::path(out).parent_path());
    Rng rng(seed, 3u);
    InnovationTracker tr;

    // Sorteia genomas até ter `count` de cada tipo que gerem um corpo razoável em 10³:
    // de 5% a 85% da grade (corpos minúsculos ou cubos maciços não dizem nada sobre forma).
    std::vector<Genome> small, big, balanced, centered;
    BodySpec probeC;
    probeC.resolution = 10;
    probeC.minFill = 0.0;
    probeC.centerFalloff = 2.5;
    BodySpec probe;
    probe.resolution = 10;
    probe.minFill = 0.0;
    for (int tries = 0; tries < 4000 && (small.size() < static_cast<size_t>(count) || big.size() < static_cast<size_t>(count) ||
                                         balanced.size() < static_cast<size_t>(count) || centered.size() < static_cast<size_t>(count)); ++tries) {
        if (centered.size() < static_cast<size_t>(count)) {
            Genome g = balancedGenome(rng, tr);
            const int n = expressBody(g, probeC).countFilled();
            if (n >= 60 && n <= 600) centered.push_back(g);
        }
        if (balanced.size() < static_cast<size_t>(count)) {
            Genome g = balancedGenome(rng, tr);
            const int n = expressBody(g, probe).countFilled();
            if (n >= 50 && n <= 850) balanced.push_back(g);
        }
        if (small.size() < static_cast<size_t>(count)) {
            Genome g = Genome::random(rng, tr, static_cast<int>(rng.below(3)));
            const int n = expressBody(g, probe).countFilled();
            if (n >= 50 && n <= 850) small.push_back(g);
        }
        if (big.size() < static_cast<size_t>(count)) {
            Genome g = bigGenome(rng, tr);
            const int n = expressBody(g, probe).countFilled();
            if (n >= 50 && n <= 850) big.push_back(g);
        }
    }

    std::FILE* f = std::fopen(out.c_str(), "w");
    if (!f) return 1;
    std::fprintf(f, "{\"sets\":[\n");
    std::vector<Genome> hand;
    for (int k = 0; k < 3; ++k) hand.push_back(handGenome(k, tr));
    struct Set { const char* name; const char* desc; const std::vector<Genome>* genomes; int res; double falloff = 0.0; };
    const Set sets[] = {
        {"Teste do gerador · 14³", "fórmulas feitas à mão: esfera, contas (sen z) e mesa com pernas", &hand, 14},
        {"Rede pequena · 6³", "como as elites das rodadas A e B (0–2 nós ocultos, 216 células)", &small, 6},
        {"Rede pequena · 10³", "a MESMA fórmula numa grade de 1.000 células", &small, 10},
        {"Rede grande · 6³", "6–10 nós ocultos, mas na grade pequena", &big, 6},
        {"Rede grande · 10³", "6–10 nós ocultos, 1.000 células (escala dos artigos)", &big, 10},
        {"Rede grande · 14³", "a mesma fórmula em 2.744 células: mais detalhe", &big, 14},
        {"Balanceada · 10³", "rede grande com ligações diretas fracas e nós ocultos fortes", &balanced, 10},
        {"Balanceada · 14³", "a mesma fórmula balanceada em 2.744 células", &balanced, 14},
        {"Balanceada + centrada · 10³", "presença cai suavemente perto das paredes: corpo compacto, apêndices possíveis", &centered, 10, 2.5},
        {"Balanceada + centrada · 14³", "a mesma fórmula centrada em 2.744 células", &centered, 14, 2.5},
    };
    for (size_t s = 0; s < sizeof(sets) / sizeof(sets[0]); ++s) {
        std::fprintf(f, "%s{\"name\":\"%s\",\"desc\":\"%s\",\"bodies\":[", s ? ",\n" : "", sets[s].name, sets[s].desc);
        for (size_t k = 0; k < sets[s].genomes->size(); ++k) writeBody(f, (*sets[s].genomes)[k], sets[s].res, k == 0, sets[s].falloff);
        std::fprintf(f, "]}");
    }
    std::fprintf(f, "\n]}\n");
    std::fclose(f);
    std::printf("galeria: %zu pequenas, %zu grandes, %zu balanceadas → %s\n", small.size(), big.size(), balanced.size(), out.c_str());
    return 0;
}
