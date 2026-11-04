// =============================================================================
// replay_writer.hpp — Exporta uma simulação gravada para JSON (visualizador web)
// -----------------------------------------------------------------------------
// Formato (version 1):
// {
//   "version": 1, "name": "...", "world": "plains",
//   "voxelSize": 0.1, "fps": 30, "frequency": 2, "amplitude": 0.2,
//   "settleTime": 0.5, "rampTime": 0.25,
//   "fitness": 1.23, "valid": true, "reason": "",
//   "numPoints": N,
//   "voxels": [[c0..c7, material, phase, gx, gy, gz], ...],
//   "times":  [t0, t1, ...],
//   "frames": [[x0,y0,z0,x1,...], ...]      // em metros, 4 casas decimais
// }
// O visualizador recalcula a ativação dos músculos (para colori-los) a partir
// de frequency, amplitude, settleTime, rampTime e da fase de cada voxel.
// =============================================================================
#pragma once

#include <string>

#include "../eval/evaluate.hpp"

namespace genese {

/// Textos e dados extras mostrados pelo visualizador.
struct ReplayMeta {
    std::string name;          ///< identificador (ex.: "lagarta", "run1_g040")
    std::string title;         ///< título exibido (ex.: "Geração 40")
    std::string subtitle;      ///< linha de descrição
    std::string genomeJson;    ///< genoma CPPN em JSON (vazio para criaturas feitas à mão)
};

/// Escreve o JSON em `path`. Devolve false em caso de erro de escrita.
bool writeReplayJson(const std::string& path, const ReplayMeta& meta, const WorldParams& world,
                     const SimParams& params, const SoftBody& body, const Recorder& rec,
                     const EvalResult& result);

/// Reescreve `dir`/index.json com todos os replays (*.json) da pasta, em ordem alfabética.
bool writeReplayIndex(const std::string& dir);

}  // namespace genese
