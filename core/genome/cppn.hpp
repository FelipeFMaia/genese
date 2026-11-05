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

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "../body/voxel_grid.hpp"
#include "../math/rng.hpp"

namespace genese {

/// Funções de ativação dos nós (todas determinísticas, ver detmath.hpp).
enum class Activation : uint8_t { Identity = 0, Sin, Gauss, Sigmoid, Tanh, Abs, Square, Count };
const char* activationName(Activation a);
double activate(Activation a, double x);

enum class NodeType : uint8_t { Input = 0, Output = 1, Hidden = 2 };

/// Número fixo de entradas e saídas da CPPN.
constexpr int kNumInputs = 5;   ///< x, y, z, d, bias
constexpr int kNumOutputs = 5;  ///< presença, mole, rígido, músculo, fase

struct NodeGene {
    int id;
    NodeType type;
    Activation act;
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

private:
    int nextInnov_, nextNode_;
    std::map<std::pair<int, int>, int> conn_;
    std::map<int, int> split_;
};

/// Taxas de mutação (por filho). Multiplicadas pelo fator da "mutação variável".
struct MutationRates {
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
};

class Genome {
public:
    std::vector<NodeGene> nodes;  ///< ordenados por id
    std::vector<ConnGene> conns;  ///< ordenados por inovação
    double frequency = 2.0;       ///< ritmo dos músculos [Hz], restrito a [0,5; 4]
    /// FORÇA do músculo (amplitude da variação de tamanho), restrita a [0,05; 0,25].
    /// Negativo = "não evolui": usa o valor fixo de SimParams (genomas antigos e experimentos de controle).
    double amplitude = -1.0;

    /// Genoma mínimo: todas as entradas ligadas a todas as saídas, com pesos
    /// aleatórios, mais `extraNodes` divisões aleatórias (variedade inicial).
    static Genome random(Rng& rng, InnovationTracker& tracker, int extraNodes, bool evolveAmplitude = false);

    /// Aplica as mutações com probabilidades `rates` × `scale`.
    void mutate(Rng& rng, InnovationTracker& tracker, const MutationRates& rates, double scale);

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
    /// Queda da presença perto das paredes: presença = saída − falloff·d², com d a
    /// distância normalizada ao centro (0 no centro, 1 nos cantos). 0 = desligado.
    /// Evita que o corpo seja "cortado" pelas paredes da grade (faces planas, cara de
    /// caixa): os corpos tendem a ser compactos e os apêndices ficam possíveis.
    double centerFalloff = 0.0;
};

/// Constrói o corpo: avalia a CPPN em cada célula da grade, mantém a maior
/// componente conexa e apoia o corpo no chão.
VoxelGrid expressBody(const Genome& g, const BodySpec& spec);

}  // namespace genese
