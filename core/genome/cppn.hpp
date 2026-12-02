// =============================================================================
// cppn.hpp — O "DNA" das criaturas: uma CPPN evoluída por NEAT
// -----------------------------------------------------------------------------
// CPPN (Compositional Pattern-Producing Network, Stanley 2007) é uma pequena
// rede neural que funciona como uma FÓRMULA: recebe a posição de uma célula e
// diz o que existe ali.
//
//      entradas: x, y, z (em [-1, 1]), d (distância ao centro), bias = 1
//      saídas:   presença (>0 → existe voxel), 3 "notas" de material
//                (mole / rígido / músculo, vence a maior), fase do músculo
//
// Os nós internos usam funções como seno, gaussiana e valor absoluto. Compondo
// essas funções surgem padrões de natureza: simetria (gauss/abs de x),
// repetição (seno de z → segmentos), gradientes.
//
// A rede evolui por NEAT (Stanley & Miikkulainen 2002): começa pequena e as
// mutações acrescentam nós e conexões. Cada gene de conexão tem um NÚMERO DE
// INOVAÇÃO (a "data de nascimento" histórica), que permite alinhar dois genomas
// de topologias diferentes no cruzamento.
//
// O mesmo genoma também carrega um gene "global": a frequência do ritmo dos
// músculos (Hz).
// =============================================================================
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "../body/voxel_grid.hpp"
#include "../control/brain_spec.hpp"
#include "../math/rng.hpp"

namespace genese {

/// Faixa do gene de FORÇA do músculo (fração do tamanho). Teto de 20% decidido em
/// 2026-11-05 (era 25%); a literatura usa no máximo ±14% linear. O eixo "força" do
/// MAP-Elites usa a mesma faixa.
constexpr double kMinAmplitude = 0.05, kMaxAmplitude = 0.20;

/// Funções de ativação dos nós (todas determinísticas, ver detmath.hpp).
enum class Activation : uint8_t { Identity = 0, Sin, Gauss, Sigmoid, Tanh, Abs, Square, Count };
const char* activationName(Activation a);
double activate(Activation a, double x);

enum class NodeType : uint8_t { Input = 0, Output = 1, Hidden = 2 };

/// Número fixo de entradas e saídas da CPPN.
constexpr int kNumInputs = 5;   ///< x, y, z, d, bias
constexpr int kNumOutputs = 5;  ///< presença, mole, rígido, músculo, fase

/// Partes de um genoma SEPARADO (passo 5, Cheney et al. 2018): a rede do CORPO
/// (presença e materiais) e a rede do RITMO (fase dos músculos) não compartilham nós
/// nem ligações; só as entradas (x, y, z, d, bias) são comuns. Equivale a duas CPPNs.
enum Part : uint8_t { kBodyPart = 0, kRhythmPart = 1 };

struct NodeGene {
    int id;
    NodeType type;
    Activation act;
    uint8_t part = kBodyPart;  ///< só tem efeito em genomas separados (entradas: ignorado)
};

struct ConnGene {
    int in, out;      ///< ids dos nós
    double weight;
    bool enabled;
    int innov;        ///< número de inovação (histórico)
};

/// Registro de inovações de UMA geração: a mesma mutação estrutural feita em
/// dois indivíduos diferentes recebe o mesmo número (é o "mesmo gene").
class InnovationTracker {
public:
    /// Começa os contadores depois dos nós de entrada/saída e das conexões iniciais.
    InnovationTracker();
    /// Número de inovação da conexão (in → out); cria um novo se for inédita.
    int connInnov(int in, int out);
    /// Id do nó criado ao dividir a conexão de inovação `innov`; o mesmo em toda a geração.
    int splitNode(int innov);
    /// Chamado a cada nova geração (o NEAT só unifica inovações dentro da geração).
    void newGeneration();
    int nextNodeId() const { return nextNode_; }
    /// RESERVA os números de um genoma que veio de FORA da rodada (ex.: `--fixed-body`, o campeão de outra rodada): registra o
    /// par (in → out) de cada ligação com a inovação que ele já tem e põe os contadores de inovação e de id de nó ACIMA dos
    /// que o genoma usa. Sem isto, o rastreador recomeçava do zero e uma mutação de ritmo ganhava um id de nó ou uma inovação
    /// JÁ USADOS pelo corpo do arquivo (nó duplicado no genoma; síntese que funde genes diferentes), e o corpo fixo deixava
    /// de ser fixo. Só é chamada com corpo fixo: o caminho normal não passa por aqui.
    void reserveFor(const std::vector<std::array<int, 3>>& conns /* {in, out, innov} */, int maxNodeId);
    /// Estado completo em texto (contadores e os dois registros), para o checkpoint da evolução (Evolution::saveState): uma linha,
    /// só inteiros. `loadText` o restaura exatamente (devolve false se o texto for inválido).
    std::string saveText() const;
    bool loadText(const std::string& text);

private:
    int nextInnov_, nextNode_;
    std::map<std::pair<int, int>, int> conn_;
    std::map<int, int> split_;
};

/// Estilo de mutação (ver docs/DIARIO.md, "Passo 1", e docs/ESTUDO_EVOSORO.md §2.3).
///   Small:   UMA mutação pequena por filho (um peso, uma ligação, um nó...), sorteada
///            entre os tipos possíveis e REPETIDA até o corpo ou o ritmo mudar, como no
///            evosoro. Mudança típica do corpo: ~3% (o filho parece com o pai).
///   Classic: o estilo NEAT original (cada tipo com a sua chance, e 80% dos filhos têm
///            TODOS os pesos perturbados). Medido: ~40% do corpo muda e 11% dos filhos
///            saem clones. Mantido só para comparação (rodadas A e B usaram este).
enum class MutationStyle : uint8_t { Small = 0, Classic = 1 };

/// Taxas de mutação (por filho). Multiplicadas pelo fator da "mutação variável".
/// No estilo Small, só weightSigma, freqSigma e ampSigma são usados; o fator da
/// mutação variável vira o NÚMERO de mutações seguidas por filho (1 a 4).
struct MutationRates {
    MutationStyle style = MutationStyle::Small;
    int maxTries = 1500;          ///< Small: tentativas até achar um filho diferente e válido (evosoro: 1500)
    double weightPerturb = 0.8;   ///< chance de perturbar os pesos
    double weightSigma = 0.5;     ///< desvio da perturbação gaussiana
    double weightReset = 0.1;     ///< dentro da perturbação: chance de sortear o peso do zero
    double addConn = 0.12;
    double addNode = 0.05;
    double changeAct = 0.06;
    double toggleEnable = 0.02;
    double freqPerturb = 0.2;
    double freqSigma = 0.25;      ///< [Hz]
    double ampSigma = 0.03;       ///< desvio da mutação da força do músculo
    /// Partes do genoma SEPARADO (varyGenomeSeparated), sorteadas com UM número u = rng.uniform():
    ///   corpo se u < bodyShare; cérebro se o genoma TEM cérebro e u >= 1 − brainShare; senão, ritmo.
    /// Os padrões (0,5 e 0,25) dão corpo 50%, ritmo 25% e cérebro 25% com cérebro, e, SEM cérebro, exatamente o
    /// `rng.chance(0.5)` de sempre (corpo 50%, ritmo 50%): o caminho cego não muda nenhum bit. bodyShare = 0 é o corpo FIXO.
    double bodyShare = 0.5;
    double brainShare = 0.25;
};

class Genome {
public:
    std::vector<NodeGene> nodes;  ///< ordenados por id
    std::vector<ConnGene> conns;  ///< ordenados por inovação
    double frequency = 2.0;       ///< ritmo dos músculos [Hz], restrito a [0,5; 4]
    /// FORÇA do músculo (amplitude da variação de tamanho), restrita a [0,05; 0,20].
    /// Negativo = "não evolui": usa o valor fixo de SimParams (genomas antigos e experimentos de controle).
    double amplitude = -1.0;
    /// Força GRAVADA mas não mutável: usada quando a força é fixa na rodada (ex.: a
    /// varredura 20/14/10/6%). Assim cada genoma carrega a força com que foi avaliado,
    /// e replays, confirmação na CPU e o site não podem cair no padrão de 20% por engano.
    bool amplitudeFixed = false;
    /// SIMETRIA BILATERAL (empurrão opcional): o CORPO é desenhado com |x| no lugar de x,
    /// então sai espelhado pelo plano x = 0, como em quase todo animal. O RITMO continua
    /// recebendo x com sinal: as duas metades podem pulsar em tempos diferentes (trote,
    /// passada alternada), em vez de serem obrigadas a pulsar juntas. Fica gravado no
    /// genoma para que replays, confirmação e o site desenhem o mesmo corpo.
    bool bilateral = false;
    /// QUEDA RADIAL do corpo (`--falloff`, presença = saída − falloff·d²; ver BodySpec::centerFalloff),
    /// GRAVADA no genoma como `bilateral`: ela muda o corpo que a CPPN desenha, então replays, a
    /// confirmação na CPU (gpu-check, genese-reeval), o inspect e o site (WASM) precisam desenhar o
    /// MESMO corpo sem ler o config.txt da rodada. 0 = sem queda; genomas sem o campo no JSON ficam
    /// em 0 (e a queda do BodySpec, se houver, continua valendo: ver expressBody). No JSON só
    /// aparece quando é diferente de 0, para que genomas sem a opção tenham o JSON de sempre.
    double falloff = 0.0;
    /// CORPO PRONTO (`--fixed-grid`; docs/DIARIO.md, 02/12 "Natureza"): grade de materiais N×N×N dada de FORA da CPPN (um bicho
    /// "da natureza" desenhado à mão ou lido de arquivo), gravada NO GENOMA como `falloff` e `bilateral`, para que replays, a confirmação
    /// na CPU, o inspect e o site (WASM) desenhem o MESMO corpo sem ler o config.txt. N³ caracteres '0' a '3' (Material: vazio, mole,
    /// rígido, músculo), na ordem do VoxelGrid (índice x + N·(y + N·z), y = 0 é o chão). VAZIA (padrão) = o corpo vem da CPPN, como
    /// sempre; o JSON só traz a chave quando ela existe, então genomas comuns têm o JSON de sempre, byte a byte. Com a grade, a CPPN
    /// só desenha a FASE de cada músculo (a parte do ritmo); a presença e os materiais dela não valem (ver expressBody).
    std::string fixedGrid;
    /// Genoma SEPARADO em corpo e ritmo (ver Part). Mutações e novas ligações respeitam
    /// as partes. false = genomas antigos (uma rede só, sem restrições).
    bool separated = false;
    /// CÉREBRO (controle de nível 2; docs/PLANO_SENTIDOS_2026-11-27.md): a terceira parte do genoma, ao lado do corpo e do ritmo.
    /// Vetor de pesos (mapa em brainSpec.layout()); VAZIO = o bicho é cego (o caminho de sempre). Com cérebro, `brainSpec`
    /// (tamanhos, período, escalas, máscaras) vai INTEIRO no JSON, num bloco "brain" no fim com "version": 2.
    std::vector<double> brain;
    BrainSpec brainSpec;
    bool hasBrain() const { return !brain.empty(); }

    /// Genoma mínimo: todas as entradas ligadas a todas as saídas, com pesos
    /// aleatórios, mais `extraNodes` divisões aleatórias (variedade inicial).
    static Genome random(Rng& rng, InnovationTracker& tracker, int extraNodes, bool evolveAmplitude = false,
                         bool separated = false);

    /// Estilo Classic: aplica cada tipo de mutação com a sua probabilidade (`rates` × `scale`).
    void mutate(Rng& rng, InnovationTracker& tracker, const MutationRates& rates, double scale);

    /// Estilo Small: aplica UMA mutação, sorteada uniformemente entre os tipos que
    /// fazem sentido neste genoma (mudar um peso, ligação nova, nó novo, trocar a
    /// função de um nó oculto, ligar/desligar uma ligação, frequência, força).
    /// Não garante que o corpo mude: quem garante é varyGenome().
    /// `part`: -1 = qualquer (genomas antigos); kBodyPart / kRhythmPart = só aquela parte
    /// (a do ritmo inclui frequência e força).
    void mutateOne(Rng& rng, InnovationTracker& tracker, const MutationRates& rates, int part = -1);

    /// Parte de um nó: -1 para entradas (compartilhadas), senão a parte guardada.
    int partOf(int nodeId) const;

    // ----- Operadores individuais (usados pelos dois estilos) -----
    // (`part` = -1: qualquer parte; senão, só ligações/nós daquela parte)
    bool opPerturbOneWeight(Rng& rng, double sigma, int part = -1);   ///< um peso habilitado + N(0, σ)
    bool opAddConnection(Rng& rng, InnovationTracker& tracker, int part = -1);
    bool opAddNode(Rng& rng, InnovationTracker& tracker, int part = -1);
    bool opChangeActivation(Rng& rng, int part = -1);
    bool opToggleConnection(Rng& rng, int part = -1);
    bool opPerturbFrequency(Rng& rng, double sigma);
    bool opPerturbAmplitude(Rng& rng, double sigma);

    /// Cruzamento NEAT: genes alinhados por inovação; os disjuntos e excedentes
    /// vêm do pai mais apto (`a` deve ser o mais apto).
    static Genome crossover(const Genome& a, const Genome& b, Rng& rng);

    /// Distância de compatibilidade: δ = c1·E/N + c2·D/N + c3·W̄ (+ diferença de frequência).
    static double distance(const Genome& a, const Genome& b);

    /// true se já existe caminho de `from` até `to` (usado para manter a rede acíclica).
    bool reaches(int from, int to) const;
    bool hasConn(int in, int out) const;
    const NodeGene* node(int id) const;

    /// Adiciona uma conexão se ela não cria ciclo nem duplica outra. Devolve true se adicionou.
    bool addConnection(int in, int out, double weight, InnovationTracker& tracker);

    /// Número de nós ocultos e de conexões habilitadas (medidas de complexidade).
    int hiddenCount() const;
    int enabledConnCount() const;

    /// Serialização JSON (para arquivos de resultado e para o site).
    std::string toJson() const;
    /// Lê o formato produzido por toJson(). Devolve false se o texto for inválido.
    static bool fromJson(const std::string& json, Genome& out);
};

/// Rede pronta para avaliar: nós em ordem topológica (calculada uma vez).
class CppnNetwork {
public:
    explicit CppnNetwork(const Genome& g);
    /// Avalia a rede. in[5] = entradas; out[5] = saídas.
    void eval(const double* in, double* out) const;

private:
    struct Incoming { int src; double w; };
    struct Step { int slot; Activation act; int begin, end; };  // nó em ordem topológica
    std::vector<Step> order_;
    std::vector<Incoming> incoming_;
    std::vector<int> outputSlots_;
    int numSlots_ = 0;
    mutable std::vector<double> value_;
};

/// Parâmetros da "expressão" do genoma em corpo.
struct BodySpec {
    int resolution = 6;      ///< grade N×N×N
    int minVoxels = 4;       ///< corpos menores que isso são inválidos
    /// PISO DE TAMANHO: fração mínima da grade que o corpo precisa ocupar (depois de
    /// ficar só com a maior componente). Abaixo disso, o corpo é inválido. O evosoro usa
    /// 30% (exemplo básico) e os Xenobots, 25 a 50%. Sem piso, o mapa enche de
    /// "migalhas" (medido: 9 a 14% dos corpos ficam abaixo de 25%). 0 = desligado.
    double minFill = 0.25;
    /// Queda da presença perto das paredes: presença = saída − falloff·d², com d a
    /// distância normalizada ao centro (0 no centro, 1 nos cantos). 0 = desligado.
    /// Evita que o corpo seja "cortado" pelas paredes da grade (faces planas, cara de
    /// caixa): os corpos tendem a ser compactos e os apêndices ficam possíveis.
    double centerFalloff = 0.0;
    // (O genoma pode trazer a própria queda, Genome::falloff; se for != 0, ela vale no lugar desta.)
};

/// Constrói o corpo: avalia a CPPN em cada célula da grade, mantém a maior
/// componente conexa e apoia o corpo no chão. Se o genoma traz um CORPO PRONTO
/// (`Genome::fixedGrid`, opção `--fixed-grid`), os materiais vêm dele e a CPPN só dá a fase
/// dos músculos (sem maior componente, sem piso de tamanho: a grade é dada).
VoxelGrid expressBody(const Genome& g, const BodySpec& spec);

/// true se o corpo pode ser simulado: não vazio (já passou pelo piso de tamanho
/// em expressBody) e com pelo menos um músculo.
bool viableBody(const VoxelGrid& body);

/// Gera um FILHO a partir de `base` (cópia do pai ou resultado de um cruzamento).
///   Small:   repete [copiar base → `nOps` mutações pequenas] até o filho ser viável
///            E diferente da base no corpo (material de algum voxel, fase de algum
///            músculo) ou nos genes globais. Como só a CPPN é recalculada (microssegundos),
///            as tentativas são baratas; a simulação (segundos) só roda uma vez.
///   Classic: uma chamada de Genome::mutate (comportamento antigo).
/// `scale` = fator da mutação variável. No Small vira nOps = arredondar(scale), de 1 a 4.
/// Se `tries` não for nulo, recebe o número de tentativas (Small).
Genome varyGenome(const Genome& base, const BodySpec& spec, Rng& rng, InnovationTracker& tracker,
                  const MutationRates& rates, double scale, int* tries = nullptr);

/// Genoma aleatório com corpo VIÁVEL (sorteia de novo até conseguir, como o
/// add_random_individual do evosoro). Até 1000 tentativas; depois devolve o último.
Genome randomViableGenome(Rng& rng, InnovationTracker& tracker, int extraNodesMax, bool evolveAmplitude,
                          const BodySpec& spec, bool separated = false);

/// Variação de um genoma SEPARADO (passo 5): sorteia, com 50% de chance cada, mexer
/// SÓ no corpo ou SÓ no ritmo (Cheney et al. 2018: "nunca nos dois"), e repete a
/// mutação (estilo Small) até a parte escolhida mudar de fato e o corpo ser viável:
///   corpo → algum voxel muda de material;  ritmo → muda a fase de algum músculo,
///   a frequência ou a força.
/// `bodyChanged` recebe true se foi uma mutação de corpo (é ela que zera a "idade
/// morfológica" na proteção do estreante).
/// `occupancyChanged` (opcional) recebe a fração de células da grade cuja OCUPAÇÃO (vazia ×
/// cheia, ignorando o material) difere entre o pai e o filho devolvido
/// (VoxelGrid::occupancyChangedFraction): é a medida do limiar `--protect-threshold`
/// (Cheney et al. 2018: a idade só zera se uma fração mínima do corpo mudou). Medir não
/// consome números aleatórios nem altera o resultado da mutação.
Genome varyGenomeSeparated(const Genome& base, const BodySpec& spec, Rng& rng, InnovationTracker& tracker,
                           const MutationRates& rates, double scale, bool* bodyChanged, int* tries = nullptr,
                           double* occupancyChanged = nullptr);

}  // namespace genese
