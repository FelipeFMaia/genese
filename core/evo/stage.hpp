// =============================================================================
// stage.hpp — Evolução INCREMENTAL: a população inicial de uma ETAPA vem da população final da anterior
// -----------------------------------------------------------------------------
// Contexto (docs/PLANO_INCREMENTAL_2026-11-29.md): em robótica evolutiva libera-se um grau de liberdade (ou um sensor) por vez e
// deixa-se o bicho se adaptar antes do próximo. Aqui: etapa 1 = o terreno cego já feito (TR); etapa 2 = corpo travado + cérebro sem
// sentidos; etapa 3 = + sentidos locais; etapa 4 = + visão. Cada etapa começa dos 25 indivíduos da população final da anterior.
//
// Este arquivo traz as peças que NÃO dependem do laço do AFPO (o laço está em neat.cpp):
//   1. readStageRecords:   lê o arquivo de população (JSONL de `--save-pop-at`/population.jsonl) → registros {id, rawMean, genoma};
//   2. buildStagePopulation: transforma os registros na POPULAÇÃO DA GERAÇÃO 0 da etapa:
//        • cada indivíduo mantém o genoma EXATO (17 dígitos) e o id do arquivo; idade 0; origem "herdado"; parentId = o próprio id
//          (costura as linhagens entre etapas); a nota e os acumulados são zerados: todos são REAVALIADOS na pista da geração 0
//          (a média acumulada do arquivo foi feita em outras pistas e a nota sai gravada com 6 casas: não dá para retomar exato);
//        • corpo INVIÁVEL (0 voxels ou 0 músculos, pela expressão do genoma com o piso da rodada) é substituído por uma CÓPIA do
//          vivo de maior `rawMean` do arquivo, com id novo e origem "cópia (etapa)" (declarado: initPopReplaced no config.txt);
//        • a TRANSIÇÃO DE CÉREBRO (liberar sentidos; brainRelease em control/brain.hpp): sem cérebro → cérebro mudo; com cérebro → as
//          entradas liberadas ganham pesos zero (e a visão, rede nova). O que muda a nota NÃO pode mudar: a verificação de identidade
//          na partida (Evolution::verifyStageIdentity) simula cada indivíduo antes e depois e exige notas iguais bit a bit;
//
//   3. bodyKey / largestBodyGroup / copyBodyPart: o "grupo de corpos idênticos" da síntese por grupo (--freeze-body; ver Evolution::synthesize).
//
// Nada daqui é chamado sem as opções novas (--init-pop, --freeze-body): o caminho antigo não muda nenhum bit.
// =============================================================================
#pragma once

#include <istream>
#include <memory>
#include <string>
#include <vector>

#include "neat.hpp"

namespace genese {

/// Uma linha do arquivo de população: o que a etapa seguinte aproveita dela.
struct StageRecord {
    int id = -1;
    double rawMean = 0.0;      ///< nota bruta média (m) nas pistas que o indivíduo viu; sem a chave, a `fitness` da linha
    bool trackRun = false;     ///< a linha tem "bornGen" (a população veio de uma rodada com --track-per-gen)
    Genome genome;             ///< genoma EXATO (17 dígitos)
};

/// Lê um JSONL de população. Em caso de erro devolve false e escreve a causa em `err`.
/// Cada linha precisa de "id" e "genome"; as chaves vêm antes de "genome" (os leitores de texto cortam a linha em "genome":).
bool readStageRecords(const std::string& path, std::vector<StageRecord>& out, std::string* err);
/// O mesmo, de um fluxo já aberto (`name` só aparece nas mensagens de erro). Os testes usam texto em memória.
bool readStageRecordsFrom(std::istream& in, const std::string& name, std::vector<StageRecord>& out, std::string* err);

/// A população da geração 0 de uma etapa (ver o topo do arquivo). Fica imutável durante a rodada.
struct StagePopulation {
    std::vector<Individual> pop;     ///< prontos para a geração 0: genoma da ETAPA (com a transição de cérebro aplicada), evaluated = false
    std::vector<Genome> fileGenomes; ///< o genoma de cada um COMO ESTAVA NO ARQUIVO (para a verificação de identidade na partida)
    int replaced = 0;                ///< quantos corpos inviáveis foram trocados por cópia do melhor vivo
    int nextId = 0;                  ///< primeiro id livre (maior id do arquivo + 1 + as cópias)
    std::string release;             ///< transição de cérebro, p. ex. "nobrain->senses", "senses->vision", "vision->open", "senses->senses"
    bool fromTrackRun = false;       ///< o arquivo veio de uma rodada em pista (exige --track-per-gen na etapa)
};

/// Monta a população da etapa. Usa `cfg.body` (viabilidade do corpo), `cfg.brainOn`/`cfg.brainSpec` (a transição de cérebro) e
/// `cfg.seed` (o fluxo do cérebro mudo e da visão reinicializada). `records.size()` deve ser cfg.populationSize.
/// Falha (false + `err`) se: o nº de linhas difere de --pop; ids repetidos; o registro de inovações do arquivo é inconsistente
/// (mesmo par com inovações diferentes, ou a mesma inovação com pares diferentes: o rastreador novo não conseguiria reservá-los);
/// não há nenhum corpo viável; a transição de cérebro é inválida (mascarar de novo, spec diferente, arquivo com e sem cérebro).
bool buildStagePopulation(const std::vector<StageRecord>& records, const EvoConfig& cfg, StagePopulation& out, std::string* err);

/// Chave canônica da PARTE DE CORPO de um genoma separado: os nós ocultos de corpo (id, ativação) e as ligações cujo destino é um nó
/// de corpo (entrada, saída, peso com 17 dígitos, habilitada, inovação). Duas chaves iguais = a mesma CPPN de corpo. Genes globais
/// (frequência, força) e o ritmo ficam de fora: mudam sem mudar o corpo.
std::string bodyKey(const Genome& g);

/// O MAIOR conjunto de indivíduos de `pop` com a mesma parte de corpo (empate: o grupo de menor id mínimo). Devolve os ÍNDICES em
/// `pop`, em ordem crescente. Usa std::map (ordem fixa): determinístico. `pop` vazio → vetor vazio.
std::vector<int> largestBodyGroup(const std::vector<Individual>& pop);

/// Copia a parte de corpo de `src` para `dst`: tira de `dst` os nós ocultos de corpo e as ligações que chegam a nós de corpo, e põe
/// os de `src`, nas posições ordenadas (nós por id, ligações por inovação). A síntese por grupo a usa para o consenso ter o corpo EXATO.
void copyBodyPart(const Genome& src, Genome& dst);

}  // namespace genese
