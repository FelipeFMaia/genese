// =============================================================================
// evaluate.cpp — Implementação da avaliação (ver evaluate.hpp)
// -----------------------------------------------------------------------------
// Avaliar = simular a criatura por `duration` segundos e medir. A classe Evaluation avança
// UM quadro por chamada de step() (o site usa isso para animar sem travar o navegador);
// evaluate() apenas repete step() até acabar. A nota é o deslocamento horizontal do centro
// de massa depois de 0,5 s de assentamento; as métricas de comportamento (retidão, pés,
// tempo no ar, rotação, capotado, custo de transporte) e os detectores de trapaça
// (PROJETO_TECNICO §4.3 e §4.4) são calculados no mesmo laço, sem alocar memória.
// =============================================================================
#include "evaluate.hpp"

#include <algorithm>
#include <cmath>

#include "../math/rotation.hpp"

namespace genese {

namespace {

// Grava um quadro no Recorder (só para o visualizador e os replays): posições dos pontos em float,
// o tempo e o centro de massa. Fora do caminho da nota: não afeta nenhum resultado.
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

// -----------------------------------------------------------------------------
// Evaluation: a avaliação dividida em "um quadro por chamada". O código abaixo é o
// mesmo laço de sempre, com as variáveis locais promovidas a membros e a MESMA
// ordem de operações (por isso o resultado é idêntico bit a bit ao de antes).
// -----------------------------------------------------------------------------
// Prepara a avaliação: corpo vazio já nasce terminado e inválido; senão calcula quantos quadros
// duram a simulação e o assentamento (settleTime) e guarda a forma de repouso, que serve de
// referência para medir a rotação do corpo (ajuste de rotação por A = Σ m·(x−c)(X−C)ᵀ).
Evaluation::Evaluation(SoftBody& body, const SimParams& params, const WorldParams& world, double duration,
                       Recorder* rec, BrainRuntime* brain)
    : body_(body), params_(params), world_(world), rec_(rec), brain_(brain) {
    if (body.numVoxels() == 0) {
        r_.valid = false;
        r_.reason = "corpo vazio";
        done_ = true;
        emptyBody_ = true;
        return;
    }
    totalFrames_ = static_cast<int>(std::lround(duration / params.frameDt));
    settleFrames_ = static_cast<int>(std::lround(params.settleTime / params.frameDt));
    if (rec_) recordFrame(body_, *rec_);
    rest_ = body_.positions();  // forma de repouso (para a rotação)
    restCom_ = body_.centerOfMass();
    done_ = totalFrames_ <= 0;
}

// Avança UM quadro (frameDt = 1/60 s; 40 sub-passos de física dentro de stepFrame) e atualiza, nesta ordem:
// (1) o cérebro de nível 2, se houver; (2) o caminho do centro de massa e os pés no chão, só depois do
// assentamento; (3) a rotação líquida e o "capotado" (PROJETO_TECNICO §4.4); (4) os detectores de trapaça
// (§4.3: NaN, velocidade, volume invertido, ganho de distância impossível). Devolve false quando terminou
// (tempo esgotado ou criatura invalidada). Chamada em laço por evaluate() e, quadro a quadro, pelo WASM.
bool Evaluation::step() {
    if (done_) return false;
    // Verificar o volume de todos os voxels a cada quadro custa caro, então fazemos
    // a cada 6 quadros (10 vezes por segundo): o bastante para pegar inversões.
    constexpr int kVolumeCheckEvery = 6;
    constexpr int kRotationWindow = 30;      // 0,5 s: a oscilação da marcha se cancela na janela; rolar acumula
    const double kTiltCos = 0.70710678118654752;  // inclinação de 45°
    constexpr double kContactHeight = 1e-4;  // ponto a menos de 0,1 mm do chão = tocando
    const std::vector<double>& mass = body_.masses();

    // CÉREBRO (nível 2): decide no INÍCIO de cada período (frame_ = quadros já feitos), antes de o corpo andar, e o δ de cada
    // músculo é interpolado entre a decisão anterior e esta ao longo dos period·substeps sub-passos (BrainRuntime::beforeFrame).
    if (brain_) brain_->beforeFrame(body_, world_.terrain.get(), frame_, params_.substeps);
    const int f = ++frame_;
    body_.stepFrame(world_);
    r_.frames = f;

    const Vec3 com = body_.centerOfMass();
    if (f == settleFrames_) {
        r_.comStart = com;
        lastCom_ = com;
        workAtStart_ = body_.muscleWork();
    }
    if (f > settleFrames_) {
        // Caminho: soma dos passos horizontais do centro de massa.
        const double sx = com.x - lastCom_.x, sz = com.z - lastCom_.z;
        if (com.x > r_.maxComX) r_.maxComX = com.x;  // pista: o mais longe que o centro de massa chegou
        if (com.x < r_.minComX) r_.minComX = com.x;  // (e, para a pista espelhada, o mais longe para o lado negativo)
        r_.pathLength += std::sqrt(sx * sx + sz * sz);
        lastCom_ = com;
        // Pés no chão (regiões de contato separadas); 0 = no ar. A cada 2 quadros (30 Hz) basta.
        if ((f - settleFrames_) % 2 == 0) {
            const int feetNow = body_.countContactRegions(kContactHeight, world_.terrain.get());
            feetSum_ += feetNow;
            airborneFrames_ += feetNow == 0 ? 1 : 0;
            ++measuredFrames_;
        }
    }
    // Rotação média do corpo (a cada quadro, com chute inicial do quadro anterior).
    {
        Mat3Cols A;
        const std::vector<Vec3>& x = body_.positions();
        for (size_t i = 0; i < x.size(); ++i) {
            const Vec3 a = (x[i] - com) * mass[i], b = rest_[i] - restCom_;
            A.c0 += a * b.x; A.c1 += a * b.y; A.c2 += a * b.z;  // A += m·(x-c)(X-C)ᵀ
        }
        extractRotation(A, q_);
        if (f == settleFrames_) { qWindow_ = q_; qStart_ = q_; }
        if (f > settleFrames_) {
            // Rotação LÍQUIDA por janela de 0,5 s (balançar não conta; rolar e capotar, sim).
            if ((f - settleFrames_) % kRotationWindow == 0) {
                r_.rotationDeg += rotationBetween(qWindow_, q_) * (180.0 / det::PI);
                qWindow_ = q_;
            }
            // Capotado: o eixo "de cima" do corpo inclinado mais de 45° em relação ao início.
            Vec3 c0, c1, c2, s0, s1, s2;
            q_.columns(c0, c1, c2);
            qStart_.columns(s0, s1, s2);
            if (dot(c1, s1) < kTiltCos) ++tiltedFrames_;
            ++tiltMeasured_;
        }
    }

    // ---- Anti-trapaça / estabilidade ----
    if (!body_.allFinite()) { r_.valid = false; r_.reason = "NaN/inf na simulação"; done_ = true; return false; }
    const double vmax = body_.maxSpeed();
    r_.maxSpeedSeen = std::max(r_.maxSpeedSeen, vmax);
    const bool v2 = params_.speedRule == SpeedRule::V2;
    if (v2) {
        // Regra V2: o limite de maxSpeed é só métrica; só a explosão de verdade (explosionSpeed) invalida.
        if (vmax > params_.maxSpeed) ++r_.spikeFrames;
        if (vmax > params_.explosionSpeed) { r_.valid = false; r_.reason = "explosão numérica"; done_ = true; return false; }
    } else if (vmax > params_.maxSpeed) {
        r_.valid = false; r_.reason = "velocidade impossível"; done_ = true; return false;
    }
    if (f % kVolumeCheckEvery == 0) {
        const double mv = body_.minVolumeRatio();
        r_.minVolumeSeen = std::min(r_.minVolumeSeen, mv);
        if (mv < params_.minVolumeRatio) { r_.valid = false; r_.reason = "voxel invertido"; done_ = true; return false; }
    }
    // Ganho de distância impossível: velocidade horizontal MÉDIA do centro de massa em janelas de comWindow
    // segundos, contadas a partir do fim do assentamento (as mesmas janelas na GPU). Mede-se sempre (métrica);
    // só a regra V2 invalida. Um catapultamento que dá nota é pego aqui; um pico de um ponto, não.
    {
        const int winFrames = std::max(1, static_cast<int>(std::lround(params_.comWindow / params_.frameDt)));
        if (f == settleFrames_) winCom_ = com;
        else if (f > settleFrames_ && (f - settleFrames_) % winFrames == 0) {
            const double wx = com.x - winCom_.x, wz = com.z - winCom_.z;
            const double sp = std::sqrt(wx * wx + wz * wz) / (winFrames * params_.frameDt);
            r_.maxComWindowSpeed = std::max(r_.maxComWindowSpeed, sp);
            winCom_ = com;
            if (v2 && sp > params_.comMaxSpeed) { r_.valid = false; r_.reason = "ganho de distância impossível"; done_ = true; return false; }
        }
    }

    if (rec_ && f % rec_->everyNFrames == 0) recordFrame(body_, *rec_);
    if (f >= totalFrames_) done_ = true;
    return !done_;
}

// Fecha a avaliação e calcula a NOTA: deslocamento horizontal do centro de massa entre o fim do assentamento
// e o fim da prova (PROJETO_TECNICO §8.1). Na pista com obstáculos a direção é fixa (+x); na pista espelhada
// vale |dx|. Em seguida preenche as métricas de comportamento (retidão, tempo no ar, pés, capotado, trabalho
// muscular, custo de transporte), que servem para análise e nunca entram na nota. Criatura inválida: nota 0.
EvalResult Evaluation::finish() const {
    EvalResult r = r_;
    if (emptyBody_) return r;
    r.comEnd = body_.centerOfMass();
    if (!r.valid) {
        r.fitness = 0.0;
        return r;
    }
    const double dx = r.comEnd.x - r.comStart.x;
    const double dz = r.comEnd.z - r.comStart.z;
    r.distanceX = dx;
    r.fitness = std::sqrt(dx * dx + dz * dz);
    if (world_.terrain && world_.terrain->mirrored) {
        // PISTA ESPELHADA (TrackSpec::mirror): os dois sentidos enfrentam a mesma sequência de obstáculos, então a nota é o
        // deslocamento líquido em x em módulo, |dx|, e a ficha vale para o lado em que o corpo foi: obstáculos vencidos = os
        // desse lado cujo fim o centro de massa ultrapassou, e maxComX passa a ser o x mais longe nesse lado (em módulo).
        r.fitness = std::fabs(dx);
        if (dx >= 0.0) {
            for (const Obstacle& o : world_.terrain->obstacles)
                if (o.xStart >= 0.0 && o.xEnd < r.maxComX) ++r.obstaclesPassed;
        } else {
            for (const Obstacle& o : world_.terrain->obstacles)
                if (o.xEnd <= 0.0 && o.xStart > r.minComX) ++r.obstaclesPassed;
            r.maxComX = -r.minComX;
        }
    } else if (world_.terrain) {
        // Pista com obstáculos: a direção é fixa (+x, PROJETO_TECNICO §8.1). A nota é o
        // avanço em x (recuar vale 0), e a ficha conta os obstáculos vencidos: aqueles
        // cujo fim o centro de massa ultrapassou em algum momento.
        r.fitness = dx > 0.0 ? dx : 0.0;
        for (const Obstacle& o : world_.terrain->obstacles)
            if (o.xEnd < r.maxComX) ++r.obstaclesPassed;
    }
    r.straightness = r.pathLength > 1e-9 ? r.fitness / r.pathLength : 0.0;
    r.airborne = measuredFrames_ ? static_cast<double>(airborneFrames_) / measuredFrames_ : 0.0;
    r.feet = measuredFrames_ ? feetSum_ / measuredFrames_ : 0.0;
    r.tilted = tiltMeasured_ ? static_cast<double>(tiltedFrames_) / tiltMeasured_ : 0.0;
    r.muscleWork = body_.muscleWork() - workAtStart_;
    const double weight = body_.totalMass() * std::max(world_.gravity, 0.1);
    r.costOfTransport = r.fitness > 1e-3 ? r.muscleWork / (weight * r.fitness) : 1e9;
    const double measured = (r.frames - settleFrames_) * params_.frameDt;
    r.speed = measured > 0 ? r.fitness / measured : 0.0;
    return r;
}

EvalResult evaluate(SoftBody& body, const SimParams& params, const WorldParams& world, double duration,
                    Recorder* rec, BrainRuntime* brain) {
    Evaluation ev(body, params, world, duration, rec, brain);
    while (ev.step()) {
    }
    return ev.finish();
}

EvalResult evaluate(const VoxelGrid& grid, const OpenLoopController& ctrl, const SimParams& params,
                    const WorldParams& world, double duration, Recorder* rec) {
    SoftBody body(grid, params, ctrl);
    return evaluate(body, params, world, duration, rec);
}

}  // namespace genese
