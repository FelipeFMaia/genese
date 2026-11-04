// =============================================================================
// replay_writer.cpp — Implementação do exportador JSON (ver replay_writer.hpp)
// -----------------------------------------------------------------------------
// Escrito à mão (sem biblioteca JSON) para manter o núcleo sem dependências.
// Usamos fprintf com formatos fixos: a saída é idêntica em qualquer plataforma.
// =============================================================================
#include "replay_writer.hpp"

#include <cstdio>

namespace genese {

namespace {

/// Escapa uma string para JSON (aspas e barras invertidas; o suficiente para nomes simples).
std::string jsonEscape(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '"' || c == '\\') out.push_back('\\');
        out.push_back(c);
    }
    return out;
}

}  // namespace

bool writeReplayJson(const std::string& path, const std::string& name, const WorldParams& world,
                     const SimParams& params, const SoftBody& body, const Recorder& rec,
                     const EvalResult& result) {
    std::FILE* f = std::fopen(path.c_str(), "w");
    if (!f) return false;

    const OpenLoopController& c = body.controller();
    const double fps = 1.0 / (params.frameDt * rec.everyNFrames);

    std::fprintf(f, "{\n\"version\":1,\n\"name\":\"%s\",\n\"world\":\"%s\",\n", jsonEscape(name).c_str(),
                 jsonEscape(world.name).c_str());
    std::fprintf(f, "\"voxelSize\":%.6g,\n\"fps\":%.6g,\n", params.voxelSize, fps);
    std::fprintf(f, "\"frequency\":%.6g,\n\"amplitude\":%.6g,\n\"settleTime\":%.6g,\n\"rampTime\":%.6g,\n",
                 c.frequency, c.amplitude, c.settleTime, c.rampTime);
    std::fprintf(f, "\"fitness\":%.6f,\n\"valid\":%s,\n\"reason\":\"%s\",\n", result.fitness,
                 result.valid ? "true" : "false", jsonEscape(result.reason).c_str());
    std::fprintf(f, "\"numPoints\":%d,\n", body.numPoints());

    // Voxels: 8 cantos, material, fase e posição na grade.
    std::fprintf(f, "\"voxels\":[");
    const auto& vox = body.voxels();
    for (size_t i = 0; i < vox.size(); ++i) {
        const auto& v = vox[i];
        std::fprintf(f, "%s[%d,%d,%d,%d,%d,%d,%d,%d,%d,%.5f,%d,%d,%d]", i ? "," : "", v.corner[0], v.corner[1],
                     v.corner[2], v.corner[3], v.corner[4], v.corner[5], v.corner[6], v.corner[7],
                     static_cast<int>(v.material), v.phase, v.gx, v.gy, v.gz);
    }
    std::fprintf(f, "],\n");

    std::fprintf(f, "\"times\":[");
    for (size_t i = 0; i < rec.times.size(); ++i) std::fprintf(f, "%s%.4f", i ? "," : "", rec.times[i]);
    std::fprintf(f, "],\n");

    std::fprintf(f, "\"frames\":[\n");
    for (size_t k = 0; k < rec.frames.size(); ++k) {
        std::fprintf(f, "%s[", k ? ",\n" : "");
        const auto& fr = rec.frames[k];
        for (size_t i = 0; i < fr.size(); ++i) std::fprintf(f, "%s%.4f", i ? "," : "", fr[i]);
        std::fprintf(f, "]");
    }
    std::fprintf(f, "\n]\n}\n");

    const bool ok = std::ferror(f) == 0;
    std::fclose(f);
    return ok;
}

}  // namespace genese
