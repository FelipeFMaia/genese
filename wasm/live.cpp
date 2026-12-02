// =============================================================================
// live.cpp — Ponte (embind) entre o núcleo C++ e o navegador: criatura AO VIVO
// -----------------------------------------------------------------------------
// O site não toca vídeos nem replays gravados: ele recebe o GENOMA de uma
// criatura e simula a física no próprio navegador, com este mesmo código C++
// compilado para WebAssembly (decisão D1). Como o build WASM é idêntico bit a
// bit ao nativo (tests/determinism_wasm.sh), o bicho anda exatamente como andou
// durante a evolução, e a nota calculada aqui é a nota "oficial" da CPU.
//
// Caminho de um genoma até a tela (o mesmo de Evolution::evaluateOne):
//   JSON → Genome → expressBody (CPPN avaliada em cada célula) → VoxelGrid
//   → SoftBody (pontos, molas, volume) + controle (frequência, força, fases)
//   → Evaluation::step() quadro a quadro → posições para o Three.js.
//
// Uso no JavaScript (ver web/viewer/live_worker.js):
//   const c = new Module.LiveCreature(textoDoGenomaOuNomeDoPreset, 10, 20.0, 0, "padrao");
//   (4º argumento: semente da PISTA com obstáculos; 0 = planície. 5º: a TrackSpec da pista: "padrao", "calibrada",
//    "espelhada" ou "calibrada-espelhada" (pista simétrica H(x) = H(−x) com nota |dx|).
//    Com pista, o cabeçalho traz "terrain" no formato dos replays e o visualizador a desenha.)
//   if (!c.ok()) erro(c.error());
//   const cabecalho = JSON.parse(c.header());   // voxels, nº de pontos, ritmo...
//   while (c.step(2)) { const pos = c.positions().slice(); ... }
//   const resultado = JSON.parse(c.result());  // nota, validade, métricas
//   c.delete();                                // embind: liberar a memória do C++
//
// CÉREBRO (controle de nível 2; docs/PLANO_SENTIDOS_2026-11-27.md): se o genoma tem o bloco "brain", a criatura é montada pela
// fábrica única (core/eval/creature.hpp) com o BrainRuntime e a nota é a MESMA da evolução (nativo = WASM, bit a bit).
//   c.hasBrain()           true se há cérebro
//   c.brainState()         vista Float32Array do estado da última decisão (copie com .slice()): [fx, fz, cmx, cmy, cmz, chão sob o CM,
//                          passo da faixa, nº de amostras, faixa de visão (amostras), δ de cada voxel (0 nos que não são músculo)]
//   c.setLesion(máscara)   lesões ao vivo: 1 = visão de pista plana ("cego"), 2 = tato zerado, 4 = mensagens zeradas, 8 = δ = 0
// =============================================================================
#include <emscripten/bind.h>
#include <emscripten/val.h>

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "body/presets.hpp"
#include "eval/creature.hpp"
#include "eval/evaluate.hpp"
#include "evo/neat.hpp"
#include "genome/cppn.hpp"

using namespace genese;

class LiveCreature {
public:
    /// `source`: o texto JSON de um genoma (começa com '{') ou o nome de uma
    /// criatura feita à mão ("lagarta", "quadrupede", "bloco").
    /// `resolution`: a grade usada na evolução (10). `duration`: segundos simulados (20).
    /// `trackSeed`: 0 = planície; > 0 = a pista com obstáculos gerada por essa semente (makeTrack) com a
    /// TrackSpec `trackSpec` ("padrao" é a única hoje: a calibrada da etapa 1 entra com o terreno por
    /// geração). A queda radial do corpo (Genome::falloff) já vem no genoma: nada a passar aqui.
    LiveCreature(const std::string& source, int resolution, double duration, int trackSeed, const std::string& trackSpec)
        : LiveCreature(source, resolution, duration, trackSeed, trackSpec, "legacy") {}
    /// `speedRule`: "legacy" (padrão; as rodadas até 22/11) ou "v2" (SimParams::speedRule): a MESMA regra do
    /// detector de velocidade da rodada que gerou o genoma, para a nota do navegador ser a gravada.
    LiveCreature(const std::string& source, int resolution, double duration, int trackSeed, const std::string& trackSpec,
                 const std::string& speedRule)
        : world_(worldByName("plains")) {
        if (speedRule == "v2") params_.speedRule = SpeedRule::V2;
        else if (speedRule != "legacy" && !speedRule.empty()) { error_ = "regra de velocidade desconhecida: " + speedRule; return; }
        if (trackSeed > 0) {
            // TrackSpec: "padrao" (a de sempre), "calibrada" (calibratedTrackSpec, recalibração V2 de 24/11) e as versões
            // "espelhada" / "calibrada-espelhada" (TrackSpec::mirror: H(x) = H(−x), nota |dx|; o `trackMirror=1` do config.txt).
            TrackSpec ts;
            if (trackSpec == "padrao" || trackSpec.empty()) {}
            else if (trackSpec == "espelhada") ts.mirror = true;
            else if (trackSpec == "calibrada") ts = calibratedTrackSpec();
            else if (trackSpec == "calibrada-espelhada") { ts = calibratedTrackSpec(); ts.mirror = true; }
            else { error_ = "TrackSpec desconhecida: " + trackSpec; return; }
            world_ = trackWorld(static_cast<uint64_t>(trackSeed), ts);
        }
        VoxelGrid grid;
        Genome g;  // criaturas feitas à mão: o genoma padrão (ritmo e força padrão, sem cérebro) = defaultController
        if (!source.empty() && source[0] == '{') {
            if (!Genome::fromJson(source, g)) { error_ = "genoma ilegível (ou versão do cérebro desconhecida)"; return; }
            BodySpec spec;
            spec.resolution = resolution;
            spec.minFill = 0.0;  // genoma vindo de arquivo: mostrar mesmo se for pequeno
            grid = expressBody(g, spec);
        } else {
            grid = presets::byName(source);
        }
        if (grid.countFilled() == 0) { error_ = "corpo vazio"; return; }
        if (grid.count(Material::Muscle) == 0) { error_ = "sem músculo"; return; }
        Creature c = makeCreature(g, grid, params_);  // a fábrica única: corpo + ritmo + (se houver) cérebro
        body_ = std::move(c.body);
        brain_ = std::move(c.brain);
        eval_ = std::make_unique<Evaluation>(*body_, params_, world_, duration, nullptr, brain_.get());
        positions_.resize(static_cast<size_t>(body_->numPoints()) * 3);
        if (brain_) brainBuf_.assign(8 + static_cast<size_t>(brain_->spec().visionSamples) + body_->numVoxels(), 0.0f);
        copyPositions();
    }

    bool ok() const { return body_ != nullptr; }
    bool hasBrain() const { return brain_ != nullptr; }
    /// Lesões ao vivo do cérebro (bits: 1 visão de pista plana, 2 tato, 4 mensagens, 8 δ = 0). Sem cérebro, não faz nada.
    void setLesion(int mask) {
        if (!brain_) return;
        BrainLesion l;
        l.flatVision = (mask & 1) != 0; l.zeroTouch = (mask & 2) != 0; l.zeroMessages = (mask & 4) != 0; l.zeroDelta = (mask & 8) != 0;
        brain_->setLesion(l);
    }
    /// O estado da última decisão do cérebro (ver o cabeçalho do arquivo). VISTA da memória do WASM: copie antes do próximo step().
    emscripten::val brainState() const {
        return emscripten::val(emscripten::typed_memory_view(brainBuf_.size(), brainBuf_.data()));
    }
    std::string error() const { return error_; }

    /// Cabeçalho no mesmo formato dos replays (core/io/replay_writer.hpp), sem os
    /// quadros: o visualizador reaproveita todo o código de desenho.
    std::string header() const {
        if (!body_) return "{}";
        const OpenLoopController& c = body_->controller();
        std::string s;
        char buf[384];
        std::snprintf(buf, sizeof buf,
                      "{\"version\":1,\"world\":\"%s\",\"voxelSize\":%.6g,\"fps\":30,\"frequency\":%.17g,"
                      "\"amplitude\":%.17g,\"settleTime\":%.6g,\"rampTime\":%.6g,\"numPoints\":%d,\"hasBrain\":%d,",
                      world_.name.c_str(), params_.voxelSize, c.frequency, c.amplitude, c.settleTime, c.rampTime,
                      body_->numPoints(), brain_ ? 1 : 0);
        s += buf;
        if (world_.terrain) s += "\"terrain\":" + terrainToJson(*world_.terrain) + ",";  // a pista, como nos replays
        s += "\"voxels\":[";
        const auto& vox = body_->voxels();
        for (size_t i = 0; i < vox.size(); ++i) {
            const auto& v = vox[i];
            std::snprintf(buf, sizeof buf, "%s[%d,%d,%d,%d,%d,%d,%d,%d,%d,%.5f,%d,%d,%d]", i ? "," : "", v.corner[0],
                          v.corner[1], v.corner[2], v.corner[3], v.corner[4], v.corner[5], v.corner[6], v.corner[7],
                          static_cast<int>(v.material), v.phase, v.gx, v.gy, v.gz);
            s += buf;
        }
        s += "]}";
        return s;
    }

    /// Avança até `frames` quadros (1 quadro = 1/60 s). Devolve false quando a
    /// avaliação terminou (tempo esgotado ou criatura desclassificada).
    bool step(int frames) {
        if (!eval_) return false;
        bool more = true;
        for (int i = 0; i < frames && more; ++i) more = eval_->step();
        copyPositions();
        return more;
    }

    double time() const { return body_ ? body_->time() : 0.0; }

    /// Posições x,y,z de todos os pontos (float, em metros). É uma VISTA da memória
    /// do WASM: o JavaScript deve copiá-la (.slice()) antes do próximo step().
    emscripten::val positions() const {
        return emscripten::val(emscripten::typed_memory_view(positions_.size(), positions_.data()));
    }

    /// Nota e métricas (parciais até o fim; finais depois que step() devolver false).
    std::string result() const {
        if (!eval_) return "{\"valid\":false,\"reason\":\"" + error_ + "\"}";
        const EvalResult r = eval_->finish();
        char buf[640];
        std::snprintf(buf, sizeof buf,
                      "{\"done\":%s,\"valid\":%s,\"reason\":\"%s\",\"fitness\":%.17g,\"feet\":%.6g,"
                      "\"straightness\":%.6g,\"path\":%.6g,\"airborne\":%.6g,\"tilted\":%.6g,\"time\":%.6g,"
                      "\"obstacles\":%d,\"maxComX\":%.17g}",
                      eval_->done() ? "true" : "false", r.valid ? "true" : "false", r.reason.c_str(), r.fitness,
                      r.feet, r.straightness, r.pathLength, r.airborne, r.tilted, body_->time(),
                      r.obstaclesPassed, world_.terrain ? r.maxComX : 0.0);
        return buf;
    }

private:
    // Copia para o buffer de saída o que o visualizador desenha do cérebro: referencial (frente, centro de massa,
    // chão), a faixa de visão e o desvio de fase δ de cada voxel. Sem cérebro, nada é copiado.
    void copyBrain() {
        if (!brain_) return;
        const bm::BrainFrame& fr = brain_->frame();
        const BrainSpec& sp = brain_->spec();
        brainBuf_[0] = static_cast<float>(fr.fx); brainBuf_[1] = static_cast<float>(fr.fz);
        brainBuf_[2] = static_cast<float>(fr.cmx); brainBuf_[3] = static_cast<float>(fr.cmy); brainBuf_[4] = static_cast<float>(fr.cmz);
        brainBuf_[5] = static_cast<float>(fr.groundCm); brainBuf_[6] = static_cast<float>(sp.visionStep); brainBuf_[7] = static_cast<float>(sp.visionSamples);
        const std::vector<double>& st = brain_->strip();
        for (size_t i = 0; i < st.size(); ++i) brainBuf_[8 + i] = static_cast<float>(st[i]);
        const std::vector<double> d = brain_->deltaPerVoxel();
        for (size_t i = 0; i < d.size(); ++i) brainBuf_[8 + st.size() + i] = static_cast<float>(d[i]);
    }

    // Copia as posições dos pontos (float, x y z intercalados) e o cérebro para os buffers que o JavaScript lê
    // direto da memória do WASM (sem alocar a cada quadro).
    void copyPositions() {
        copyBrain();
        const auto& x = body_->positions();
        for (size_t i = 0; i < x.size(); ++i) {
            positions_[3 * i] = static_cast<float>(x[i].x);
            positions_[3 * i + 1] = static_cast<float>(x[i].y);
            positions_[3 * i + 2] = static_cast<float>(x[i].z);
        }
    }

    // A ordem importa: body_ e eval_ guardam referências para params_ e world_.
    SimParams params_;
    WorldParams world_;
    std::unique_ptr<SoftBody> body_;
    std::unique_ptr<BrainRuntime> brain_;  // antes de eval_: a avaliação guarda o ponteiro
    std::unique_ptr<Evaluation> eval_;
    std::vector<float> brainBuf_;
    std::vector<float> positions_;
    std::string error_;
};

EMSCRIPTEN_BINDINGS(genese_live) {
    emscripten::class_<LiveCreature>("LiveCreature")
        .constructor<const std::string&, int, double, int, const std::string&>()
        .constructor<const std::string&, int, double, int, const std::string&, const std::string&>()
        .function("ok", &LiveCreature::ok)
        .function("hasBrain", &LiveCreature::hasBrain)
        .function("brainState", &LiveCreature::brainState)
        .function("setLesion", &LiveCreature::setLesion)
        .function("error", &LiveCreature::error)
        .function("header", &LiveCreature::header)
        .function("step", &LiveCreature::step)
        .function("time", &LiveCreature::time)
        .function("positions", &LiveCreature::positions)
        .function("result", &LiveCreature::result);
}
