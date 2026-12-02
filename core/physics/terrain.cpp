// =============================================================================
// terrain.cpp — Gerador de pistas e utilitários do perfil de altura (ver terrain.hpp)
// -----------------------------------------------------------------------------
// O terreno é um perfil de altura H(x) em células de 5 cm (igual em toda a largura): degraus,
// cercas, buracos e lombadas sorteados por uma semente PCG32 (mesma semente = mesma pista no
// nativo, na GPU e no WASM), mais as pistas feitas à mão da calibração. Especificação em
// docs/ESPEC_TERRENO.md; o contato do corpo com o perfil está em SoftBody::solveTerrain.
// =============================================================================
#include "terrain.hpp"

#include <cmath>
#include <cstdio>

#include "../math/rng.hpp"

namespace genese {

// Nome do obstáculo em português, usado no JSON e nas fichas.
const char* obstacleName(Obstacle::Kind k) {
    switch (k) {
        case Obstacle::Kind::Step: return "degrau";
        case Obstacle::Kind::Fence: return "cerca";
        case Obstacle::Kind::Gap: return "buraco";
        case Obstacle::Kind::Bumps: return "lombadas";
    }
    return "?";
}

// Índice da célula (de largura `cell`, a partir de x0) que contém a coordenada x. A borda esquerda pertence à
// célula da direita.
long Terrain::cellOf(double x) const {
    // floor é uma operação exata (não depende da libm; ver core/math/detmath.hpp).
    return static_cast<long>(std::floor((x - x0) / cell));
}

namespace {

/// Converte um comprimento em número inteiro de células (pelo menos 1).
long cellsFor(double len, double cell) {
    const long n = static_cast<long>(std::lround(len / cell));
    return n < 1 ? 1 : n;
}

}  // namespace

// Terreno plano (H ≡ 0) com o mesmo tamanho de uma pista sorteada: serve ao teste de que o contato com
// terreno reproduz o chão plano antigo e ao braço de controle TR0 (`--track-spec flat`: mesma máquina, sem
// obstáculos). Com `mirror`, é simétrico em torno de x = 0.
Terrain makeFlat(const TrackSpec& spec) {
    Terrain t;
    if (spec.mirror) {
        // Espelhada: metade = startFlat + length + 2 m (como o lado positivo da pista comum), x0 = −metade EXATA (múltiplo da
        // célula), de modo que a célula de índice i e a de índice N−1−i sejam simétricas em torno de x = 0.
        const long half = cellsFor(spec.startFlat + spec.length + 2.0, t.cell);
        t.x0 = -static_cast<double>(half) * t.cell;
        t.height.assign(static_cast<size_t>(2 * half), 0.0);
        t.mirrored = true;
        return t;
    }
    t.x0 = -spec.behind;
    t.height.assign(static_cast<size_t>(cellsFor(spec.behind + spec.startFlat + spec.length + 2.0, t.cell)), 0.0);
    return t;
}

// Sorteia a pista de obstáculos de uma semente (degraus, cercas, buracos e lombadas, com tamanhos nas faixas
// do TrackSpec; a dificuldade cresce com x). O gerador é o PCG32, então a mesma semente dá a MESMA pista no
// nativo, na GPU e no WASM. Com `mirror`, o lado negativo é o espelho exato do positivo.
Terrain makeTrack(uint64_t seed, const TrackSpec& spec) {
    if (spec.mirror) {
        // Pista espelhada: sorteia a pista COMUM (mesma semente, mesma sequência do gerador: o lado positivo é igual ao da pista
        // sem espelho) e copia o perfil de x ≥ 0 para x < 0, invertendo o índice. Os obstáculos do lado negativo são os do positivo
        // com [xStart, xEnd] → [−xEnd, −xStart], em ordem crescente de x.
        TrackSpec plain = spec;
        plain.mirror = false;
        const Terrain u = makeTrack(seed, plain);
        Terrain t = makeFlat(spec);
        t.seed = seed;
        const long half = static_cast<long>(t.height.size()) / 2;
        const long base = static_cast<long>(std::lround(-u.x0 / u.cell));  // índice da célula que começa em x = 0 (= behind/cell)
        const long un = static_cast<long>(u.height.size());
        for (long k = 0; k < half; ++k) {
            const long src = base + k < un ? base + k : un - 1;
            const double h = u.height[static_cast<size_t>(src)];
            t.height[static_cast<size_t>(half + k)] = h;
            t.height[static_cast<size_t>(half - 1 - k)] = h;
        }
        for (size_t i = u.obstacles.size(); i-- > 0;) {
            const Obstacle& o = u.obstacles[i];
            Obstacle m = o;
            m.xStart = -o.xEnd;
            m.xEnd = -o.xStart;
            t.obstacles.push_back(m);
        }
        for (const Obstacle& o : u.obstacles) t.obstacles.push_back(o);
        return t;
    }
    Terrain t = makeFlat(spec);
    t.seed = seed;
    Rng rng(seed, 1013u);  // fluxo próprio: a pista não consome o sorteio da evolução
    const double c = t.cell;
    const long n = static_cast<long>(t.height.size());
    const long first = t.cellOf(spec.startFlat);                 // primeira célula com obstáculo
    const long last = t.cellOf(spec.startFlat + spec.length);    // depois daqui, só chão plano
    double level = 0.0;  // altura do chão "de base" no trecho atual (muda nos degraus)
    long i = first;

    auto fill = [&](long a, long b, double h) {  // células [a, b)
        for (long k = a; k < b && k < n; ++k)
            if (k >= 0) t.height[static_cast<size_t>(k)] = h;
    };
    // Tamanho sorteado em [lo, lo + (hi − lo)·dificuldade], com a dificuldade
    // crescendo de spec.easy (início da pista) até 1 (fim).
    auto sized = [&](double lo, double hi, long at) {
        const double prog = static_cast<double>(at - first) / static_cast<double>(last - first);
        const double diff = spec.easy + (1.0 - spec.easy) * (prog < 0 ? 0 : prog > 1 ? 1 : prog);
        return lo + (hi - lo) * diff * rng.uniform();
    };

    while (i < last) {
        const int kind = static_cast<int>(rng.nextU32() % 4u);
        Obstacle ob;
        ob.xStart = t.cellLeft(i);
        if (kind == 0) {  // degrau: sobe ou desce e permanece
            double d = sized(spec.stepMin, spec.stepMax, i);
            if (rng.uniform() < 0.5) d = -d;
            if (std::fabs(level + d) > spec.maxLevel) d = -d;  // não deixa o chão subir ou descer demais
            level += d;
            ob.kind = Obstacle::Kind::Step;
            ob.size = d;
            ob.xEnd = t.cellLeft(i + 1);
        } else if (kind == 1) {  // cerca: trecho curto mais alto
            const double h = sized(spec.fenceMin, spec.fenceMax, i);
            const long w = cellsFor(spec.fenceThickMin + (spec.fenceThickMax - spec.fenceThickMin) * rng.uniform(), c);
            fill(i, i + w, level + h);
            ob.kind = Obstacle::Kind::Fence;
            ob.size = h;
            i += w;
            ob.xEnd = t.cellLeft(i);
        } else if (kind == 2) {  // buraco: fundo a holeDepth abaixo do chão
            const long w = cellsFor(sized(spec.holeMin, spec.holeMax, i), c);
            fill(i, i + w, level - spec.holeDepth);
            ob.kind = Obstacle::Kind::Gap;
            ob.size = static_cast<double>(w) * c;
            i += w;
            ob.xEnd = t.cellLeft(i);
        } else {  // lombadas: alturas aleatórias a cada 10 cm, por 0,6 a 1,0 m
            const double hmax = sized(spec.bumpMin, spec.bumpMax, i);
            const long len = cellsFor(0.6 + 0.4 * rng.uniform(), c);
            for (long k = 0; k < len; k += 2) fill(i + k, i + k + 2, level + hmax * rng.uniform());
            ob.kind = Obstacle::Kind::Bumps;
            ob.size = hmax;
            i += len;
            ob.xEnd = t.cellLeft(i);
        }
        t.obstacles.push_back(ob);
        // Chão plano até o próximo obstáculo, na altura de base atual.
        const long g = cellsFor(spec.gapMin + (spec.gapMax - spec.gapMin) * rng.uniform(), c);
        fill(i, i + g, level);
        i += g;
    }
    fill(i, n, level);  // o resto da pista fica na última altura de base
    return t;
}

// Pista com UM obstáculo de tamanho dado, na largada (calibração dos obstáculos, docs/PLANO_TERRENO_2026-11-22.md).
Terrain makeSingleObstacle(Obstacle::Kind kind, double size, const TrackSpec& specIn) {
    TrackSpec spec = specIn;
    spec.mirror = false;  // a calibração mede um obstáculo, no sentido +x
    Terrain t = makeFlat(spec);
    t.seed = 0;  // feita à mão, não sorteada
    const double c = t.cell;
    const long n = static_cast<long>(t.height.size());
    const long i = t.cellOf(spec.startFlat);
    Obstacle ob;
    ob.kind = kind;
    ob.xStart = t.cellLeft(i);
    ob.size = size;
    auto fill = [&](long a, long b, double h) {
        for (long k = a; k < b && k < n; ++k)
            if (k >= 0) t.height[static_cast<size_t>(k)] = h;
    };
    long end = i + 1;
    switch (kind) {
        case Obstacle::Kind::Step:
            fill(i, n, size);  // sobe e fica
            break;
        case Obstacle::Kind::Fence:
            end = i + cellsFor(0.15, c);
            fill(i, end, size);
            break;
        case Obstacle::Kind::Gap: {
            end = i + cellsFor(size, c);
            fill(i, end, -spec.holeDepth);
            ob.size = static_cast<double>(end - i) * c;  // a largura de fato (múltiplo da célula)
            break;
        }
        case Obstacle::Kind::Bumps: {
            Rng rng(0x42554D5053ULL /* "BUMPS" */, 1u);
            const long len = cellsFor(0.8, c);
            end = i + len;
            for (long k = 0; k < len; k += 2) fill(i + k, i + k + 2, size * rng.uniform());
            break;
        }
    }
    ob.xEnd = t.cellLeft(end);
    t.obstacles.push_back(ob);
    return t;
}

// Poço para o teste de fuga: chão plano com um buraco entre x = −halfWidth e +halfWidth; o corpo começa no centro
// e cai. Se escalar a parede, o "exploit" fica visível (genese-trackcal, etapa da parede).
Terrain makePit(double halfWidth, double depth, const TrackSpec& specIn) {
    TrackSpec spec = specIn;
    spec.mirror = false;
    Terrain t = makeFlat(spec);
    const long a = t.cellOf(-halfWidth), b = t.cellOf(halfWidth);
    for (long k = a; k < b; ++k)
        if (k >= 0 && k < static_cast<long>(t.height.size())) t.height[static_cast<size_t>(k)] = -depth;
    Obstacle ob;
    ob.kind = Obstacle::Kind::Gap;
    ob.xStart = t.cellLeft(a);
    ob.xEnd = t.cellLeft(b);
    ob.size = ob.xEnd - ob.xStart;
    t.obstacles.push_back(ob);
    return t;
}

// Serializa a pista (perfil de altura e lista de obstáculos) para o visualizador e o site.
std::string terrainToJson(const Terrain& t) {
    std::string s;
    char buf[160];
    std::snprintf(buf, sizeof buf, "{\"x0\":%.6g,\"cell\":%.6g,\"seed\":%llu,\"height\":[", t.x0, t.cell,
                  static_cast<unsigned long long>(t.seed));
    s += buf;
    for (size_t i = 0; i < t.height.size(); ++i) {
        std::snprintf(buf, sizeof buf, "%s%.4f", i ? "," : "", t.height[i]);
        s += buf;
    }
    s += "]";
    if (t.mirrored) s += ",\"mirrored\":1";  // só nas pistas espelhadas (o JSON das antigas fica igual)
    s += ",\"obstacles\":[";
    for (size_t i = 0; i < t.obstacles.size(); ++i) {
        const Obstacle& o = t.obstacles[i];
        std::snprintf(buf, sizeof buf, "%s{\"kind\":\"%s\",\"x0\":%.4f,\"x1\":%.4f,\"size\":%.4f}", i ? "," : "",
                      obstacleName(o.kind), o.xStart, o.xEnd, o.size);
        s += buf;
    }
    s += "]}";
    return s;
}

}  // namespace genese
