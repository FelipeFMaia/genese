// =============================================================================
// detmath.hpp — Funções matemáticas DETERMINÍSTICAS (sin, cos, exp, log, tanh...)
// -----------------------------------------------------------------------------
// Por que não usar std::sin, std::exp etc.?
//
// O padrão IEEE-754 só garante resultado idêntico para + - * / e sqrt. As funções
// transcendentais (sin, exp, log...) vêm da biblioteca matemática do sistema, e
// cada uma implementa do seu jeito: a glibc (Linux nativo) e a musl (usada pelo
// Emscripten/WebAssembly) podem diferir no último bit.
//
// Numa simulação de corpo mole, uma diferença de 1 bit cresce de forma caótica:
// depois de alguns segundos, a criatura "treinada" no terminal andaria diferente
// no site. Para evitar isso, implementamos aqui as funções usando SOMENTE
// operações básicas, numa ordem fixa. O resultado é o mesmo em qualquer máquina.
//
// Precisão: erro relativo da ordem de 1e-15 a 1e-12, mais que suficiente para
// física e redes neurais. (O teste tests/test_core.cpp compara com a libm.)
//
// IMPORTANTE: compilar SEM -ffast-math e com -ffp-contract=off (ver CMakeLists),
// senão o compilador pode fundir a*b+c numa instrução FMA e mudar o arredondamento.
// =============================================================================
#pragma once

#include <cmath>   // apenas std::floor, std::ldexp, std::frexp: são operações exatas
#include <cstdint>

namespace genese::det {

constexpr double PI = 3.14159265358979323846;
constexpr double TWO_PI = 6.28318530717958647692;
constexpr double HALF_PI = 1.57079632679489661923;
constexpr double LN2 = 0.69314718055994530942;

// -----------------------------------------------------------------------------
// Seno
// 1) Redução de faixa: r = x - k·2π, com r em [-π, π].
// 2) Simetria: sin(π - r) = sin(r), o que leva r para [-π/2, π/2].
// 3) Série de Taylor até r^17 em forma de Horner. Em |r| <= π/2 o primeiro termo
//    desprezado (r^19/19!) é < 5e-14.
// -----------------------------------------------------------------------------
inline double sin(double x) {
    const double k = std::floor(x / TWO_PI + 0.5);  // floor é exato
    double r = x - k * TWO_PI;                       // r em [-π, π]
    if (r > HALF_PI) r = PI - r;
    else if (r < -HALF_PI) r = -PI - r;
    const double r2 = r * r;
    // Coeficientes 1/n! com sinais alternados: 1/3!, 1/5!, ..., 1/17!
    double p = 1.0 / 355687428096000.0;          // +1/17!
    p = p * r2 - 1.0 / 1307674368000.0;          // -1/15!
    p = p * r2 + 1.0 / 6227020800.0;             // +1/13!
    p = p * r2 - 1.0 / 39916800.0;               // -1/11!
    p = p * r2 + 1.0 / 362880.0;                 // +1/9!
    p = p * r2 - 1.0 / 5040.0;                   // -1/7!
    p = p * r2 + 1.0 / 120.0;                    // +1/5!
    p = p * r2 - 1.0 / 6.0;                      // -1/3!
    return r + r * r2 * p;
}

/// cos(x) = sin(x + π/2)
inline double cos(double x) { return det::sin(x + HALF_PI); }

// -----------------------------------------------------------------------------
// Exponencial
// e^x = 2^k · e^r, com k = round(x / ln2) e |r| <= ln2/2 ≈ 0,347.
// e^r sai por Taylor até r^13 (erro < 1e-16 nessa faixa); 2^k sai por ldexp,
// que é exato (apenas soma k ao expoente do número em ponto flutuante).
// -----------------------------------------------------------------------------
inline double exp(double x) {
    if (x > 709.0) x = 709.0;     // evita overflow para +inf
    if (x < -745.0) return 0.0;   // abaixo disso o resultado é 0 em double
    const double k = std::floor(x / LN2 + 0.5);
    const double r = x - k * LN2;
    double p = 1.0 / 6227020800.0;               // 1/13!
    p = p * r + 1.0 / 479001600.0;               // 1/12!
    p = p * r + 1.0 / 39916800.0;                // 1/11!
    p = p * r + 1.0 / 3628800.0;                 // 1/10!
    p = p * r + 1.0 / 362880.0;                  // 1/9!
    p = p * r + 1.0 / 40320.0;                   // 1/8!
    p = p * r + 1.0 / 5040.0;                    // 1/7!
    p = p * r + 1.0 / 720.0;                     // 1/6!
    p = p * r + 1.0 / 120.0;                     // 1/5!
    p = p * r + 1.0 / 24.0;                      // 1/4!
    p = p * r + 1.0 / 6.0;                       // 1/3!
    p = p * r + 0.5;                             // 1/2!
    p = p * r + 1.0;                             // 1/1!
    p = p * r + 1.0;                             // 1/0!
    return std::ldexp(p, static_cast<int>(k));
}

// -----------------------------------------------------------------------------
// Logaritmo natural (x > 0)
// x = m · 2^e, com m em [√½, √2). Então ln x = e·ln2 + ln m, e
// ln m = 2·atanh(s), com s = (m-1)/(m+1) e |s| < 0,172. A série de atanh
// converge rápido; 12 termos dão erro < 1e-16.
// -----------------------------------------------------------------------------
inline double log(double x) {
    if (!(x > 0.0)) return -1.0e308;  // domínio inválido: valor "muito negativo"
    int e = 0;
    double m = std::frexp(x, &e);     // x = m·2^e, m em [0,5; 1): exato
    if (m < 0.70710678118654752440) { m *= 2.0; e -= 1; }  // m em [√½, √2)
    const double s = (m - 1.0) / (m + 1.0);
    const double s2 = s * s;
    double p = 1.0 / 23.0;
    p = p * s2 + 1.0 / 21.0;
    p = p * s2 + 1.0 / 19.0;
    p = p * s2 + 1.0 / 17.0;
    p = p * s2 + 1.0 / 15.0;
    p = p * s2 + 1.0 / 13.0;
    p = p * s2 + 1.0 / 11.0;
    p = p * s2 + 1.0 / 9.0;
    p = p * s2 + 1.0 / 7.0;
    p = p * s2 + 1.0 / 5.0;
    p = p * s2 + 1.0 / 3.0;
    p = p * s2 + 1.0;
    return static_cast<double>(e) * LN2 + 2.0 * s * p;
}

/// Tangente hiperbólica: tanh(x) = (e^{2x} - 1) / (e^{2x} + 1), saturando em ±1.
inline double tanh(double x) {
    if (x > 20.0) return 1.0;
    if (x < -20.0) return -1.0;
    const double e2 = det::exp(2.0 * x);
    return (e2 - 1.0) / (e2 + 1.0);
}

/// Sigmoide logística: 1 / (1 + e^{-x}), com saída em (0, 1).
inline double sigmoid(double x) { return 1.0 / (1.0 + det::exp(-x)); }

/// Gaussiana sem normalização: e^{-x²}, com pico 1 em x = 0. Muito usada em CPPNs (gera simetria).
inline double gauss(double x) { return det::exp(-x * x); }

}  // namespace genese::det
