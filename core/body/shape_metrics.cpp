// =============================================================================
// shape_metrics.cpp — Casco convexo exato (inteiros) e medidas de forma do corpo
// -----------------------------------------------------------------------------
// Ver shape_metrics.hpp para o significado das medidas. Aqui está o ALGORITMO do casco.
//
// O casco convexo de um corpo de voxels é o casco dos cantos (pontos de coordenadas
// inteiras) dos voxels ocupados. Como os pontos são inteiros, todos os testes
// geométricos (de que lado de um plano está um ponto, área de polígono, determinante)
// são feitos com int64 e ficam EXATOS: não há tolerância, e o resultado não depende da
// máquina. O método é deliberadamente simples (e fácil de defender), em 4 passos:
//
//   1. Reunir os cantos dos voxels ocupados (no máximo (N+1)³ pontos distintos).
//   2. Podar: um ponto que está ESTRITAMENTE ENTRE dois outros pontos da mesma linha
//      (em x, em y ou em z) não pode ser vértice do casco; sobram as "pontas" (nas 3
//      direções ao mesmo tempo). Isso reduz de ~1.300 para poucas centenas de candidatos
//      sem alterar o casco (todo vértice do casco sobrevive à poda).
//   3. Achar os planos de suporte: para cada trinca de candidatos que não seja colinear,
//      o plano que passa por ela é uma FACE do casco se todos os outros candidatos
//      estiverem do mesmo lado (ou sobre ele). Cada plano é guardado uma vez, com a
//      normal reduzida pelo mdc e voltada para fora (chave de um std::map: ordem fixa).
//   4. Para cada plano, os candidatos sobre ele formam um polígono convexo (a face):
//      pega-se o contorno por cadeia monótona de Andrew (em 2D, projetando no eixo de
//      maior componente da normal) e divide-se em triângulos em leque. O casco é a
//      soma dos tetraedros (O, face triangulada), com O = um vértice do casco; o
//      determinante de cada tetraedro é 6 × o volume. Soma de inteiros = 6·V_casco exato.
//
// Custo: O(n³) trincas × (poucas verificações em média) para n candidatos; ~dezenas de ms
// em corpos 10³ típicos. Não está no caminho da simulação; é só análise.
// =============================================================================
#include "body/shape_metrics.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <vector>

namespace genese::shape {
namespace {

using i64 = long long;
struct P3 { int x, y, z; };

inline i64 gcd64(i64 a, i64 b) { a = std::llabs(a); b = std::llabs(b); while (b) { i64 t = a % b; a = b; b = t; } return a; }

/// Produto vetorial (b − a) × (c − a), em inteiros de 64 bits.
inline std::array<i64, 3> crossOf(const P3& a, const P3& b, const P3& c) {
    const i64 ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z;
    const i64 vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
    return {uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx};
}

/// Passos 1 e 2: os cantos dos voxels ocupados, já podados (só as "pontas" nos 3 eixos),
/// em ordem fixa (x mais externo, depois y, depois z: a ordem do laço).
std::vector<P3> candidateCorners(const VoxelGrid& g) {
    const int cx = g.nx() + 1, cy = g.ny() + 1, cz = g.nz() + 1;
    auto idx = [&](int x, int y, int z) { return x + cx * (y + cy * z); };
    std::vector<uint8_t> has(static_cast<size_t>(cx) * cy * cz, 0);
    for (int z = 0; z < g.nz(); ++z)
        for (int y = 0; y < g.ny(); ++y)
            for (int x = 0; x < g.nx(); ++x)
                if (g.filled(x, y, z))
                    for (int d = 0; d < 8; ++d) has[idx(x + (d & 1), y + ((d >> 1) & 1), z + ((d >> 2) & 1))] = 1;
    // Para cada linha em cada eixo: menor e maior posição com ponto. Um ponto é "ponta"
    // naquele eixo se coincide com um desses extremos.
    std::vector<int> loX(cy * cz, 1 << 20), hiX(cy * cz, -1), loY(cx * cz, 1 << 20), hiY(cx * cz, -1),
        loZ(cx * cy, 1 << 20), hiZ(cx * cy, -1);
    for (int z = 0; z < cz; ++z)
        for (int y = 0; y < cy; ++y)
            for (int x = 0; x < cx; ++x)
                if (has[idx(x, y, z)]) {
                    loX[y + cy * z] = std::min(loX[y + cy * z], x); hiX[y + cy * z] = std::max(hiX[y + cy * z], x);
                    loY[x + cx * z] = std::min(loY[x + cx * z], y); hiY[x + cx * z] = std::max(hiY[x + cx * z], y);
                    loZ[x + cx * y] = std::min(loZ[x + cx * y], z); hiZ[x + cx * y] = std::max(hiZ[x + cx * y], z);
                }
    std::vector<P3> pts;
    for (int z = 0; z < cz; ++z)
        for (int y = 0; y < cy; ++y)
            for (int x = 0; x < cx; ++x) {
                if (!has[idx(x, y, z)]) continue;
                const bool endX = (x == loX[y + cy * z] || x == hiX[y + cy * z]);
                const bool endY = (y == loY[x + cx * z] || y == hiY[x + cx * z]);
                const bool endZ = (z == loZ[x + cx * y] || z == hiZ[x + cx * y]);
                if (endX && endY && endZ) pts.push_back({x, y, z});
            }
    return pts;
}

/// Área × 2 (com sinal) do giro o→a→b em 2D: > 0 = giro anti-horário.
inline i64 cross2(i64 ox, i64 oy, i64 ax, i64 ay, i64 bx, i64 by) { return (ax - ox) * (by - oy) - (ay - oy) * (bx - ox); }

}  // namespace

// Implementa os 4 passos descritos no topo do arquivo e devolve 6 × o volume do casco convexo,
// como inteiro exato. Soma de |det| dos tetraedros (O, triângulo da face), com O = um vértice do casco.
long long convexHullVolume6(const VoxelGrid& g) {
    if (g.countFilled() == 0) return 0;
    const std::vector<P3> P = candidateCorners(g);
    const int n = static_cast<int>(P.size());

    // Passo 3: planos de suporte (chave = normal reduzida e voltada para fora, e d = n·p).
    std::map<std::array<i64, 4>, int> planes;
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j)
            for (int k = j + 1; k < n; ++k) {
                std::array<i64, 3> nr = crossOf(P[i], P[j], P[k]);
                if (nr[0] == 0 && nr[1] == 0 && nr[2] == 0) continue;  // colinear: não define plano
                bool pos = false, neg = false;
                for (int m = 0; m < n && !(pos && neg); ++m) {
                    const i64 s = nr[0] * (P[m].x - P[i].x) + nr[1] * (P[m].y - P[i].y) + nr[2] * (P[m].z - P[i].z);
                    if (s > 0) pos = true;
                    else if (s < 0) neg = true;
                }
                if (pos && neg) continue;  // há pontos dos dois lados: não é face do casco
                if (pos) { nr[0] = -nr[0]; nr[1] = -nr[1]; nr[2] = -nr[2]; }  // normal para fora: todos com s ≤ 0
                const i64 gg = std::max<i64>(1, gcd64(gcd64(nr[0], nr[1]), nr[2]));
                nr[0] /= gg; nr[1] /= gg; nr[2] /= gg;
                const i64 d = nr[0] * P[i].x + nr[1] * P[i].y + nr[2] * P[i].z;
                planes.emplace(std::array<i64, 4>{nr[0], nr[1], nr[2], d}, 0);
            }

    // Passo 4: cada plano → polígono convexo → leque de triângulos → tetraedros com O.
    const P3 O = P[0];
    i64 vol6 = 0;
    for (const auto& kv : planes) {
        const std::array<i64, 4>& pl = kv.first;
        // Eixo de projeção = o de maior |componente| da normal (o polígono não degenera nele).
        int axis = 0;
        if (std::llabs(pl[1]) > std::llabs(pl[axis])) axis = 1;
        if (std::llabs(pl[2]) > std::llabs(pl[axis])) axis = 2;
        struct Q { i64 u, v; int idx; };
        std::vector<Q> q;
        for (int m = 0; m < n; ++m) {
            if (pl[0] * P[m].x + pl[1] * P[m].y + pl[2] * P[m].z != pl[3]) continue;  // fora do plano
            const i64 c[3] = {P[m].x, P[m].y, P[m].z};
            q.push_back({c[(axis + 1) % 3], c[(axis + 2) % 3], m});
        }
        std::sort(q.begin(), q.end(), [](const Q& a, const Q& b) { return a.u != b.u ? a.u < b.u : a.v < b.v; });
        if (q.size() < 3) continue;
        // Cadeia monótona de Andrew (inferior e superior), sem pontos colineares.
        std::vector<Q> h(2 * q.size());
        size_t t = 0;
        for (size_t a = 0; a < q.size(); ++a) {
            while (t >= 2 && cross2(h[t - 2].u, h[t - 2].v, h[t - 1].u, h[t - 1].v, q[a].u, q[a].v) <= 0) --t;
            h[t++] = q[a];
        }
        for (size_t a = q.size() - 1, lo = t + 1; a-- > 0;) {
            while (t >= lo && cross2(h[t - 2].u, h[t - 2].v, h[t - 1].u, h[t - 1].v, q[a].u, q[a].v) <= 0) --t;
            h[t++] = q[a];
        }
        --t;  // o último ponto repete o primeiro
        if (t < 3) continue;
        // Leque a partir de h[0]; o determinante dos 3 vetores a partir de O vale 6 × o volume do tetraedro.
        const P3& a = P[h[0].idx];
        for (size_t s = 1; s + 1 < t; ++s) {
            const P3& b = P[h[s].idx];
            const P3& c = P[h[s + 1].idx];
            const i64 ax = a.x - O.x, ay = a.y - O.y, az = a.z - O.z;
            const i64 bx = b.x - O.x, by = b.y - O.y, bz = b.z - O.z;
            const i64 cx = c.x - O.x, cy = c.y - O.y, cz = c.z - O.z;
            const i64 det = ax * (by * cz - bz * cy) - ay * (bx * cz - bz * cx) + az * (bx * cy - by * cx);
            vol6 += std::llabs(det);
        }
    }
    return vol6;
}

// Ramificação = 1 − V ÷ V_casco. Usa 6V ÷ 6V_casco, a razão de dois inteiros exatos: um corpo
// convexo dá 0; quanto mais pernas e reentrâncias, mais perto de 1.
double branching(const VoxelGrid& g) {
    const int v = g.countFilled();
    if (v == 0) return 0.0;
    // 1 − V ÷ V_casco = 1 − 6V ÷ (6·V_casco): uma divisão IEEE de dois inteiros exatos.
    return 1.0 - 6.0 * static_cast<double>(v) / static_cast<double>(convexHullVolume6(g));
}

namespace {
/// Lados da caixa envolvente dos voxels ocupados (em voxels); 0,0,0 se a grade está vazia.
void boundingExtents(const VoxelGrid& g, int ext[3]) {
    int lo[3] = {1 << 20, 1 << 20, 1 << 20}, hi[3] = {-1, -1, -1};
    for (int z = 0; z < g.nz(); ++z)
        for (int y = 0; y < g.ny(); ++y)
            for (int x = 0; x < g.nx(); ++x)
                if (g.filled(x, y, z)) {
                    const int c[3] = {x, y, z};
                    for (int a = 0; a < 3; ++a) { lo[a] = std::min(lo[a], c[a]); hi[a] = std::max(hi[a], c[a]); }
                }
    for (int a = 0; a < 3; ++a) ext[a] = hi[a] >= 0 ? hi[a] - lo[a] + 1 : 0;
}
}  // namespace

// Altura (eixo y, "para cima") dividida pelo maior lado horizontal da caixa envolvente.
double heightOverLength(const VoxelGrid& g) {
    int e[3];
    boundingExtents(g, e);
    if (e[0] == 0) return 0.0;
    return static_cast<double>(e[1]) / static_cast<double>(std::max(e[0], e[2]));  // y é "para cima"
}

// Preenche a ficha de forma de uma vez (caixa envolvente, casco, ramificação, altura ÷ comprimento).
// Grade vazia: tudo zero.
ShapeStats measure(const VoxelGrid& g) {
    ShapeStats s;
    s.voxels = g.countFilled();
    if (s.voxels == 0) return s;
    int e[3];
    boundingExtents(g, e);
    s.extentX = e[0]; s.extentY = e[1]; s.extentZ = e[2];
    s.hull6 = convexHullVolume6(g);
    s.branching = 1.0 - 6.0 * static_cast<double>(s.voxels) / static_cast<double>(s.hull6);
    s.heightOverLength = heightOverLength(g);
    return s;
}

}  // namespace genese::shape
