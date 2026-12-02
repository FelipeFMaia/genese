// =============================================================================
// natureza.hpp — Corpos PRONTOS "no formato da natureza" para o corpo fixo de grade (`--fixed-grid`)
// -----------------------------------------------------------------------------
// Por que existe (DIARIO 02/12, "Natureza"): o `--fixed-body` só aceitava um GENOMA (uma CPPN), e as CPPNs evoluídas nunca
// desenharam pernas. O pedido do Felipe: partir de corpos que a natureza "já inventou" (quadrúpede, lagarta, hexápode) e
// evoluir só o RITMO (e, com `--brain`, o cérebro) na pista com obstáculos, para ver se eles passam. Este arquivo traz:
//
//   1. o FORMATO DE TEXTO de uma grade de voxels (um desenho em camadas, legível a olho) e o seu leitor;
//   2. os corpos embutidos (`quadrupede10`, `lagarta10`, `hexapode10`), escritos nesse mesmo formato;
//   3. `placeInCube`: coloca a grade lida no cubo N³ da rodada (centrada em x e z, apoiada no chão, y = 0) e a converte na cadeia de
//      N³ caracteres que vai gravada NO GENOMA (`Genome::fixedGrid`), de onde expressBody() a lê.
//
// FORMATO DE TEXTO (linhas em branco e tudo depois de '#' são ignorados):
//     grade <nx> <ny> <nz>          nx = comprimento (eixo x, o da marcha), ny = altura, nz = largura
//     camada y=<k>                  uma por altura, de qualquer ordem (y = 0 é o chão; as que faltam ficam vazias)
//     <nz linhas de nx letras>      a linha j é z = j; a coluna i é x = i. Letras: '.' vazio, 's' mole, 'r' rígido (osso), 'm' músculo
// A FASE dos músculos NÃO vem do desenho: vem da parte de ritmo da CPPN (é o que a rodada evolui).
// =============================================================================
#pragma once

#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

#include "voxel_grid.hpp"

namespace genese::natureza {

/// Letra do desenho → material. Devolve false para uma letra desconhecida.
inline bool materialFromLetter(char c, Material& m) {
    switch (c) {
        case '.': m = Material::Empty; return true;
        case 's': m = Material::Soft; return true;
        case 'r': m = Material::Rigid; return true;
        case 'm': m = Material::Muscle; return true;
    }
    return false;
}

/// Lê o formato de texto acima. Em caso de erro devolve false e escreve a razão (com o número da linha) em `err`.
/// Todas as camadas precisam ter exatamente nz linhas de nx letras; uma camada repetida é erro.
inline bool parseGrid(const std::string& text, VoxelGrid& out, std::string* err) {
    auto fail = [&](int line, const std::string& why) {
        if (err) *err = "linha " + std::to_string(line) + ": " + why;
        return false;
    };
    std::istringstream in(text);
    std::string raw;
    int lineNo = 0, nx = 0, ny = 0, nz = 0, curY = -1, rowsLeft = 0, z = 0;
    std::vector<bool> seenLayer;
    while (std::getline(in, raw)) {
        ++lineNo;
        const size_t hash = raw.find('#');
        if (hash != std::string::npos) raw.erase(hash);
        while (!raw.empty() && (raw.back() == ' ' || raw.back() == '\t' || raw.back() == '\r')) raw.pop_back();
        size_t b = 0;
        while (b < raw.size() && (raw[b] == ' ' || raw[b] == '\t')) ++b;
        raw.erase(0, b);
        if (raw.empty()) continue;
        if (raw.rfind("grade", 0) == 0) {
            if (nx > 0) return fail(lineNo, "'grade' repetida");
            if (std::sscanf(raw.c_str(), "grade %d %d %d", &nx, &ny, &nz) != 3 || nx < 1 || ny < 1 || nz < 1 || nx > 64 || ny > 64 || nz > 64)
                return fail(lineNo, "esperado 'grade nx ny nz' com cada valor de 1 a 64");
            out = VoxelGrid(nx, ny, nz);
            seenLayer.assign(static_cast<size_t>(ny), false);
            continue;
        }
        if (nx == 0) return fail(lineNo, "a primeira linha útil precisa ser 'grade nx ny nz'");
        if (raw.rfind("camada", 0) == 0) {
            if (rowsLeft != 0) return fail(lineNo, "a camada anterior ficou com linhas faltando");
            int y = -1;
            if (std::sscanf(raw.c_str(), "camada y=%d", &y) != 1 || y < 0 || y >= ny) return fail(lineNo, "esperado 'camada y=k' com 0 <= k < ny");
            if (seenLayer[static_cast<size_t>(y)]) return fail(lineNo, "camada repetida");
            seenLayer[static_cast<size_t>(y)] = true;
            curY = y;
            rowsLeft = nz;
            z = 0;
            continue;
        }
        if (rowsLeft == 0) return fail(lineNo, "linha de desenho fora de uma camada (ou camada com linhas demais)");
        if (static_cast<int>(raw.size()) != nx) return fail(lineNo, "a linha tem " + std::to_string(raw.size()) + " letras e nx é " + std::to_string(nx));
        for (int x = 0; x < nx; ++x) {
            Material m;
            if (!materialFromLetter(raw[static_cast<size_t>(x)], m)) return fail(lineNo, std::string("letra desconhecida '") + raw[static_cast<size_t>(x)] + "' (use . s r m)");
            out.set(x, curY, z, m, 0.0);
        }
        ++z;
        --rowsLeft;
    }
    if (nx == 0) { if (err) *err = "arquivo sem 'grade nx ny nz'"; return false; }
    if (rowsLeft != 0) { if (err) *err = "a última camada ficou com linhas faltando"; return false; }
    return true;
}

// --- Corpos embutidos (desenhos em camadas; y = 0 é o chão; nas camadas, as linhas são z = 0.. e as colunas x = 0..) ------------------

/// QUADRÚPEDE (10 × 5 × 8, 168 voxels: 48 de músculo, 16 de osso... ver o desenho): tronco de 2 camadas (10 × 6) com a borda rígida e o miolo mole, sobre
/// 4 pernas de 2 × 2 voxels e 3 de altura: o voxel de cima de cada perna é osso (fêmur) e os 2 de baixo são músculo (pé). O corpo anda no
/// eixo x. Mesma ideia do quadrúpede de `presets.hpp` (6 × 3 × 4), em escala de 10³.
inline const char* quadrupede10Text() {
    return R"(# quadrúpede: tronco com borda rígida sobre 4 pernas (osso em cima, músculo embaixo)
grade 10 5 8
camada y=4
..........
rrrrrrrrrr
rssssssssr
rssssssssr
rssssssssr
rssssssssr
rrrrrrrrrr
..........
camada y=3
..........
rrrrrrrrrr
rssssssssr
rssssssssr
rssssssssr
rssssssssr
rrrrrrrrrr
..........
camada y=2
..........
rr......rr
rr......rr
..........
..........
rr......rr
rr......rr
..........
camada y=1
..........
mm......mm
mm......mm
..........
..........
mm......mm
mm......mm
..........
camada y=0
..........
mm......mm
mm......mm
..........
..........
mm......mm
mm......mm
..........
)";
}

/// LAGARTA (10 × 3 × 4, 120 voxels): três camadas ao longo de x: músculo embaixo (a barriga, que empurra o chão), mole no meio e músculo em
/// cima (o dorso). Dorso e barriga em contrafase dobram o corpo (arco) e uma onda de fase ao longo de x (peristalse) o faz andar: é o ritmo
/// que a rodada tem de achar. Sem osso (a lagarta de verdade não tem esqueleto); mesma ideia da lagarta de `presets.hpp`.
inline const char* lagarta10Text() {
    return R"(# lagarta: barriga e dorso de músculo, miolo mole, sem osso
grade 10 3 4
camada y=2
mmmmmmmmmm
mmmmmmmmmm
mmmmmmmmmm
mmmmmmmmmm
camada y=1
ssssssssss
ssssssssss
ssssssssss
ssssssssss
camada y=0
mmmmmmmmmm
mmmmmmmmmm
mmmmmmmmmm
mmmmmmmmmm
)";
}

/// HEXÁPODE (10 × 5 × 4, 98 voxels): tronco de 2 camadas (10 × 4, borda rígida, miolo mole) sobre 6 pernas de 1 voxel de lado e 3 de altura
/// (3 pares, em x = 1, 4 e 8, nas bordas z = 0 e z = 3): osso em cima e 2 de músculo embaixo. Como o inseto: a marcha em tripé (3 pernas
/// de cada vez) é o ritmo que a rodada tem de achar.
inline const char* hexapode10Text() {
    return R"(# hexápode: tronco com borda rígida sobre 6 pernas finas (osso em cima, músculo embaixo)
grade 10 5 4
camada y=4
rrrrrrrrrr
rssssssssr
rssssssssr
rrrrrrrrrr
camada y=3
rrrrrrrrrr
rssssssssr
rssssssssr
rrrrrrrrrr
camada y=2
.r..r...r.
..........
..........
.r..r...r.
camada y=1
.m..m...m.
..........
..........
.m..m...m.
camada y=0
.m..m...m.
..........
..........
.m..m...m.
)";
}

/// Nomes dos corpos embutidos (a mensagem de erro do `--fixed-grid` os lista).
inline std::vector<std::string> names() { return {"quadrupede10", "lagarta10", "hexapode10"}; }

/// Texto do desenho do corpo embutido `n`; vazio se o nome não existir.
inline std::string textByName(const std::string& n) {
    if (n == "quadrupede10") return quadrupede10Text();
    if (n == "lagarta10") return lagarta10Text();
    if (n == "hexapode10") return hexapode10Text();
    return "";
}

/// Coloca `g` no cubo N × N × N da rodada e devolve a cadeia de N³ caracteres '0'..'3' que o genoma guarda (`Genome::fixedGrid`; índice
/// x + N·(y + N·z)). O corpo fica centrado em x e z (a sobra, se ímpar, vai para o lado de menor índice... o deslocamento é (N − n) / 2
/// arredondado para baixo) e apoiado no chão (y = 0). Devolve "" e escreve a razão em `err` se a grade não couber em N³ ou não tiver nenhum
/// voxel de músculo (sem músculo o bicho não anda e a rodada seria inviável).
inline std::string placeInCube(const VoxelGrid& g, int N, std::string* err) {
    if (g.nx() > N || g.ny() > N || g.nz() > N) {
        if (err) *err = "a grade " + std::to_string(g.nx()) + "x" + std::to_string(g.ny()) + "x" + std::to_string(g.nz()) + " não cabe no cubo " + std::to_string(N) + "^3";
        return "";
    }
    if (g.count(Material::Muscle) == 0) { if (err) *err = "a grade não tem nenhum voxel de músculo"; return ""; }
    {   // um corpo de peças soltas não faz sentido (voxels que flutuariam): tudo tem de ser UMA componente (vizinhança de face)
        VoxelGrid probe = g;
        const int dropped = probe.keepLargestComponent();
        if (dropped > 0) { if (err) *err = "a grade tem " + std::to_string(dropped) + " voxels fora da maior componente conexa (peças soltas)"; return ""; }
    }
    const int ox = (N - g.nx()) / 2, oz = (N - g.nz()) / 2;
    std::string s(static_cast<size_t>(N) * N * N, '0');
    for (int z = 0; z < g.nz(); ++z)
        for (int y = 0; y < g.ny(); ++y)
            for (int x = 0; x < g.nx(); ++x)
                s[static_cast<size_t>((x + ox) + N * (y + N * (z + oz)))] = static_cast<char>('0' + static_cast<int>(g.material(x, y, z)));
    return s;
}

}  // namespace genese::natureza
