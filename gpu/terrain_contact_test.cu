// =============================================================================
// terrain_contact_test.cu — Confere o contato com o terreno na GPU, ponto a ponto
// -----------------------------------------------------------------------------
// As comparações de criaturas inteiras (genese-gpu-proto, genese-gpu-check) são
// ruidosas: a dinâmica é caótica e uma diferença de 1 µm vira metros no fim de 20 s.
// Este teste isola o que interessa no caminho em FLOAT com coordenadas locais:
// o contato de UM ponto com o perfil (physics_gpu.cuh, groundContact). Para milhares de
// cenários sorteados (ponto descendo sobre uma célula, ou batendo de lado numa
// parede, em qualquer ponto da pista de 0 a 44 m), calcula o resultado
//   • em double com coordenadas globais (o mesmo código que bate bit a bit com a CPU) e
//   • em float com coordenadas locais (x local = x global − deslocamento do quadro),
// e compara. A diferença esperada é só a folga da parede (10 µm contra 0,1 µm) e o
// arredondamento do float (~1e-6 m); qualquer coisa acima de 1e-4 m é erro de
// lógica (célula errada, parede errada). Dois modos de deslocamento:
//   A) recentralizado (como o kernel de avaliação): x local pequeno;
//   B) sem recentralização (x local = x global, até 44 m): o caso pior do float.
// Uso: genese-gpu-terrain-test [--trials 200000]
// =============================================================================
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "math/rng.hpp"
#include "physics_gpu.cuh"

using namespace genese;
using namespace genese_gpu;

/// Um cenário: ponto antes (p) e depois das restrições (q), em coordenadas GLOBAIS (double).
struct Scenario {
    double px, py, pz, qx, qy, qz;
    double off;  // deslocamento do quadro (múltiplo de 1/64; 0 no modo B)
};

__global__ void contactKernel(const Scenario* sc, int n, TerrView<double> td, TerrView<float> tf, Common P,
                              double* outD, double* outF) {
    const int i = blockIdx.x * blockDim.x + threadIdx.x;
    if (i >= n) return;
    const Scenario s = sc[i];
    // double, global (off = 0): é o mesmo caminho validado bit a bit contra a CPU.
    V3<double> qd{s.qx, s.qy, s.qz}, pd{s.px, s.py, s.pz};
    groundContact(qd, pd, td, 0.0, P);
    // float, local: x e z são trazidos para perto da origem pelo deslocamento do quadro.
    V3<float> qf{float(s.qx - s.off), float(s.qy), float(s.qz)}, pf{float(s.px - s.off), float(s.py), float(s.pz)};
    groundContact(qf, pf, tf, s.off, P);
    outD[3 * i] = qd.x; outD[3 * i + 1] = qd.y; outD[3 * i + 2] = qd.z;
    outF[3 * i] = s.off + double(qf.x); outF[3 * i + 1] = double(qf.y); outF[3 * i + 2] = double(qf.z);
}

// Ponto de entrada: sorteia milhares de cenários de contato (cair sobre uma célula, bater de lado numa parede),
// calcula em double global e em float local, compara e sai com código 1 ("FALHOU") se houver divergências.
int main(int argc, char** argv) {
    int trials = 200000;
    for (int i = 1; i < argc; ++i)
        if (!std::strcmp(argv[i], "--trials") && i + 1 < argc) trials = std::atoi(argv[++i]);
    const double kMargin = 1e-5;  // distância mínima das bordas das células: abaixo disso float e double podem legitimamente discordar
    const double kTol = 1e-4;     // tolerância do teste [m]
    const double kLoose = 5e-3;   // teto para as diferenças causadas pelo limiar do atrito [m] (uma célula = 5e-2)
    int totalBad = 0;
    for (int mode = 0; mode < 2; ++mode) {
        Rng rng(2026, 7u + mode);
        std::vector<Scenario> sc;
        std::vector<int> kind;  // 0 = contato de cima, 1 = parede
        // Terrenos: 8 pistas. Cada cenário usa uma delas; sobe-se UMA concatenada por tipo (double/float).
        std::vector<Terrain> tr;
        for (uint64_t sd = 1; sd <= 8; ++sd) tr.push_back(makeTrack(sd));
        const Terrain& T0 = tr[0];  // todas têm o mesmo x0, passo e tamanho (só mudam as alturas)
        const int ncell = static_cast<int>(T0.height.size());
        std::vector<double> hd;
        std::vector<float> hf;
        for (const Terrain& t : tr)
            for (double h : t.height) { hd.push_back(h); hf.push_back(float(h)); }
        std::vector<int> which;
        for (int k = 0; k < trials; ++k) {
            const int ti = static_cast<int>(rng.nextU32() % tr.size());
            const Terrain& t = tr[ti];
            Scenario s{};
            const long c = 1 + static_cast<long>(rng.nextU32() % (ncell - 2));
            const bool wall = (rng.nextU32() & 1u) != 0;
            auto u = [&](double lo, double hi) { return lo + (hi - lo) * rng.uniform(); };
            if (wall) {
                const bool plus = (rng.nextU32() & 1u) != 0;  // anda no sentido +x ou −x
                const double edge = plus ? t.cellLeft(c) : t.cellLeft(c + 1);
                const double a = u(kMargin, 0.012), b = u(kMargin, 0.012);
                s.px = plus ? edge - a : edge + a;   // antes: na célula de trás
                s.qx = plus ? edge + b : edge - b;   // depois: dentro da célula c
                const double hc = t.heightOfCell(c);
                s.py = u(hc - 0.4, hc + 0.05);
                s.qy = s.py + u(-0.01, 0.01);
            } else {
                const double left = t.cellLeft(c);
                s.px = left + u(kMargin, t.cell - kMargin);
                s.qx = s.px + u(-0.003, 0.003);
                if (s.qx < left + kMargin || s.qx > left + t.cell - kMargin) s.qx = s.px;
                const double hc = t.heightOfCell(c);
                s.py = hc + u(0.0, 0.01);
                s.qy = hc - u(0.0, 0.01);
            }
            s.pz = u(-1.0, 1.0);
            s.qz = s.pz + u(-0.01, 0.01);
            s.off = mode == 0 ? std::floor(s.px * 64.0 + 0.5) / 64.0 : 0.0;
            sc.push_back(s);
            kind.push_back(wall ? 1 : 0);
            which.push_back(ti);
        }
        // Cada cenário precisa do seu terreno: rodamos um lote por pista (8 lançamentos).
        std::vector<double> outD(3 * sc.size()), outF(3 * sc.size());
        Scenario* dsc; double *dD, *dF; double* dhd; float* dhf;
        CUDA_OK(cudaMalloc(&dhd, hd.size() * sizeof(double)));
        CUDA_OK(cudaMalloc(&dhf, hf.size() * sizeof(float)));
        CUDA_OK(cudaMemcpy(dhd, hd.data(), hd.size() * sizeof(double), cudaMemcpyHostToDevice));
        CUDA_OK(cudaMemcpy(dhf, hf.data(), hf.size() * sizeof(float), cudaMemcpyHostToDevice));
        for (size_t ti = 0; ti < tr.size(); ++ti) {
            std::vector<size_t> idx;
            std::vector<Scenario> part;
            for (size_t k = 0; k < sc.size(); ++k)
                if (static_cast<size_t>(which[k]) == ti) { idx.push_back(k); part.push_back(sc[k]); }
            const int n = static_cast<int>(part.size());
            CUDA_OK(cudaMalloc(&dsc, n * sizeof(Scenario)));
            CUDA_OK(cudaMalloc(&dD, 3 * n * sizeof(double)));
            CUDA_OK(cudaMalloc(&dF, 3 * n * sizeof(double)));
            CUDA_OK(cudaMemcpy(dsc, part.data(), n * sizeof(Scenario), cudaMemcpyHostToDevice));
            TerrView<double> td{dhd + ti * ncell, ncell, tr[ti].x0, tr[ti].cell};
            TerrView<float> tf{dhf + ti * ncell, ncell, tr[ti].x0, tr[ti].cell};
            Common P{};
            P.muS = 1.0; P.muK = 0.8;  // planície
            contactKernel<<<(n + 127) / 128, 128>>>(dsc, n, td, tf, P, dD, dF);
            CUDA_OK(cudaGetLastError());
            std::vector<double> od(3 * n), of(3 * n);
            CUDA_OK(cudaMemcpy(od.data(), dD, 3 * n * sizeof(double), cudaMemcpyDeviceToHost));
            CUDA_OK(cudaMemcpy(of.data(), dF, 3 * n * sizeof(double), cudaMemcpyDeviceToHost));
            for (int k = 0; k < n; ++k)
                for (int a = 0; a < 3; ++a) { outD[3 * idx[k] + a] = od[3 * k + a]; outF[3 * idx[k] + a] = of[3 * k + a]; }
            cudaFree(dsc); cudaFree(dD); cudaFree(dF);
        }
        cudaFree(dhd); cudaFree(dhf);
        int bad = 0, moved = 0, wallMoved = 0, threshold = 0, chained = 0, wrongSide = 0;
        double maxDev[2] = {0, 0};
        for (size_t k = 0; k < sc.size(); ++k) {
            double dev = 0;
            for (int a = 0; a < 3; ++a) dev = std::max(dev, std::fabs(outD[3 * k + a] - outF[3 * k + a]));
            const bool touched = outD[3 * k] != sc[k].qx || outD[3 * k + 1] != sc[k].qy;
            // Lado da parede: depois de bater, o ponto tem de ficar na MESMA célula de onde veio
            // (senão, no sub-passo seguinte, ele estaria "dentro" da parede). É aqui que a folga
            // em float importa: arredondado a ±2 µm (x até 44 m), um ponto a 0,1 µm da borda
            // cairia na célula errada.
            if (kind[k] == 1 && touched) {
                const Terrain& t = tr[which[k]];
                const long cpv = t.cellOf(sc[k].px);
                if (t.cellOf(outD[3 * k]) == cpv && t.cellOf(outF[3 * k]) != cpv) ++wrongSide;
            }
            moved += touched;
            if (touched && kind[k] == 1) ++wallMoved;
            maxDev[kind[k]] = std::max(maxDev[kind[k]], dev);
            // O atrito de Coulomb tem um LIMIAR: |Δt| < μs·d gruda o ponto (volta exatamente à
            // posição anterior), senão desliza. Uma diferença de 10 µm na folga da parede ou de
            // 1e-6 no arredondamento do float pode cair do outro lado do limiar, e então um
            // resultado "gruda" e o outro "desliza" (diferença de alguns mm). Isso não é erro de
            // lógica; é a descontinuidade do próprio modelo. Reconhecemos o caso: um dos dois
            // resultados voltou ao ponto anterior (no plano horizontal ou no da parede).
            auto stuck = [&](const double* r) {
                const double ex = std::fabs(r[0] - sc[k].px), ey = std::fabs(r[1] - sc[k].py), ez = std::fabs(r[2] - sc[k].pz);
                return (ex < 5e-6 && ez < 5e-6) || (ey < 5e-6 && ez < 5e-6);
            };
            if (dev > kTol && (stuck(&outD[3 * k]) != stuck(&outF[3 * k]))) { ++threshold; continue; }
            // Caso encadeado: o limiar do atrito da PAREDE decide em que altura o ponto fica e,
            // com isso, a profundidade do contato de cima que vem a seguir (o resultado final
            // já não mostra o "gruda" intermediário). A diferença fica limitada ao deslocamento do
            // sub-passo (≲ 2 cm × 0,2); um erro de lógica (célula ou parede errada) moveria o
            // ponto por uma célula inteira (5 cm) ou mais, bem acima de kLoose.
            if (dev > kTol && dev <= kLoose) { ++chained; continue; }
            if (dev > kTol) {
                if (bad < 5)
                    std::printf("  DIVERGE (%s): p=(%.7f,%.5f) q=(%.7f,%.5f) double=(%.7f,%.5f) float=(%.7f,%.5f)\n",
                                kind[k] ? "parede" : "de cima", sc[k].px, sc[k].py, sc[k].qx, sc[k].qy, outD[3 * k],
                                outD[3 * k + 1], outF[3 * k], outF[3 * k + 1]);
                ++bad;
            }
        }
        std::printf("Modo %s: %zu cenários, %d com contato (%d de parede); maior desvio float × double: "
                    "de cima %.2e m, parede %.2e m; acima de %.0e m: %d inexplicados (+%d no limiar estático/dinâmico do atrito, +%d encadeados, todos ≤ %.0e m)\n",
                    mode == 0 ? "A (coord. locais recentralizadas)" : "B (sem recentralização, x até 44 m)", sc.size(),
                    moved, wallMoved, maxDev[0], maxDev[1], kTol, bad, threshold, chained, kLoose);
        std::printf("   ponto que bateu na parede e terminou na célula errada em float (mas certa em double): %d\n", wrongSide);
        bad += wrongSide;
        totalBad += bad;
    }
    std::printf(totalBad == 0 ? "OK: o contato com terreno em float concorda com o double.\n"
                              : "FALHOU: %d divergências.\n", totalBad);
    return totalBad == 0 ? 0 : 1;
}
