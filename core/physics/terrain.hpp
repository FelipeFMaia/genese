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
    /// true = pista ESPELHADA (TrackSpec::mirror): H(x) = H(−x), com os mesmos obstáculos dos dois lados da largada. Nela a nota
    /// é |dx| e os obstáculos vencidos / o x alcançado valem para o lado do deslocamento líquido (ver Evaluation::finish).
    bool mirrored = false;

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
    /// PISTA ESPELHADA (docs/AUDITORIA_TERRENO_2_2026-11-25.md §3.2). false (padrão) = a pista de sempre, só para +x, com `behind`
    /// de chão plano atrás da largada (rodadas antigas continuam reproduzíveis: `trackMirror` ausente no config.txt = 0).
    /// true = o perfil cobre [−(startFlat+length+2), +(startFlat+length+2)] com H(x) = H(−x), a lista de obstáculos é duplicada
    /// com x negativo, `behind` deixa de existir e a nota passa a ser |dx|. Motivo: um corpo que anda igualmente bem para os
    /// dois lados escolhe o sentido pelo arredondamento (float na GPU × double na CPU: o id 623 do piloto valia 2 m e 0);
    /// com a pista simétrica, os dois sentidos enfrentam a MESMA sequência de obstáculos e o sinal deixa de importar.
    bool mirror = false;
};

/// TrackSpec CALIBRADA (RECALIBRAÇÃO V2 de 24/11, docs/DIARIO.md; `genese-trackcal --phase obst --speed-rule v2`
/// + `analysis/trackcal2.py`, plano da auditoria `docs/AUDITORIA_TERRENO_2026-11-23.md` §5). Substitui a calibração
/// provisória de 23/11, que media o detector de velocidade antigo e não a habilidade dos corpos.
/// Critério (fixado pela auditoria antes de ver os dados): 22 corpos CAMPEÕES (8 do E2, 12 do RE_lim, 2 do SH_f8),
/// cada um com a rotação escolhida na planície; para cada tipo e tamanho, o obstáculo único fica em x = startFlat
/// ∈ {1,5; 1,65; 1,8; 1,95; 2,1} m (5 FASES DA MARCHA no 1º contato = as réplicas), 20 s, regra V2; "passou" = o CM
/// ultrapassou o fim do obstáculo, simulação válida e corpo em pé no fim. A curva do tipo é a MÉDIA das taxas dos
/// corpos (IC 95% por bootstrap sobre os corpos); mínimo = onde cruza 80%, máximo = onde cruza 10% (interpolação linear).
/// Medido (cm), com o teto de explosão de 100 m/s (`SimParams::explosionSpeed`, que a recalibração subiu de 60; ver DIARIO):
///   degrau 7,8–27,9; cerca 7,0–27,7; buraco 28,8–59,3; lombada 5,2–24 (a curva da lombada NÃO chega a 10% dentro do
///   intervalo medido, 19% em 24 cm; o máximo é o fim do intervalo medido e não uma extrapolação).
/// Os demais campos (espessura da cerca, fundo do buraco, vão entre obstáculos, `easy`) são os do `TrackSpec` padrão.
/// `startFlat` = 1,5 m (o 1º obstáculo; os seguintes ficam a gapMin–gapMax do anterior). O padrão NÃO mudou
/// (`TrackSpec()` e a pista `--world track` das rodadas antigas são os mesmos); as rodadas já gravadas guardam o seu
/// TrackSpec inteiro (17 dígitos) no `config.txt` e não dependem desta função.
inline TrackSpec calibratedTrackSpec() {
    TrackSpec s;
    s.startFlat = 1.5;
    s.stepMin = 0.078, s.stepMax = 0.279;
    s.fenceMin = 0.070, s.fenceMax = 0.277;
    s.holeMin = 0.288, s.holeMax = 0.593;
    s.bumpMin = 0.052, s.bumpMax = 0.240;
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
/// (A calibração é de um obstáculo só, no sentido +x: `spec.mirror` é IGNORADO aqui e em makePit.)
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
