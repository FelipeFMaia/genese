// =============================================================================
// rotation.hpp — Rotação "média" de um corpo deformável
// -----------------------------------------------------------------------------
// Um corpo mole não tem orientação bem definida (ele deforma). A melhor rotação R
// que leva a forma de repouso à forma atual é a parte rotacional da matriz
//      A = Σ m_i (x_i - c)(X_i - C)ᵀ
// (x: posições atuais, X: de repouso, c e C: centros de massa).
// Usamos o método iterativo de Müller, Bender, Chentanez & Macklin (2016), "A
// Robust Method to Extract the Rotational Part of Deformations": robusto,
// barato e usando só funções determinísticas (detmath).
//
// Para que serve: medir quanto a criatura GIRA ao se mover. Quem caminha gira
// pouco; quem rola ou capota acumula centenas de graus.
// =============================================================================
#pragma once

#include <cmath>

#include "detmath.hpp"
#include "vec3.hpp"

namespace genese {

struct Quat {
    double w = 1, x = 0, y = 0, z = 0;

    Quat operator*(const Quat& b) const {
        return {w * b.w - x * b.x - y * b.y - z * b.z, w * b.x + x * b.w + y * b.z - z * b.y,
                w * b.y - x * b.z + y * b.w + z * b.x, w * b.z + x * b.y - y * b.x + z * b.w};
    }
    // Renormaliza o quaternion para norma 1 (corrige o erro de arredondamento acumulado).
    void normalize() {
        const double n = std::sqrt(w * w + x * x + y * y + z * z);
        w /= n; x /= n; y /= n; z /= n;
    }
    /// Colunas da matriz de rotação correspondente.
    void columns(Vec3& c0, Vec3& c1, Vec3& c2) const {
        c0 = {1 - 2 * (y * y + z * z), 2 * (x * y + w * z), 2 * (x * z - w * y)};
        c1 = {2 * (x * y - w * z), 1 - 2 * (x * x + z * z), 2 * (y * z + w * x)};
        c2 = {2 * (x * z + w * y), 2 * (y * z - w * x), 1 - 2 * (x * x + y * y)};
    }
};

/// Matriz 3×3 guardada por colunas.
struct Mat3Cols { Vec3 c0, c1, c2; };

/// Refina `q` para a rotação mais próxima de A (Müller et al. 2016). `q` é
/// usado como chute inicial: entre quadros, a rotação muda pouco, e 3 a 5
/// iterações bastam.
inline void extractRotation(const Mat3Cols& A, Quat& q, int iterations = 6) {
    for (int it = 0; it < iterations; ++it) {
        Vec3 r0, r1, r2;
        q.columns(r0, r1, r2);
        const Vec3 omega = (cross(r0, A.c0) + cross(r1, A.c1) + cross(r2, A.c2)) /
                           (std::fabs(dot(r0, A.c0) + dot(r1, A.c1) + dot(r2, A.c2)) + 1e-12);
        const double angle = length(omega);
        if (angle < 1e-12) break;
        const Vec3 axis = omega / angle;
        const double s = det::sin(0.5 * angle);
        Quat dq{det::cos(0.5 * angle), axis.x * s, axis.y * s, axis.z * s};
        q = dq * q;
        q.normalize();
    }
}

/// Ângulo (rad) da rotação entre dois quaternions unitários. Para ângulos pequenos
/// (de um quadro para o outro), 2·|parte vetorial de q_rel| é exato até ~10⁻⁶ rad.
inline double rotationBetween(const Quat& a, const Quat& b) {
    const Quat rel = b * Quat{a.w, -a.x, -a.y, -a.z};
    const double v = std::sqrt(rel.x * rel.x + rel.y * rel.y + rel.z * rel.z);
    return 2.0 * v;
}

}  // namespace genese
