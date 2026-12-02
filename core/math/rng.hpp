// =============================================================================
// rng.hpp — Gerador de números pseudoaleatórios PCG32 (reprodutível)
// -----------------------------------------------------------------------------
// Algoritmos evolutivos dependem de sorteios (mutação, seleção, cruzamento).
// Para que um experimento seja REPRODUZÍVEL (mesma semente → mesmo resultado,
// em qualquer máquina e no navegador), não usamos rand(), std::random_device nem
// as distribuições da STL. As distribuições da STL, como std::normal_distribution,
// têm implementações diferentes em cada compilador.
//
// PCG32: M. E. O'Neill, "PCG: A Family of Simple Fast Space-Efficient
// Statistically Good Algorithms for Random Number Generation" (2014).
// Estado de 64 bits, saída de 32 bits, excelente qualidade estatística.
// =============================================================================
#pragma once

#include <cstdint>
#include <cmath>

#include "detmath.hpp"

namespace genese {

class Rng {
public:
    /// seed = semente; stream = "canal" independente (dois canais com a mesma
    /// semente geram sequências diferentes; útil para uma sequência por thread).
    explicit Rng(uint64_t seed = 42u, uint64_t stream = 54u) { reseed(seed, stream); }

    // Inicialização do PCG32 (O'Neill 2014, pcg32_srandom): zera o estado, avança uma vez, soma a semente e avança
    // de novo. Mesma semente e mesmo fluxo ⇒ a MESMA sequência em qualquer máquina (o gerador só usa inteiros).
    void reseed(uint64_t seed, uint64_t stream = 54u) {
        state_ = 0u;
        inc_ = (stream << 1u) | 1u;  // o incremento precisa ser ímpar
        nextU32();
        state_ += seed;
        nextU32();
    }

    /// Inteiro uniforme de 32 bits (núcleo do PCG32: LCG + permutação XSH-RR).
    uint32_t nextU32() {
        const uint64_t old = state_;
        state_ = old * 6364136223846793005ULL + inc_;
        const uint32_t xorshifted = static_cast<uint32_t>(((old >> 18u) ^ old) >> 27u);
        const uint32_t rot = static_cast<uint32_t>(old >> 59u);
        return (xorshifted >> rot) | (xorshifted << ((~rot + 1u) & 31u));
    }

    /// Double uniforme em [0, 1) com 53 bits de mantissa (usa duas saídas de 32 bits).
    double uniform() {
        const uint64_t a = nextU32() >> 5;  // 27 bits
        const uint64_t b = nextU32() >> 6;  // 26 bits
        return static_cast<double>(a * 67108864ULL + b) * (1.0 / 9007199254740992.0);
    }

    /// Double uniforme em [lo, hi).
    double uniform(double lo, double hi) { return lo + (hi - lo) * uniform(); }

    /// Inteiro uniforme em [0, n), sem viés (método de rejeição de Lemire, simplificado).
    uint32_t below(uint32_t n) {
        if (n <= 1u) return 0u;
        const uint32_t threshold = (~n + 1u) % n;  // = 2^32 mod n
        for (;;) {
            const uint32_t r = nextU32();
            if (r >= threshold) return r % n;
        }
    }

    /// true com probabilidade p.
    bool chance(double p) { return uniform() < p; }

    /// Normal padrão N(0,1) pelo método polar de Marsaglia, com det::log.
    double normal() {
        if (hasSpare_) { hasSpare_ = false; return spare_; }
        double u, v, s;
        do {
            u = uniform(-1.0, 1.0);
            v = uniform(-1.0, 1.0);
            s = u * u + v * v;
        } while (s >= 1.0 || s == 0.0);
        const double f = std::sqrt(-2.0 * det::log(s) / s);
        spare_ = v * f;
        hasSpare_ = true;
        return u * f;
    }

    /// Normal N(media, desvio).
    double normal(double mean, double sd) { return mean + sd * normal(); }

    /// Estado COMPLETO do gerador (inclui o normal "guardado" do método polar): para gravar e retomar uma rodada exatamente do ponto em
    /// que parou (checkpoint da evolução incremental; ver Evolution::saveState). Não altera a sequência.
    struct State { uint64_t state = 0, inc = 1; double spare = 0.0; bool hasSpare = false; };
    State save() const { return State{state_, inc_, spare_, hasSpare_}; }
    void restore(const State& s) { state_ = s.state; inc_ = s.inc; spare_ = s.spare; hasSpare_ = s.hasSpare; }

private:
    uint64_t state_ = 0, inc_ = 1;
    double spare_ = 0.0;
    bool hasSpare_ = false;
};

}  // namespace genese
