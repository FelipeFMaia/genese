// =============================================================================
// terrain.hpp — Terreno com obstáculos: o chão como PERFIL DE ALTURA ao longo da pista
// -----------------------------------------------------------------------------
// Até a fase 2, o chão era o plano y = 0. Aqui ele vira uma função da posição
// ao longo da pista: y = H(x), com x dividido em células de lado `cell` (5 cm).
// A altura é a mesma em toda a largura (eixo z): uma cerca atravessa a pista de
// lado a lado, e não há como "dar a volta" (versão 1; obstáculos que variam de
// lado ficam para a versão 2, junto com a visão 2D). Ver docs/ESPEC_TERRENO.md.
//
// Obstáculos (todos são trechos do perfil):
//   degrau  : a altura muda e permanece (sobe ou desce);
//   cerca   : um trecho curto mais alto, depois volta;
//   buraco  : um trecho com fundo a −1 m (quem cai não sai: é o "perigo");
//   lombadas: uma sequência de pequenas alturas aleatórias.
// A pista é gerada a partir de uma semente (PCG32), de forma determinística, com a
// dificuldade crescendo ao longo do caminho (currículo natural).
//
// Fora do perfil (antes do início ou depois do fim), a altura é 0.
// =============================================================================
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace genese {

/// Um obstáculo da pista, guardado para as métricas ("quantos venceu") e para o desenho.
struct Obstacle {
    enum class Kind { Step, Fence, Gap, Bumps };
    Kind kind;
    double xStart, xEnd;  ///< trecho ocupado [m]
    double size;          ///< altura do degrau/cerca, largura do buraco ou altura máx. das lombadas [m]
};

const char* obstacleName(Obstacle::Kind k);

/// Perfil de altura H(x) da pista.
struct Terrain {
    double x0 = 0.0;              ///< x da borda esquerda da célula 0 [m]
    double cell = 0.05;           ///< largura de cada célula [m]
    std::vector<double> height;   ///< altura de cada célula [m]
    std::vector<Obstacle> obstacles;
    uint64_t seed = 0;            ///< semente que gerou a pista (0 = feita à mão)

    /// Índice da célula que contém x (pode estar fora do vetor: aí a altura é 0).
    long cellOf(double x) const;
    /// Altura da célula i (0 fora do perfil).
    double heightOfCell(long i) const {
        return (i >= 0 && i < static_cast<long>(height.size())) ? height[static_cast<size_t>(i)] : 0.0;
    }
    /// Altura do chão no ponto x.
    double heightAt(double x) const { return heightOfCell(cellOf(x)); }
    /// x da borda esquerda da célula i.
    double cellLeft(long i) const { return x0 + static_cast<double>(i) * cell; }
};

/// Parâmetros do gerador de pistas (intervalos em metros; ver docs/ESPEC_TERRENO.md §4).
struct TrackSpec {
    double length = 40.0;         ///< comprimento da pista a partir do início dos obstáculos
    double startFlat = 1.0;       ///< x onde começam os obstáculos (o corpo começa em x ≈ 0)
    double behind = 3.0;          ///< perfil plano atrás da largada
    double gapMin = 0.8, gapMax = 1.5;  ///< chão plano entre obstáculos
    double stepMin = 0.02, stepMax = 0.15;
    double fenceMin = 0.03, fenceMax = 0.20, fenceThickMin = 0.10, fenceThickMax = 0.20;
    double holeMin = 0.10, holeMax = 0.40, holeDepth = 1.0;
    double bumpMin = 0.02, bumpMax = 0.08;
    double maxLevel = 0.30;       ///< os degraus não deixam o chão passar de ±maxLevel
    /// A dificuldade cresce linearmente de `easy` (no início) a 1 (no fim): cada obstáculo
    /// sorteia o tamanho em [min, min + (max−min)·dificuldade].
    double easy = 0.2;
};

/// TrackSpec CALIBRADA pela medição de docs/DIARIO.md (2026-11-23, etapas 1 e 2 do plano do terreno;
/// `genese-trackcal` + `analysis/trackcal.py`). Critério fixado ANTES de ver os dados (Auditor): para
/// cada tipo de obstáculo, a curva "taxa de sucesso × tamanho" é a MEDIANA, entre 8 campeões da
/// planície (E2), das taxas de K = 5 perturbações de frequência; tamanho mínimo = onde a curva cruza
/// 80%, máximo = onde cruza 10% (interpolação linear entre os tamanhos medidos). Medido (cm):
///   degrau 5,6–7,7; cerca 5,6–9,4; buraco 23,3–37,5; lombada 2,8–7,7.
/// ATENÇÃO (ver o DIARIO): nessa medição "não passou" inclui as simulações INVALIDADAS pelo anti-trapaça
/// (velocidade > 25 m/s no primeiro contato; 30 a 78% das simulações de 7 dos 8 campeões), então estes
/// intervalos são os do critério à risca e PROVISÓRIOS até a decisão sobre o atrito de parede. O início
/// plano de 1,5 m é o da ESPEC; a medição usou 1,0 m. Os demais campos (espessura da cerca, fundo do
/// buraco, vão entre obstáculos, `easy`) continuam os do `TrackSpec` padrão. O padrão NÃO mudou
/// (`TrackSpec()` e a pista `--world track` das rodadas antigas são os mesmos).
inline TrackSpec calibratedTrackSpec() {
    TrackSpec s;
    s.startFlat = 1.5;
    s.stepMin = 0.056, s.stepMax = 0.077;
    s.fenceMin = 0.056, s.fenceMax = 0.094;
    s.holeMin = 0.233, s.holeMax = 0.375;
    s.bumpMin = 0.028, s.bumpMax = 0.077;
    return s;
}

/// Gera uma pista a partir da semente (determinístico: mesma semente, mesma pista).
Terrain makeTrack(uint64_t seed, const TrackSpec& spec = TrackSpec());

/// Pista com UM ÚNICO obstáculo, de tamanho exato, em x = spec.startFlat (calibração dos obstáculos,
/// docs/PLANO_TERRENO_2026-11-22.md, etapa 1; nada de sorteio):
///   Step  : degrau para CIMA de `size` m que permanece;
///   Fence : cerca de `size` m de altura e 15 cm de espessura (o meio do intervalo da TrackSpec);
///   Gap   : buraco de `size` m de largura (fundo a spec.holeDepth abaixo);
///   Bumps : 0,8 m de lombadas, uma altura nova a cada 10 cm, com alturas fixas em [0, size]
///           (sequência determinística, a mesma para todos os corpos).
Terrain makeSingleObstacle(Obstacle::Kind kind, double size, const TrackSpec& spec = TrackSpec());

/// Poço para o teste de fuga: chão plano com um buraco de profundidade `depth` entre x = −halfWidth e
/// x = +halfWidth (o corpo começa no centro e cai). Se escalar a parede o "exploit" fica visível.
Terrain makePit(double halfWidth, double depth, const TrackSpec& spec = TrackSpec());

/// Terreno plano (H ≡ 0) do mesmo tamanho de uma pista: usado no teste de que o
/// contato com terreno reproduz exatamente o chão plano antigo.
Terrain makeFlat(const TrackSpec& spec = TrackSpec());

/// Descrição em JSON (para os replays e o visualizador): x0, cell, alturas e obstáculos.
std::string terrainToJson(const Terrain& t);

}  // namespace genese
