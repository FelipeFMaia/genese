// =============================================================================
// vec3.hpp — Vetor 3D em precisão dupla
// -----------------------------------------------------------------------------
// Tipo básico usado por toda a física: posições, velocidades e gradientes.
//
// Convenção de eixos do projeto (a mesma do Three.js, usado no site):
//   x = frente (direção "natural" de caminhada)
//   y = cima   (a gravidade aponta para -y)
//   z = lateral
//
// Determinismo: só usamos + - * / e std::sqrt. Todas essas operações são
// "corretamente arredondadas" pelo padrão IEEE-754, então dão exatamente o mesmo
// resultado em x86 nativo e em WebAssembly. (Ver PROJETO_TECNICO.md, seção 4.2.)
// =============================================================================
#pragma once

#include <cmath>

namespace genese {

struct Vec3 {
    double x = 0.0, y = 0.0, z = 0.0;

    constexpr Vec3() = default;
    constexpr Vec3(double x_, double y_, double z_) : x(x_), y(y_), z(z_) {}

    constexpr Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    constexpr Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    constexpr Vec3 operator*(double s) const { return {x * s, y * s, z * s}; }
    constexpr Vec3 operator/(double s) const { return {x / s, y / s, z / s}; }
    constexpr Vec3 operator-() const { return {-x, -y, -z}; }

    Vec3& operator+=(const Vec3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    Vec3& operator-=(const Vec3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
    Vec3& operator*=(double s) { x *= s; y *= s; z *= s; return *this; }
};

constexpr Vec3 operator*(double s, const Vec3& v) { return v * s; }

/// Produto escalar.
constexpr double dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

/// Produto vetorial (regra da mão direita).
constexpr Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a.y * b.z - a.z * b.y,
            a.z * b.x - a.x * b.z,
            a.x * b.y - a.y * b.x};
}

/// Comprimento ao quadrado (evita a raiz quando só precisamos comparar).
constexpr double length2(const Vec3& v) { return dot(v, v); }

/// Comprimento euclidiano. std::sqrt é exato pelo IEEE-754, portanto determinístico.
inline double length(const Vec3& v) { return std::sqrt(dot(v, v)); }

/// true se algum componente for NaN ou infinito (usado pelos detectores de trapaça).
inline bool isFinite(const Vec3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

}  // namespace genese
