// =============================================================================
// neat.hpp — Algoritmo evolutivo (modo "Campeão"): NEAT + operadores da disciplina
// -----------------------------------------------------------------------------
// Ciclo de uma geração:
//   1. AVALIAÇÃO   cada genoma vira corpo (expressBody) e é simulado; nota = distância.
//   2. OPERADORES  (opcionais, para o experimento E2), aplicados aos piores:
//        • Predação por Síntese (Crocomo & Simões): o pior indivíduo é trocado
//          por um "consenso" da população (cada gene = o valor mais comum);
//        • Predação Randômica: o 2º pior é trocado por um genoma aleatório;
//        • Genocídio: após muitas gerações sem progresso, só os melhores ficam;
//        • Mutação variável: a taxa de mutação sobe quando a evolução estagna.
//   3. ESPECIAÇÃO  genomas parecidos (distância NEAT) formam espécies; cada um
//                  compete principalmente dentro da sua espécie (fitness
//                  compartilhado), o que protege inovações recém-surgidas.
//   4. REPRODUÇÃO  cada espécie gera filhos em proporção ao seu desempenho médio;
//                  o melhor de cada espécie passa intacto (elitismo); os pais saem
//                  de torneios entre os melhores da espécie; o filho vem de
//                  cruzamento NEAT e/ou mutação.
// =============================================================================
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "../eval/creature.hpp"
#include "../eval/evaluate.hpp"
#include "../genome/cppn.hpp"

namespace genese {

/// Controle de nível 1 de um genoma: ritmo (sempre do genoma) e força (do genoma,
/// se ele a evolui; senão, o valor fixo da simulação).
/// Para os avaliadores que NÃO suportam o cérebro: encerra o programa com erro se o genoma tiver cérebro (requireNoBrain).
/// Quem suporta o cérebro monta a criatura por makeCreature (core/eval/creature.hpp).
inline OpenLoopController controllerFor(const Genome& g, const SimParams& sim) {
    requireNoBrain(g, "este avaliador (controllerFor)");
    return controllerOfGenome(g, sim);
}

/// Perturbação RELATIVA da frequência do ritmo da k-ésima réplica da medição de sensibilidade
/// (docs/AUDITORIA_CAMPANHA_LONGA_2026-11-19.md, adendo; `genese-reeval --perturb freq`): módulo
/// uniforme em [lo, hi] e sinal aleatório, de um PCG32 de semente FIXA e fluxo k (a mesma
/// perturbação para o mesmo k, em qualquer máquina e com qualquer nº de threads). Uso:
/// frequência × (1 + freqPerturbation(k)). Ao contrário da translação rígida de robustNotes (que só
/// muda o arredondamento, ~1e-16), isto muda a dinâmica de verdade e, em corpos sensíveis, a
/// distância final (d = 1e-13 já bastou no id 8167 da E2_lim_s8). Fisicamente é o mesmo bicho
/// (2e-8 Hz de diferença).
inline double freqPerturbation(int k, double lo = 1e-9, double hi = 1e-8) {
    Rng rs(0x465245515045525FULL /* "FREQPER_" */, static_cast<uint64_t>(k));
    const double m = lo + (hi - lo) * rs.uniform();
    return rs.chance(0.5) ? m : -m;
}

/// Perturbação da frequência na REAVALIAÇÃO dos sobreviventes (`--reeval-survivors`): módulo
/// uniforme em [lo, hi] e sinal aleatório, de um PCG32 DEDICADO cuja semente deriva da semente da
/// rodada e cujo fluxo deriva do id do indivíduo e do nº da reavaliação `n` (1 = a primeira
/// reavaliação; a avaliação original, n = 0, é a exata). Não toca o gerador principal da evolução
/// (a sequência de mutações é a mesma com ou sem a opção) e é a mesma em qualquer máquina, nº de
/// threads ou avaliador (CPU ou GPU).
inline double reevalPerturbation(uint64_t runSeed, int id, int n, double lo = 1e-9, double hi = 1e-8) {
    Rng rs(runSeed * 0x9E3779B97F4A7C15ULL ^ 0x5245455641524541ULL /* "REEVARE" */,
           (static_cast<uint64_t>(id) << 20) ^ static_cast<uint64_t>(n));
    const double m = lo + (hi - lo) * rs.uniform();
    return rs.chance(0.5) ? m : -m;
}

// -----------------------------------------------------------------------------
// Sementes das pistas da evolução com terreno (--track-per-gen; docs/PLANO_TERRENO_2026-11-22.md, etapa 3)
// -----------------------------------------------------------------------------
// O nibble ALTO da semente identifica o uso, o que torna as três faixas DISJUNTAS por construção
// (nenhuma pista de treino pode coincidir com uma de validação ou de teste, qualquer que seja a semente
// da rodada). Todas saem de PCG32 dedicados: não tocam o gerador principal da evolução.
constexpr uint64_t kTrackTrainTag = 0x1000000000000000ULL;  ///< pistas de treino (uma por geração)
constexpr uint64_t kTrackValTag = 0x2000000000000000ULL;    ///< pistas de validação do recorde (fixas)
constexpr uint64_t kTrackTestTag = 0x3000000000000000ULL;   ///< banco de pistas inéditas (etapa 4)

/// Semente da pista de TREINO da geração `gen` da rodada `runSeed` (mesma rodada e geração, mesma pista;
/// independe de threads, de GPU/CPU e da sequência aleatória principal). Pura: serve para recalcular a
/// pista de qualquer geração a partir do config.txt (semente da rodada) e do log.csv.
inline uint64_t trackSeedForGeneration(uint64_t runSeed, int gen, int slot = 0) {
    Rng rs(runSeed * 0x9E3779B97F4A7C15ULL ^ 0x545241494E47454EULL /* "TRAINGEN" */,
           (static_cast<uint64_t>(gen) << 8) ^ static_cast<uint64_t>(slot));
    const uint64_t hi = rs.nextU32(), lo = rs.nextU32();
    return kTrackTrainTag | (((hi << 32) | lo) & 0x0FFFFFFFFFFFFFFFULL);
}
/// Semente da j-ésima pista de VALIDAÇÃO do recorde (a mesma em toda rodada: o recorde é comparável).
inline uint64_t validationTrackSeed(int j) { return kTrackValTag | static_cast<uint64_t>(j + 1); }
/// Semente da j-ésima pista do banco de TESTE (pistas inéditas para a confirmação, etapa 4).
inline uint64_t testTrackSeed(int j) { return kTrackTestTag | static_cast<uint64_t>(j + 1); }

struct EvoConfig;
struct StagePopulation;  // evo/stage.hpp: a população inicial de uma etapa da evolução incremental
/// Grava no genoma as escolhas da RODADA que mudam o corpo ou a física, para que ele
/// seja autossuficiente em qualquer reavaliação posterior (replays, CPU, site):
///  - força fixa (não evoluída): o valor da rodada, marcado como não mutável;
///  - simetria bilateral (--bilateral);
///  - queda radial do corpo (--falloff): Genome::falloff.
/// Chamado onde nascem genomas aleatórios (população inicial, imigrantes, genocídio).
void stampRunGenes(Genome& g, const EvoConfig& cfg);

struct Individual;

/// Como a próxima geração é escolhida.
///   NeatSpecies: AG com espécies do NEAT (Stanley 2002), torneio e elitismo por espécie.
///   Afpo: Pareto entre "andar mais", "ser mais jovem" e "gastar menos energia de
///         manutenção" (Schmidt & Lipson; evosoro), com a PROTEÇÃO DO ESTREANTE de
///         Cheney et al. 2018 (a idade zera quando a mutação muda o corpo). Usa genomas
///         separados em corpo e ritmo. Ver docs/PROPOSTA_PASSO5.md.
enum class Selection : uint8_t { NeatSpecies = 0, Afpo = 1 };

/// Como a auditoria do recorde (robustNotes) perturba o corpo nas notas k >= 1.
///   Translate: translação rígida de ~1 mm em x/z (o padrão antigo; só muda o arredondamento, ~1e-16,
///              e quase não perturba a dinâmica caótica).
///   Freq:      frequência do ritmo × (1 + freqPerturbation(k)), |d| em [1e-9, 1e-8] (como a S2-f).
enum class RobustPerturb : uint8_t { Translate = 0, Freq = 1 };

/// AFPO: ONDE a predação por síntese entra (docs/AUDITORIA_CONSENSO_2026-11-12.md, achado 1b).
///   Post:   (padrão, comportamento das rodadas antigas) DEPOIS do Pareto, o consenso troca o
///           pior sobrevivente e entra com idade 0, ou seja, como o indivíduo mais JOVEM da
///           população, sem ter concorrido: rejuvenesce a linhagem.
///   Pareto: o consenso é mais um CANDIDATO do conjunto (pais + filhos + imigrante + síntese)
///           que vai para a seleção de Pareto, com a idade dada por SynthAge; sobrevive só se
///           merecer (distância, idade e energia).
enum class SynthMode : uint8_t { Post = 0, Pareto = 1 };
/// Idade do consenso quando ele entra no Pareto (SynthMode::Pareto).
///   Median: idade mediana da população (o consenso "representa" a população);
///   Oldest: idade do mais velho (herda o prestígio da linhagem dominante; risco de inércia).
enum class SynthAge : uint8_t { Median = 0, Oldest = 1 };

struct EvoConfig {
    // ----- Tamanho -----
    int populationSize = 120;
    int generations = 60;
    uint64_t seed = 1;
    int threads = 4;

    // ----- Problema -----
    BodySpec body;               ///< resolução da grade etc.
    SimParams sim;
    WorldParams world;
    double evalDuration = 6.0;   ///< segundos simulados por avaliação (inclui assentamento)

    // ----- NEAT -----
    MutationRates mutation;
    int initialExtraNodesMax = 3;     ///< nós ocultos aleatórios iniciais (0..max)
    bool bilateral = false;           ///< corpo com simetria bilateral (ver Genome::bilateral)
    bool evolveAmplitude = false;     ///< força do músculo vira gene (senão: sim.muscleAmplitude fixo)
    int targetSpecies = 8;
    double compatThreshold = 1.0;     ///< ajustado automaticamente para manter ~targetSpecies
    double survivalFraction = 0.4;    ///< só os 40% melhores de cada espécie se reproduzem
    double crossoverProb = 0.7;
    int tournamentSize = 3;
    int speciesStagnation = 15;       ///< espécie sem melhora por tanto tempo é extinta (menos as 2 melhores)

    // ----- Operadores da disciplina (ligáveis para o experimento E2) -----
    bool variableMutation = true;
    int varMutPatience = 4;           ///< gerações sem melhora antes de aumentar a taxa
    double varMutFactor = 1.5;
    double varMutMax = 4.0;
    bool predationSynthesis = true;
    bool predationRandom = true;
    bool genocide = true;
    int genocidePatience = 20;        ///< gerações sem melhora global antes do genocídio
    int genocideKeep = 5;

    // ----- Seleção -----
    Selection selection = Selection::NeatSpecies;
    /// AFPO: a idade zera quando a mutação muda o CORPO (proteção do estreante, Cheney
    /// 2018). false = AFPO comum (a idade conta gerações desde o ancestral aleatório).
    bool afpoProtection = true;
    /// AFPO: imigrantes aleatórios por geração (idade 0). É a "predação randômica" do
    /// professor no AFPO: entra gente nova todo ciclo (desligada com predationRandom = false).
    int afpoRandomPerGen = 1;
    /// AFPO: limiar da proteção do estreante (`--protect-threshold T`). 0 (padrão) = a idade
    /// zera em QUALQUER mutação de corpo, como nas rodadas antigas (um voxel que troque de
    /// material basta). T > 0 = só zera se a fração de células da grade cuja OCUPAÇÃO mudou
    /// (voxel que apareceu ou sumiu; troca de material não conta) for MAIOR que T. Cheney et
    /// al. 2018 resetam a idade só quando mais de 20% dos voxels mudam ("produces optimal
    /// results", 10³); aqui o limiar se calibra com `genese-mutstats --occupancy`.
    double protectThreshold = 0.0;
    /// AFPO: síntese como candidata do Pareto (Pareto) em vez de trocar o pior depois (Post).
    SynthMode synthMode = SynthMode::Post;
    SynthAge synthAge = SynthAge::Median;
    /// AFPO: chama tracker_.newGeneration() a cada geração, como o AG de espécies (reproduce).
    /// false (padrão, rodadas antigas) = o registro de divisões de nó nunca é zerado: a mesma
    /// divisão da mesma ligação recebe o MESMO id de nó em todas as linhagens e para sempre, e
    /// um genoma não consegue dividir de novo uma ligação que já dividiu (a mutação falha).
    /// true muda as mutações de nó (e, com elas, toda a sequência aleatória): é opcional.
    bool afpoNewGen = false;

    // ----- Recorde robusto (docs/AUDITORIA_CONSENSO_2026-11-12.md, achados 2 e 3) -----
    /// K = 0 (padrão): o recorde global é a nota (da GPU, se houver) de uma avaliação só, como
    /// antes. K >= 1: um candidato a novo recorde só é aceito depois de reavaliado NA CPU K
    /// vezes (a avaliação exata + K−1 com o corpo deslocado no início por uma translação rígida
    /// minúscula em x/z); o recorde é a MÉDIA das K notas da CPU. Esse recorde robusto alimenta
    /// o "melhor de todos", a mutação variável e o gatilho do genocídio: recordes falsos da
    /// GPU (maldição do vencedor; ex.: 29,0 m na GPU × 2,27 m na CPU) deixam de travar a
    /// estagnação. Só vale no AFPO.
    int robustRecordK = 0;
    /// Tamanho da translação (m): cada perturbação sorteia, com sementes PCG32 fixas por
    /// índice k, dx e dz com sinal aleatório e módulo em [0,5; 1] × este valor.
    double robustShift = 1e-3;
    /// Threads da reavaliação do recorde (0 = as mesmas de `threads`). Nas rodadas com GPU,
    /// `threads` costuma ser 1, o que deixaria as K simulações em fila.
    int robustThreads = 0;
    /// Como as notas k >= 1 da auditoria são perturbadas (ver RobustPerturb). Padrão: translação.
    RobustPerturb robustPerturb = RobustPerturb::Translate;

    // ----- Reavaliação dos sobreviventes (docs/RELATORIO_E2_2026-11-20.md, decisão 2) -----
    /// false (padrão): a nota de um indivíduo é a da sua ÚNICA avaliação, herdada para sempre (o AFPO
    /// nunca reavalia o pai). Foi assim que o "sortudo" da E2_lim_s8 (21,05 m na GPU, 1,75 m na CPU)
    /// ficou 199 gerações na frente (maldição do vencedor). true: a cada geração (depois da 0), cada
    /// pai VÁLIDO é simulado de novo com a frequência × (1 + reevalPerturbation(semente, id, nº)),
    /// uma perturbação nova e determinística, no MESMO lote da GPU que os filhos; a nota de seleção
    /// (distância no Pareto, melhor da geração, recorde) passa a ser a MÉDIA acumulada das
    /// avaliações (a primeira é a exata; reavaliação inválida conta 0). Só o AFPO.
    /// Contabilidade: as reavaliações ENTRAM em `evaluations_` (a coluna `evaluations` do log.csv),
    /// que continua sendo o orçamento de simulações da população, e são contadas à parte na coluna
    /// `reevaluations`; "avaliações de filhos" = evaluations − reevaluations. Custa ≈ +μ simulações
    /// por geração (~2× a GPU por geração).
    bool reevalSurvivors = false;
    /// Teto de avaliações por indivíduo (a primeira + as reavaliações); 0 = sem teto. Depois dele o
    /// indivíduo para de ser reavaliado (a média de ~10 já é estável) e o custo deixa de crescer.
    int reevalMax = 0;

    // ----- Pista sorteada por geração (docs/PLANO_TERRENO_2026-11-22.md, etapa 3; revisão do Auditor) -----
    /// 0 (padrão) = desligado: tudo como sempre. 1 = a cada geração sorteia-se UMA pista (makeTrack com a
    /// semente `trackSeedForGeneration(seed, geração)`), COMUM a todos os que são simulados na geração:
    /// filhos, imigrantes, síntese, genocídio e os pais reavaliados (números aleatórios comuns: a seleção
    /// compara indivíduos que enfrentaram o mesmo terreno). A nota de um indivíduo é a MÉDIA acumulada nas
    /// pistas que ele viu (a da geração em que nasceu e as de todas as reavaliações; M = ∞), o mesmo
    /// mecanismo de `reevalSurvivors`, que fica LIGADO implicitamente (a fonte de variação é a pista, e
    /// não a perturbação da frequência: os pais são reavaliados com a frequência exata). Só o AFPO.
    /// Só K = 1 está implementado (decisão do Auditor). `--robust-record` fica desligado: o recorde vem
    /// das pistas de validação (abaixo). O corpo do indivíduo não muda; muda só o mundo, por isso nada
    /// vai no genoma, mas `trackSpec`, K e a semente da rodada vão no config.txt.
    int trackPerGen = 0;
    /// Parâmetros do gerador das pistas de treino e de validação (o padrão do `TrackSpec` ou o calibrado).
    TrackSpec trackSpec;
    /// Nº de pistas FIXAS de validação (sementes `validationTrackSeed`, faixa disjunta do treino). O melhor
    /// da geração (pela média acumulada) é simulado nelas, em TODAS, só quando é um indivíduo novo no topo
    /// (cache por id); o recorde (melhor de todos, mutação variável, genocídio) é a média dessas notas.
    /// Essas simulações NÃO entram em `evaluations` (como a auditoria do recorde robusto).
    int trackValidation = 5;
    /// Nota NORMALIZADA POR GERAÇÃO (docs/AUDITORIA_TERRENO_2026-11-23.md, E3-1; padrão ligado). Com uma pista comum por geração, o filho
    /// (1 nota, na pista desta geração) concorreria com pais cuja nota é a média de muitas pistas: numa pista fácil todos os filhos
    /// ganhariam, numa difícil todos perderiam (a seleção premiaria "nascer na geração certa"). Aqui, em cada geração, a nota de cada
    /// simulado na pista g (filhos, imigrantes, síntese, genocídio e pais reavaliados) é o seu PERCENTIL (posição de meio-empate, em
    /// (0, 1)) entre todos os simulados NA MESMA pista; `sumFit` acumula os percentis e a nota de seleção é a média deles. A nota bruta
    /// (metros) continua guardada à parte (`Individual::sumRaw`). Um deslocamento comum d_g de todas as notas da pista não muda
    /// nada (teste de invariância). false = a média das notas brutas (o desenho de antes da auditoria, só para comparação).
    bool trackNormalize = true;
    /// true = as pistas de treino e de validação são PLANAS (`makeFlat`, sem obstáculos), o resto idêntico: o braço de controle TR0
    /// (E3-5): isola o efeito dos obstáculos mantendo a nota em +x, o recorde por validação, a reavaliação e o detector. `--track-spec flat`.
    bool trackFlat = false;
    /// PISTAS PAREADAS POR TEMPO ABSOLUTO (`--track-seed S --track-gen-offset G0`; evolução incremental, plano §2.2 item 5). Padrão (desligado):
    /// a pista da geração g é trackSeedForGeneration(seed da rodada, g), como sempre. Ligado: trackSeedForGeneration(S, G0 + g). Assim todos os
    /// braços que estão no mesmo "instante" G0 + g veem a MESMA pista (a cadeia I3 e o controle C3 nas mesmas 300; o braço F, em 900 gerações,
    /// as de I2, I3 e I4), qualquer que seja a semente de cada rodada. Só vale com trackPerGen. As pistas de validação não mudam.
    bool trackSeedExplicit = false;
    uint64_t trackSeedBase = 0;
    int trackGenOffset = 0;

    // ----- Réplicas perturbadas na GPU (docs/DIARIO.md, 19/11/2026: campeões-fantasma) -----
    /// R = 1 (padrão): cada indivíduo é simulado UMA vez na GPU, como sempre. R >= 2: cada indivíduo
    /// é simulado R vezes no mesmo lote (a réplica 0 é a avaliação exata de sempre; as outras têm a
    /// frequência do ritmo multiplicada por 1 ± r·gpuReplicaDelta, uma perturbação MINÚSCULA mas de
    /// verdade: a translação rígida de robustNotes só muda o arredondamento e quase não perturba a
    /// dinâmica caótica) e a nota é a MÉDIA das R distâncias. Motivo: com uma única amostra, o AFPO
    /// guarda como "melhor" o sorteio mais feliz de um corpo cuja distância depende do arredondamento
    /// (maldição do vencedor, que dura 199 gerações porque o pai não é reavaliado). Só a nota muda; a
    /// ficha de métricas (pés, retidão...) é a da réplica 0. Custa R vezes mais GPU.
    int gpuReplicas = 1;
    /// Tamanho relativo da perturbação da frequência nas réplicas (réplica r>=1: sinal alternado
    /// +, −, +, −... e módulo ceil(r/2) × gpuReplicaDelta).
    double gpuReplicaDelta = 1e-8;

    // ----- Cérebro (controle de nível 2; docs/PLANO_SENTIDOS_2026-11-27.md) -----
    /// true = todo indivíduo NOVO ganha um cérebro MUDO (camada de saída em zero, o resto aleatório, de um PCG32 separado da
    /// semente da rodada e do id do indivíduo) com o formato `brainSpec`; a mutação sorteia corpo / ritmo / cérebro com os
    /// pesos de MutationRates (bodyShare, brainShare). Com false (padrão) nada muda: a evolução é a de sempre, bit a bit. Só AFPO.
    bool brainOn = false;
    BrainSpec brainSpec;
    /// CORPO FIXO (`--fixed-body genoma.json`; plano §5.3): a população inicial são `populationSize` CÓPIAS deste genoma (cada
    /// uma com o seu cérebro mudo, se brainOn), sem imigrantes e sem genocídio, e a mutação nunca toca no corpo
    /// (MutationRates::bodyShare = 0, posto pelo programa). A síntese continua ligada (consenso do ritmo + mediana do cérebro).
    bool fixedBody = false;
    Genome fixedBodyGenome;

    // ----- Evolução INCREMENTAL (docs/PLANO_INCREMENTAL_2026-11-29.md; evo/stage.hpp) -----
    /// `--init-pop arquivo.jsonl` (só AFPO): a população da geração 0 NÃO é sorteada; é a de uma etapa anterior (genoma exato e id do
    /// arquivo, idade 0, todos reavaliados na pista da geração 0). Nulo (padrão) = o caminho de sempre, bit a bit. Montada por
    /// buildStagePopulation; o rastreador de inovações reserva os números de TODOS os genomas (lição do corpo fixo de 27/11).
    std::shared_ptr<const StagePopulation> stage;
    /// `--freeze-body` (exige --init-pop): o CORPO de cada indivíduo fica travado (o corpo é a grade de materiais; o ritmo e o cérebro
    /// evoluem). É o `--fixed-body` generalizado para VÁRIOS corpos: sem mutação de corpo (bodyShare = 0, posto pelo programa), sem
    /// imigrantes e sem genocídio (trariam corpos novos). TRAVA: antes de avaliar, todo filho tem a grade de materiais IGUAL à do pai e
    /// todo indivíduo sem pai (síntese) tem uma grade que já existia na geração 0; se não, a rodada aborta com mensagem.
    bool freezeBody = false;
    /// SÍNTESE POR GRUPO (ligada nos braços com `freezeBody`): o consenso da CPPN junta os genes de TODOS os indivíduos e, com vários
    /// corpos, desenharia um corpo NOVO. Aqui ele usa só o MAIOR grupo de corpos idênticos (mesma parte de corpo do genoma; empate: o de
    /// menor id mínimo): o ritmo (consenso) e o cérebro (mediana) vêm desse grupo e a parte de corpo é copiada do membro de menor id.
    bool synthGroup = false;

    // ----- Custo de tamanho (Cheney et al. 2013) -----
    /// nota = distância × (1 − sizeCost × voxels / células da grade). 0 = sem custo (padrão).
    /// Com 1, é exatamente o custo de voxels de Cheney 2013: um corpo que ocupa a grade
    /// inteira fica com nota ~0. Motivo (DIARIO, madrugada de 6/11): sem custo, o AG
    /// converge para um CUBO MACIÇO de músculo (mais corpo = mais força, de graça).
    /// A distância bruta continua em Individual::metrics.fitness.
    double sizeCost = 0.0;
    /// Custos POR MATERIAL (somam-se ao sizeCost): a fração de "energia de manutenção"
    /// passa a ser Σ custo_m × voxels_m / células, e nota = distância × (1 − essa fração).
    /// Ideia do Felipe: na natureza, manter músculo custa muito mais que manter osso.
    /// Referência para a razão músculo:mole ≈ 3 (Elia 1992: músculo esquelético ~13
    /// kcal/kg/dia, adiposo ~4,5). Sugerido: músculo 1,0; mole 0,35; osso 0,2.
    double costMuscle = 0.0, costSoft = 0.0, costRigid = 0.0;

    // ----- Avaliador em lote opcional (ex.: a GPU, gpu/gpu_eval.hpp) -----
    /// Se definido, é chamado com os indivíduos ainda sem nota. Devolve true se avaliou
    /// todos; false = falhou (os indivíduos são então avaliados na CPU, normalmente).
    /// Vazio (padrão) = sempre a CPU.
    std::function<bool(std::vector<Individual*>&, const EvoConfig&)> batchEvaluator;
    /// Variante do avaliador em lote com UM TERRENO POR INDIVÍDUO (terrains[k] = pista do indivíduo k; a GPU
    /// simula os três de uma vez). Só serve à validação do recorde com --track-per-gen (3 pistas fixas num lote
    /// só, em vez de 3 lotes de 1). Vazio = a validação usa `batchEvaluator` (ou a CPU), uma pista por vez.
    std::function<bool(std::vector<Individual*>&, const EvoConfig&, const std::vector<const Terrain*>&)> trackBatchEvaluator;
};

/// A semente da pista de TREINO da geração `gen` desta rodada: a de sempre (semente da rodada) ou, com --track-seed, a da família pareada.
inline uint64_t trackSeedOfRun(const EvoConfig& cfg, int gen) {
    return cfg.trackSeedExplicit ? trackSeedForGeneration(cfg.trackSeedBase, cfg.trackGenOffset + gen) : trackSeedForGeneration(cfg.seed, gen);
}

struct Individual {
    Genome genome;
    double fitness = 0.0;
    bool valid = false;
    std::string reason;          ///< motivo de invalidez (corpo vazio, sem músculo, trapaça...)
    int voxels = 0, muscles = 0, rigid = 0;  ///< contagens do corpo (mole = voxels − músculos − rígidos)
    int age = 0;                 ///< AFPO: idade (gerações; com proteção, desde a última mudança de corpo)
    double energy = 0.0;         ///< AFPO: energia de manutenção = Σ custo_material × voxels / células
    int species = -1;
    int id = 0;
    std::string origin;          ///< "aleatório", "elite", "cruzamento", "mutação", "síntese", "predação", "genocídio"
    bool evaluated = false;      ///< elites mantêm a nota e não são simulados de novo
    EvalResult metrics;          ///< ficha completa (retidão, tempo no ar, energia...) da última avaliação
    double symmetry = 0.0;       ///< índice de simetria bilateral do corpo [0, 1]
    int parentId = -1;           ///< AFPO: id do pai (-1: aleatório, imigrante, genocídio, síntese; ver `origin`)
    int nEval = 1;               ///< AFPO com reavaliação: nº de avaliações acumuladas (a 1ª é a exata)
    double sumFit = 0.0;         ///< AFPO com reavaliação: soma das distâncias das avaliações (inválida = 0)
    double firstFitness = 0.0;   ///< AFPO: a nota (GPU, se houver) da 1ª avaliação, antes de qualquer média
    double robust = -1.0;        ///< AFPO: nota robusta (média das K da CPU) se foi auditado como recorde; senão -1
    uint64_t silhouetteHash = 0; ///< AFPO: hash da silhueta (ocupação) do corpo
    uint64_t bodyHash = 0;       ///< AFPO: hash do corpo completo (ocupação, material, fase dos músculos)
    int bornGen = 0;             ///< AFPO: geração da 1ª avaliação (com --track-per-gen, identifica a pista de nascimento)
    bool dead = false;           ///< --track-per-gen: corpo inviável (vazio ou sem músculo): único caso de invalidez DEFINITIVA (E3-2)
    double sumRaw = 0.0;         ///< --track-per-gen: soma das notas BRUTAS (m) nas pistas vistas (inválida = 0); média = sumRaw / nEval
};

/// Uma auditoria de recorde (--robust-record): as K notas da CPU de um candidato.
struct AuditRecord {
    int generation = 0, id = 0;
    double gpuFitness = 0.0;          ///< a nota que o avaliador da população deu (GPU, se houver)
    std::vector<double> cpuValues;    ///< [0] = avaliação exata; [1..K-1] = com o corpo deslocado
    double mean = 0.0;                ///< média = nota robusta
    double recordBefore = 0.0;        ///< recorde robusto vigente antes da auditoria
    bool accepted = false;            ///< true se mean > recordBefore (virou o novo recorde)
};

/// Estatísticas de uma geração (uma linha do log CSV).
struct GenerationStats {
    int generation;
    double best, mean, median;   ///< notas (já com custos, se houver)
    double bestDistance = 0.0;   ///< distância bruta do melhor da geração [m]
    int species, bestVoxels, bestMuscles, bestHidden, bestConns;
    double mutationScale, compatThreshold;
    long long evaluations;       ///< total acumulado de simulações
    double seconds;              ///< tempo acumulado
    std::string event;           ///< "genocídio", etc.
    int bestAge = 0;             ///< AFPO: idade do melhor
    double bestEnergy = 0.0;     ///< AFPO: energia de manutenção do melhor
    // ----- Colunas novas (AFPO), só acrescentadas ao fim do log.csv -----
    double robustRecord = -1.0;  ///< recorde global vigente: o robusto com --robust-record; senão -1
    int robustRejected = 0;      ///< candidatos a recorde rejeitados na auditoria nesta geração
    int silhouettes = 0;         ///< silhuetas (ocupação) distintas na população
    int bodies = 0;              ///< corpos (ocupação + material + fase) distintos na população
    int bodyMutations = 0;       ///< filhos que nasceram de mutação de corpo
    int ageResets = 0;           ///< filhos cuja idade zerou (proteção do estreante)
    std::vector<AuditRecord> audits;  ///< auditorias de recorde desta geração
    // ----- Só com --reeval-survivors -----
    long long reevaluations = 0; ///< simulações de reavaliação acumuladas (já incluídas em `evaluations`)
    int bestNEval = 1;           ///< nº de avaliações do melhor da geração
    double bestFirst = 0.0;      ///< nota da 1ª avaliação (GPU) do melhor da geração
    double meanNEval = 1.0;      ///< nº médio de avaliações por indivíduo da população
    // ----- Só com --track-per-gen -----
    uint64_t trackSeed = 0;      ///< semente da pista de treino desta geração (a pista é makeTrack(trackSeed, trackSpec))
    long long invalidSims = 0;   ///< simulações acumuladas (filhos, reavaliações, imigrantes...) invalidadas pelo detector (corpo viável; ver `evaluations`)
    long long spikeSims = 0;     ///< simulações acumuladas com algum quadro acima de SimParams::maxSpeed (`spikeFrames` > 0; só a regra V2 conta)
    /// Invalidações acumuladas POR MOTIVO (docs/AUDITORIA_TERRENO_2_2026-11-25.md, pendência (a)). Corpo viável invalidado pelo detector:
    /// invNan + invExplosion + invCom + invVoxel + invOther = invalidSims. invNoBody conta os corpos INVIÁVEIS (vazio ou sem músculo; não
    /// entram em invalidSims). invExplosion inclui "velocidade impossível" da regra Legacy; invCom = "ganho de distância impossível" (V2).
    long long invNan = 0, invExplosion = 0, invCom = 0, invVoxel = 0, invNoBody = 0, invOther = 0;
    double bestRawMean = 0.0;    ///< nota bruta média (m) do melhor da geração nas pistas que ele viu (`best` é um percentil se trackNormalize)
};

class Evolution {
public:
    explicit Evolution(const EvoConfig& cfg);

    /// Roda todas as gerações. `onGeneration` é chamado ao fim de cada uma.
    void run(const std::function<void(const GenerationStats&, const Evolution&)>& onGeneration);

    const std::vector<Individual>& population() const { return pop_; }
    const Individual& best() const;           ///< melhor da geração atual
    const Individual& bestEver() const { return bestEver_; }
    const EvoConfig& config() const { return cfg_; }
    /// CHECKPOINT (só AFPO; evolução incremental, plano de extensão de 300 para 400 gerações): grava em `path` o estado COMPLETO ao fim da geração em
    /// curso (chamar de dentro do `onGeneration`): o gerador aleatório, o rastreador de inovações, a população (todos os campos, doubles em hexadecimal
    /// exato), o recorde, os contadores e o número da geração. `loadState` (antes de `run`) restaura esse estado e `run` CONTINUA da geração seguinte:
    /// rodar 3 gerações, gravar, retomar e rodar mais 2 dá, bit a bit, o mesmo que rodar 5 de uma vez (testado). A configuração (EvoConfig) tem de ser
    /// a mesma, salvo `generations` (quem chama confere pelo config.txt). Devolvem false com a causa em `err`.
    bool saveState(const std::string& path, std::string* err) const;
    bool loadState(const std::string& path, std::string* err);
    /// Geração em que a rodada retomada recomeça (0 = rodada nova, sem loadState).
    int resumeGeneration() const { return resumed_ ? resumeGen_ : 0; }
    /// Resultado da verificação de identidade da partida de uma etapa (--init-pop): "OK n=25" ou vazio (sem etapa). Só existe depois
    /// da geração 0 começar (o `onGeneration` da geração 0 já a vê). Se a verificação falhar, a rodada aborta antes.
    const std::string& stageIdentity() const { return stageIdentity_; }

    /// Avalia um genoma isoladamente (também usada pelos programas de replay).
    /// Devolve a nota BRUTA (distância); os custos entram em applyCosts.
    static void evaluateOne(Individual& ind, const EvoConfig& cfg);

    /// Aplica os custos da configuração (por enquanto, o de tamanho) à nota de um
    /// indivíduo recém-avaliado. A distância bruta fica em ind.metrics.fitness.
    static void applyCosts(Individual& ind, const EvoConfig& cfg);

    /// As K notas da CPU de um indivíduo (nota robusta do recorde): [0] = avaliação exata,
    /// [k>=1] = o mesmo corpo deslocado em x/z por uma translação rígida minúscula, sorteada
    /// com semente fixa por k (PCG32). Inválido ou sem músculo = 0. Independe do nº de
    /// threads. Pública para os testes.
    static std::vector<double> robustNotes(const Individual& ind, const EvoConfig& cfg, int threads);

private:
    void evaluateAll(std::vector<Individual*>& todo);
    /// Atualiza os contadores do modo pista (inválidas por motivo, picos) com as simulações de `todo` (ver GenerationStats).
    void countTrackSims(const std::vector<Individual*>& todo);
    /// As `trackValidation` notas do indivíduo nas pistas FIXAS de validação (inválido = 0). Não conta em
    /// `evaluations_`. Usa o avaliador em lote (GPU) se houver; senão a CPU, com `threads` threads.
    std::vector<double> validateOnTracks(const Individual& ind);
    /// IDENTIDADE NA PARTIDA (--init-pop; plano §6 S5): antes da geração 0, simula os N indivíduos da etapa na pista da geração 0 DUAS vezes no
    /// MESMO avaliador (a GPU float da rodada, ou a CPU): com o genoma como veio do arquivo e com o da etapa (cérebro mudo, colunas liberadas em
    /// zero). Nota e validade têm de ser iguais bit a bit; senão lista os diferentes e aborta. Essas simulações NÃO entram em `evaluations`
    /// (nem nos contadores de inválidas). Chamada só com stage.
    void verifyStageIdentity();
    void runAfpo(const std::function<void(const GenerationStats&, const Evolution&)>& onGeneration);
    double energyOf(const Individual& ind) const;
    void applyOperators(GenerationStats& st);
    void speciate();
    void reproduce();
    Genome synthesize() const;                 ///< Predação por Síntese: genoma "consenso" (da população inteira, ou do maior grupo de corpos com synthGroup)
    Genome synthesizeOf(const std::vector<const Individual*>& from) const;  ///< o consenso de um conjunto de indivíduos
    Individual makeRandom();

    EvoConfig cfg_;
    Rng rng_;
    InnovationTracker tracker_;
    std::vector<Individual> pop_;
    struct Species { int id; Genome representative; double bestFitness; int lastImproved; std::vector<int> members; };
    std::vector<Species> species_;
    int nextSpeciesId_ = 0, nextId_ = 0, generation_ = 0;
    double mutationScale_ = 1.0;
    double bestSoFar_ = -1.0;
    int lastGlobalImprovement_ = 0;
    long long evaluations_ = 0;
    long long reevaluations_ = 0;  ///< simulações de reavaliação dos sobreviventes (já somadas em evaluations_)
    Individual bestEver_;
    std::set<int> audited_;   ///< ids já auditados como candidatos a recorde (aceitos ou rejeitados)
    std::vector<std::shared_ptr<const Terrain>> valTracks_;  ///< pistas de validação (--track-per-gen), criadas uma vez
    std::set<int> validated_;  ///< ids já validados como topo da geração (--track-per-gen)
    long long invalidSims_ = 0, spikeSims_ = 0;  ///< contadores do modo pista (ver GenerationStats)
    long long invNan_ = 0, invExplosion_ = 0, invCom_ = 0, invVoxel_ = 0, invNoBody_ = 0, invOther_ = 0;  ///< idem, por motivo
    std::string stageIdentity_;     ///< ver stageIdentity()
    bool resumed_ = false;          ///< loadState foi chamado: run() continua em resumeGen_ com a população carregada
    int resumeGen_ = 0;
    double seconds_ = 0.0;          ///< `seconds` da última geração (vai no checkpoint)
    double secondsOffset_ = 0.0;    ///< segundos já gastos antes da retomada (a coluna `seconds` continua crescente)
    std::vector<double> trackRef_;  ///< notas brutas ordenadas dos simulados na pista da geração (referência do percentil)
};

}  // namespace genese
