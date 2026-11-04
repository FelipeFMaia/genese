// =============================================================================
// evaluate.cpp — Implementação da avaliação (ver evaluate.hpp)
// =============================================================================
#include "evaluate.hpp"

#include <algorithm>
#include <cmath>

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

    for (int f = 1; f <= totalFrames; ++f) {
        body.stepFrame(world);
        r.frames = f;

        if (f == settleFrames) r.comStart = body.centerOfMass();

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
    return r;
}

EvalResult evaluate(const VoxelGrid& grid, const OpenLoopController& ctrl, const SimParams& params,
                    const WorldParams& world, double duration, Recorder* rec) {
    SoftBody body(grid, params, ctrl);
    return evaluate(body, params, world, duration, rec);
}

}  // namespace genese
