// =============================================================================
// run_config.hpp — Lê o `config.txt` de uma rodada e reconstrói o que muda a AVALIAÇÃO
// -----------------------------------------------------------------------------
// Regra do projeto: as escolhas de uma rodada que mudam o corpo, a física ou o mundo vão gravadas (no genoma ou no
// config.txt) para que a confirmação na CPU, os replays e o site reproduzam o mesmo bicho. Este cabeçalho é o
// LEITOR único do config.txt para as ferramentas que reavaliam uma rodada (genese-gpu-check --config,
// genese-gpu-proto --config, genese-reeval...): grade, piso de tamanho, queda radial, força do músculo, duração,
// regra do detector de velocidade e, com --track-per-gen, o TrackSpec inteiro (17 dígitos, inclusive `trackMirror`: pista espelhada
// com nota |dx|; ausente = 0) e se a pista é plana (TR0). `wallFrictionScale` (ausente = 1,0) vai para `cfg.world`.
// Só entra o que afeta a avaliação; os operadores da evolução não importam aqui.
// =============================================================================
#pragma once

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <string>

#include "neat.hpp"

namespace genese {

/// config.txt (uma linha "chave=valor" por parâmetro) → mapa. Arquivo ausente → mapa vazio.
inline std::map<std::string, std::string> readRunConfig(const std::string& path) {
    std::map<std::string, std::string> m;
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
        const size_t eq = line.find('=');
        if (eq != std::string::npos) m[line.substr(0, eq)] = line.substr(eq + 1);
    }
    return m;
}

/// Aplica ao `cfg` o que o config.txt diz sobre a avaliação. Devolve true se a rodada usava pista por geração
/// (`trackPerGen` > 0): nesse caso `cfg.trackSpec` e `cfg.trackFlat` ficam preenchidos, e quem chama escolhe as sementes
/// das pistas (as de treino estão no log.csv, coluna track_seed; as do banco de teste são `testTrackSeed(j)`).
inline bool applyRunConfig(const std::map<std::string, std::string>& c, EvoConfig& cfg) {
    auto get = [&](const char* k, const char* def) { auto it = c.find(k); return it == c.end() ? std::string(def) : it->second; };
    auto num = [&](const char* k, double def) { auto it = c.find(k); return it == c.end() ? def : std::atof(it->second.c_str()); };
    cfg.body.resolution = std::atoi(get("grid", "10").c_str());
    cfg.body.minFill = std::atof(get("minFill", "0.25").c_str());
    cfg.body.centerFalloff = num("centerFalloff", 0.0);
    cfg.sim.muscleAmplitude = num("muscleAmp", 0.2);
    cfg.evalDuration = num("duration", 20.0);
    if (get("speedRule", "legacy") == "v2") cfg.sim.speedRule = SpeedRule::V2;
    cfg.sim.explosionSpeed = num("explosionSpeed", cfg.sim.explosionSpeed);
    cfg.sim.comWindow = num("comWindow", cfg.sim.comWindow);
    cfg.sim.comMaxSpeed = num("comMaxSpeed", cfg.sim.comMaxSpeed);
    cfg.seed = static_cast<uint64_t>(std::strtoull(get("seed", "1").c_str(), nullptr, 10));
    // CÉREBRO (ausente = desligado, as rodadas antigas): o formato do cérebro das rodadas SENS. Os genomas já trazem o próprio BrainSpec
    // (a fonte da verdade para avaliar); isto serve a quem precisa saber que a rodada tinha cérebro e com que opções.
    cfg.brainOn = get("brainOn", "0") == "1";
    if (cfg.brainOn) {
        BrainSpec& b = cfg.brainSpec;
        b.visionSamples = static_cast<int>(num("brain.visionSamples", b.visionSamples));
        b.visionStep = num("brain.visionStep", b.visionStep);
        b.visionScale = num("brain.visionScale", b.visionScale);
        b.numConv = static_cast<int>(num("brain.numConv", b.numConv));
        std::sscanf(get("brain.convFilters", "6,8,8").c_str(), "%d,%d,%d", &b.convFilters[0], &b.convFilters[1], &b.convFilters[2]);
        std::sscanf(get("brain.convKernel", "5,5,3").c_str(), "%d,%d,%d", &b.convKernel[0], &b.convKernel[1], &b.convKernel[2]);
        std::sscanf(get("brain.convPool", "2,2,3").c_str(), "%d,%d,%d", &b.convPool[0], &b.convPool[1], &b.convPool[2]);
        b.latent = static_cast<int>(num("brain.latent", b.latent));
        b.columns = static_cast<int>(num("brain.columns", b.columns));
        b.hidden = static_cast<int>(num("brain.hidden", b.hidden));
        b.msgChannels = static_cast<int>(num("brain.msgChannels", b.msgChannels));
        b.memory = static_cast<int>(num("brain.memory", b.memory));
        b.period = static_cast<int>(num("brain.period", b.period));
        b.touchScale = num("brain.touchScale", b.touchScale);
        b.heightScale = num("brain.heightScale", b.heightScale);
        b.speedScale = num("brain.speedScale", b.speedScale);
        b.cmHeightScale = num("brain.cmHeightScale", b.cmHeightScale);
        b.maskVision = static_cast<int>(num("brain.maskVision", 0));
        b.maskSenses = static_cast<int>(num("brain.maskSenses", 0));
    }
    cfg.mutation.bodyShare = num("bodyShare", cfg.mutation.bodyShare);
    cfg.mutation.brainShare = num("brainShare", cfg.mutation.brainShare);
    cfg.fixedBody = get("fixedBody", "0") == "1";
    cfg.trackPerGen = static_cast<int>(num("trackPerGen", 0));
    const double wallScale = num("wallFrictionScale", 1.0);  // ausente = 1,0 (rodadas antigas)
    if (cfg.trackPerGen <= 0) {
        cfg.world = worldByName(get("world", "plains"));
        cfg.world.wallFrictionScale = wallScale;
        return false;
    }
    TrackSpec& t = cfg.trackSpec;
    t.length = num("trackSpec.length", t.length);
    t.startFlat = num("trackSpec.startFlat", t.startFlat);
    t.behind = num("trackSpec.behind", t.behind);
    t.gapMin = num("trackSpec.gapMin", t.gapMin);
    t.gapMax = num("trackSpec.gapMax", t.gapMax);
    t.stepMin = num("trackSpec.stepMin", t.stepMin);
    t.stepMax = num("trackSpec.stepMax", t.stepMax);
    t.fenceMin = num("trackSpec.fenceMin", t.fenceMin);
    t.fenceMax = num("trackSpec.fenceMax", t.fenceMax);
    t.fenceThickMin = num("trackSpec.fenceThickMin", t.fenceThickMin);
    t.fenceThickMax = num("trackSpec.fenceThickMax", t.fenceThickMax);
    t.holeMin = num("trackSpec.holeMin", t.holeMin);
    t.holeMax = num("trackSpec.holeMax", t.holeMax);
    t.holeDepth = num("trackSpec.holeDepth", t.holeDepth);
    t.bumpMin = num("trackSpec.bumpMin", t.bumpMin);
    t.bumpMax = num("trackSpec.bumpMax", t.bumpMax);
    t.maxLevel = num("trackSpec.maxLevel", t.maxLevel);
    t.easy = num("trackSpec.easy", t.easy);
    t.mirror = get("trackMirror", "0") == "1";  // ausente = 0: o piloto TR_piloto_s12 (sem espelho) continua reproduzível
    // Pistas pareadas (--track-seed/--track-gen-offset; ausentes = a semente da rodada): a pista da geração g é trackSeedOfRun(cfg, g).
    cfg.trackSeedExplicit = c.find("trackSeed") != c.end();
    cfg.trackSeedBase = static_cast<uint64_t>(std::strtoull(get("trackSeed", "0").c_str(), nullptr, 10));
    cfg.trackGenOffset = static_cast<int>(num("trackGenOffset", 0));
    cfg.trackFlat = get("trackFlat", "0") == "1";
    cfg.trackNormalize = get("trackNormalize", "1") == "1";
    cfg.trackValidation = static_cast<int>(num("trackValidation", 5));
    cfg.world = worldByName("plains");
    cfg.world.name = "track";
    cfg.world.wallFrictionScale = wallScale;
    return true;
}

/// A pista de semente `seed` da rodada descrita por `cfg` (plana no braço TR0): a MESMA função da evolução.
inline std::shared_ptr<const Terrain> trackOf(const EvoConfig& cfg, uint64_t seed) {
    if (cfg.trackFlat) {
        Terrain t = makeFlat(cfg.trackSpec);
        t.seed = seed;
        return std::make_shared<Terrain>(std::move(t));
    }
    return std::make_shared<Terrain>(makeTrack(seed, cfg.trackSpec));
}

}  // namespace genese
