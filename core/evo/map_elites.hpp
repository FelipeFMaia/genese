// =============================================================================
// map_elites.hpp — Modo "Zoológico": MAP-Elites (Mouret & Clune 2015)
// -----------------------------------------------------------------------------
// Em vez de buscar UMA melhor criatura, o MAP-Elites preenche um MAPA:
//
//      eixo X = tamanho do corpo   (fração da grade ocupada)
//      eixo Y = fração de músculo  (músculos / voxels)
//
// Cada casa do mapa 20×20 guarda a MELHOR criatura daquele "tipo de corpo".
// Os eixos podem ser trocados (ver Descriptors): "corpo" (tamanho × músculo) ou
// "marcha" (força do músculo × pés no chão). A nota continua sendo só a
// distância. As características vão para os EIXOS, não para a nota, então não
// dizem qual tipo é melhor, só garantem uma prateleira para cada tipo.
// O ciclo é simples:
//     1. sorteia uma criatura do mapa (uniformemente entre as casas cheias);
//     2. gera um filho por mutação (às vezes, cruzamento com outra elite);
//     3. simula o filho e calcula os seus descritores (X, Y);
//     4. se a casa (X, Y) está vazia, ou o filho é melhor que a dona, ele entra.
//
// O resultado é um catálogo de centenas de espécies, cada uma a melhor do seu
// tipo. Mantendo vivas as formas "piores, mas diferentes", o MAP-Elites
// costuma achar soluções que um AG tradicional nunca encontra (ele converge
// para um único campeão).
// =============================================================================
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "neat.hpp"

namespace genese {

/// Quais características definem as "prateleiras" (eixos) do mapa.
///   Body: X = tamanho (fração da grade), Y = fração de músculo (como em Mouret & Clune 2015)
///   Gait: X = FORÇA do músculo (gene), Y = "pés no chão" (média de regiões de contato,
///         adaptação do duty factor de Cully et al. 2015). Exige evolveAmplitude.
enum class Descriptors { Body, Gait };

struct MapElitesConfig {
    EvoConfig base;           ///< problema (corpo, física, mundo, duração) e taxas de mutação
    int binsX = 20, binsY = 20;
    long long budget = 20000; ///< número total de avaliações
    int batchSize = 64;       ///< avaliações por lote (paralelas)
    int initialRandom = 500;  ///< primeiras avaliações: genomas aleatórios
    double crossoverProb = 0.1;
    Descriptors descriptors = Descriptors::Body;
    double maxFeet = 4.0;     ///< eixo "pés": 0..maxFeet (acima disso, última coluna)
};

struct Elite {
    Individual ind;
    double bdX = 0, bdY = 0;  ///< descritores (em [0, 1])
    long long bornAt = 0;     ///< avaliação em que entrou no mapa
};

struct MapElitesStats {
    long long evaluations;
    int filled;               ///< casas ocupadas
    double coverage;          ///< filled / total
    double qdScore;           ///< soma dos fitness das elites
    double best;
    double seconds;
};

class MapElites {
public:
    explicit MapElites(const MapElitesConfig& cfg);

    /// Roda até esgotar o orçamento. `onBatch` é chamado a cada lote.
    void run(const std::function<void(const MapElitesStats&, const MapElites&)>& onBatch);

    /// Casas do mapa (índice = x + binsX·y); `filled[i]` diz se há elite.
    const std::vector<Elite>& cells() const { return cells_; }
    const std::vector<bool>& filled() const { return filled_; }
    const MapElitesConfig& config() const { return cfg_; }

    /// Escreve o mapa inteiro em JSON (genomas incluídos).
    bool writeArchiveJson(const std::string& path) const;

private:
    void insert(Individual& ind);

    MapElitesConfig cfg_;
    Rng rng_;
    InnovationTracker tracker_;
    std::vector<Elite> cells_;
    std::vector<bool> filled_;
    long long evaluations_ = 0;
    int nextId_ = 0;
};

}  // namespace genese
