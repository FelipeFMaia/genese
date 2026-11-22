// =============================================================================
// terrain_probe.cpp — Implementação da sonda de terreno (ver terrain_probe.hpp)
// =============================================================================
#include "eval/terrain_probe.hpp"

#include <algorithm>

namespace genese {

TrackProbe probeOnTerrain(const VoxelGrid& grid, const OpenLoopController& ctrl, const SimParams& params,
                          const WorldParams& world, double duration, double liftLimitX, double liftThreshold) {
    TrackProbe pr;
    SoftBody body(grid, params, ctrl);
    Evaluation ev(body, params, world, duration);
    int liftedFrames = 0;
    bool more = true;
    while (more) {
        more = ev.step();
        const Vec3 com = body.centerOfMass();
        pr.maxComX = std::max(pr.maxComX, com.x);
        pr.minComY = std::min(pr.minComY, com.y);
        pr.maxComY = std::max(pr.maxComY, com.y);
        if (body.time() >= 3.0) pr.maxComYLate = std::max(pr.maxComYLate, com.y);
        pr.finalComX = com.x;
        pr.finalComY = com.y;
        if (com.x < liftLimitX && ev.settled()) {
            double low = 1e300;
            for (const Vec3& q : body.positions()) low = std::min(low, q.y);
            pr.maxLowestY = std::max(pr.maxLowestY, low);
            if (low > liftThreshold) ++liftedFrames;
        }
    }
    pr.liftedSeconds = liftedFrames * params.frameDt;
    pr.result = ev.finish();
    return pr;
}

}  // namespace genese
