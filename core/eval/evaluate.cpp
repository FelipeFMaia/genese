// =============================================================================
// evaluate.cpp — Implementação da avaliação (ver evaluate.hpp)
// =============================================================================
#include "evaluate.hpp"

#include <algorithm>
#include <cmath>

#include "../math/rotation.hpp"

namespace genese {

namespace {

void recordFrame(const SoftBody& body, Recorder& rec) {
    std::vector<float> f;
    f.reserve(body.positions().size() * 3);
    for (const Vec3& q : body.positions()) {
        f.push_back(static_cast<float>(q.x));
        f.push_back(static_cast<float>(q.y));
        f.push_back(static_cast<float>(q.z));
    }
    rec.frames.push_back(std::move(f));
    rec.times.push_back(body.time());
    rec.com.push_back(body.centerOfMass());
}

}  // namespace

EvalResult evaluate(SoftBody& body, const SimParams& params, const WorldParams& world, double duration,
                    Recorder* rec) {
    EvalResult r;
    if (body.numVoxels() == 0) {
        r.valid = false;
        r.reason = "corpo vazio";
        return r;
    }

    const int totalFrames = static_cast<int>(std::lround(duration / params.frameDt));
    const int settleFrames = static_cast<int>(std::lround(params.settleTime / params.frameDt));
    // Verificar o volume de todos os voxels a cada quadro custa caro, então fazemos
    // a cada 6 quadros (10 vezes por segundo): o bastante para pegar inversões.
    constexpr int kVolumeCheckEvery = 6;

    if (rec) recordFrame(body, *rec);

    // Estado para as métricas de comportamento.
    const std::vector<Vec3> rest = body.positions();  // forma de repouso (para a rotação)
    const std::vector<double>& mass = body.masses();
    const Vec3 restCom = body.centerOfMass();
    Quat q, qWindow, qStart;       // orientação "média" do corpo (Müller et al. 2016)
    int tiltedFrames = 0, tiltMeasured = 0;
    constexpr int kRotationWindow = 30;      // 0,5 s: a oscilação da marcha se cancela na janela; rolar acumula
    const double kTiltCos = 0.70710678118654752;  // inclinação de 45°
    Vec3 lastCom;
    double workAtStart = 0.0;
    int airborneFrames = 0, measuredFrames = 0;
    double feetSum = 0.0;
    constexpr double kContactHeight = 1e-4;  // ponto a menos de 0,1 mm do chão = tocando

    for (int f = 1; f <= totalFrames; ++f) {
        body.stepFrame(world);
        r.frames = f;

        const Vec3 com = body.centerOfMass();
        if (f == settleFrames) {
            r.comStart = com;
            lastCom = com;
            workAtStart = body.muscleWork();
        }
        if (f > settleFrames) {
            // Caminho: soma dos passos horizontais do centro de massa.
            const double sx = com.x - lastCom.x, sz = com.z - lastCom.z;
            r.pathLength += std::sqrt(sx * sx + sz * sz);
            lastCom = com;
            // Pés no chão (regiões de contato separadas); 0 = no ar. A cada 2 quadros (30 Hz) basta.
            if ((f - settleFrames) % 2 == 0) {
                const int feetNow = body.countContactRegions(kContactHeight);
                feetSum += feetNow;
                airborneFrames += feetNow == 0 ? 1 : 0;
                ++measuredFrames;
            }
        }
        // Rotação média do corpo (a cada quadro, com chute inicial do quadro anterior).
        {
            Mat3Cols A;
            const std::vector<Vec3>& x = body.positions();
            for (size_t i = 0; i < x.size(); ++i) {
                const Vec3 a = (x[i] - com) * mass[i], b = rest[i] - restCom;
                A.c0 += a * b.x; A.c1 += a * b.y; A.c2 += a * b.z;  // A += m·(x-c)(X-C)ᵀ
            }
            extractRotation(A, q);
            if (f == settleFrames) { qWindow = q; qStart = q; }
            if (f > settleFrames) {
                // Rotação LÍQUIDA por janela de 0,5 s (balançar não conta; rolar e capotar, sim).
                if ((f - settleFrames) % kRotationWindow == 0) {
                    r.rotationDeg += rotationBetween(qWindow, q) * (180.0 / det::PI);
                    qWindow = q;
                }
                // Capotado: o eixo "de cima" do corpo inclinado mais de 45° em relação ao início.
                Vec3 c0, c1, c2, s0, s1, s2;
                q.columns(c0, c1, c2);
                qStart.columns(s0, s1, s2);
                if (dot(c1, s1) < kTiltCos) ++tiltedFrames;
                ++tiltMeasured;
            }
        }

        // ---- Anti-trapaça / estabilidade ----
        if (!body.allFinite()) { r.valid = false; r.reason = "NaN/inf na simulação"; break; }
        const double vmax = body.maxSpeed();
        r.maxSpeedSeen = std::max(r.maxSpeedSeen, vmax);
        if (vmax > params.maxSpeed) { r.valid = false; r.reason = "velocidade impossível"; break; }
        if (f % kVolumeCheckEvery == 0) {
            const double mv = body.minVolumeRatio();
            r.minVolumeSeen = std::min(r.minVolumeSeen, mv);
            if (mv < params.minVolumeRatio) { r.valid = false; r.reason = "voxel invertido"; break; }
        }

        if (rec && f % rec->everyNFrames == 0) recordFrame(body, *rec);
    }

    r.comEnd = body.centerOfMass();
    if (!r.valid) {
        r.fitness = 0.0;
        return r;
    }
    const double dx = r.comEnd.x - r.comStart.x;
    const double dz = r.comEnd.z - r.comStart.z;
    r.distanceX = dx;
    r.fitness = std::sqrt(dx * dx + dz * dz);
    r.straightness = r.pathLength > 1e-9 ? r.fitness / r.pathLength : 0.0;
    r.airborne = measuredFrames ? static_cast<double>(airborneFrames) / measuredFrames : 0.0;
    r.feet = measuredFrames ? feetSum / measuredFrames : 0.0;
    r.tilted = tiltMeasured ? static_cast<double>(tiltedFrames) / tiltMeasured : 0.0;
    r.muscleWork = body.muscleWork() - workAtStart;
    const double weight = body.totalMass() * std::max(world.gravity, 0.1);
    r.costOfTransport = r.fitness > 1e-3 ? r.muscleWork / (weight * r.fitness) : 1e9;
    const double measured = (r.frames - settleFrames) * params.frameDt;
    r.speed = measured > 0 ? r.fitness / measured : 0.0;
    return r;
}

EvalResult evaluate(const VoxelGrid& grid, const OpenLoopController& ctrl, const SimParams& params,
                    const WorldParams& world, double duration, Recorder* rec) {
    SoftBody body(grid, params, ctrl);
    return evaluate(body, params, world, duration, rec);
}

}  // namespace genese
