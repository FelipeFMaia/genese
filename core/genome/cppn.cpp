// =============================================================================
// cppn.cpp — Implementação do genoma CPPN-NEAT (ver cppn.hpp)
// -----------------------------------------------------------------------------
// Uma CPPN (Stanley 2007) é uma rede que, dadas as coordenadas de uma célula, diz se há voxel
// ali, de que material e com que fase de músculo; evoluída por NEAT (Stanley & Miikkulainen
// 2002). Em ordem: ativações (determinísticas, sem libm); registro de inovações; consultas e
// edição da estrutura do genoma; operadores de mutação (estilos `classic` e `small`) e
// cruzamento; distância de compatibilidade; JSON (17 dígitos, ida e volta exata); a rede
// avaliável (CppnNetwork, ordem topológica fixa); e a EXPRESSÃO do corpo (expressBody).
// =============================================================================
#include "cppn.hpp"

#include "../control/brain.hpp"

#include <algorithm>
#include <sstream>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "../math/detmath.hpp"

namespace genese {

namespace {
// Ids fixos: entradas 0..4 (x, y, z, d, bias), saídas 5..9.
constexpr int kFirstOutput = kNumInputs;
constexpr int kFirstHidden = kNumInputs + kNumOutputs;
constexpr double kMaxWeight = 6.0;
constexpr double kMinFreq = 0.5, kMaxFreq = 4.0;
// Força do músculo: teto de 20% (decisão do Felipe, 2026-11-05; era 25%). A literatura
// usa no máximo ±14% linear (Xenobots, Cheney 2018); 20% preserva os movimentos fortes.
constexpr double kMinAmp = kMinAmplitude, kMaxAmp = kMaxAmplitude;  // definidos em cppn.hpp

inline double clampW(double w) { return std::max(-kMaxWeight, std::min(kMaxWeight, w)); }

/// Sorteia uma ativação para um nó oculto (a identidade é menos útil; as outras compõem padrões).
Activation randomHiddenAct(Rng& rng) {
    static const Activation pool[] = {Activation::Sin, Activation::Gauss, Activation::Sigmoid,
                                      Activation::Tanh, Activation::Abs, Activation::Square, Activation::Identity};
    return pool[rng.below(7)];
}
}  // namespace

// -----------------------------------------------------------------------------
// Ativações
// -----------------------------------------------------------------------------
const char* activationName(Activation a) {
    switch (a) {
        case Activation::Identity: return "identity";
        case Activation::Sin: return "sin";
        case Activation::Gauss: return "gauss";
        case Activation::Sigmoid: return "sigmoid";
        case Activation::Tanh: return "tanh";
        case Activation::Abs: return "abs";
        case Activation::Square: return "square";
        default: return "?";
    }
}

// Função de ativação de um nó da CPPN (Stanley 2007). Todas usam as versões determinísticas de detmath.hpp
// (nunca a libm) e, exceto identity e sin, saem CENTRADAS em [−1, 1]: gauss e sigmoid são reescalonadas
// por 2f − 1; abs e square operam sobre tanh(x).
double activate(Activation a, double x) {
    switch (a) {
        case Activation::Sin: return det::sin(x);
        case Activation::Gauss: return det::gauss(x) * 2.0 - 1.0;   // centrada: [-1, 1]
        case Activation::Sigmoid: return det::sigmoid(x) * 2.0 - 1.0;
        case Activation::Tanh: return det::tanh(x);
        // Abs e Square ficam CENTRADAS e LIMITADAS a [-1, 1], como as demais. Na versão
        // crua (|x| e x², só positivas), redes grandes empurravam a saída "presença" para
        // positivo em toda parte e o corpo virava um cubo maciço (visto na galeria).
        case Activation::Abs: return 2.0 * std::fabs(det::tanh(x)) - 1.0;
        case Activation::Square: { const double t = det::tanh(x); return 2.0 * t * t - 1.0; }
        default: return x;
    }
}

// -----------------------------------------------------------------------------
// Registro de inovações
// -----------------------------------------------------------------------------
InnovationTracker::InnovationTracker() {
    // As conexões iniciais (entrada i → saída o) têm inovação fixa i·5 + o.
    for (int i = 0; i < kNumInputs; ++i)
        for (int o = 0; o < kNumOutputs; ++o) conn_[{i, kFirstOutput + o}] = i * kNumOutputs + o;
    nextInnov_ = kNumInputs * kNumOutputs;
    nextNode_ = kFirstHidden;
}

// Número de inovação de uma conexão (in → out): o mesmo par recebe sempre o mesmo número (NEAT, Stanley &
// Miikkulainen 2002, seção 3.2), o que permite alinhar genes homólogos no cruzamento e na distância.
int InnovationTracker::connInnov(int in, int out) {
    auto it = conn_.find({in, out});
    if (it != conn_.end()) return it->second;
    const int id = nextInnov_++;
    conn_[{in, out}] = id;
    return id;
}

// Reserva números já usados por genomas que vieram de arquivo (corpo fixo, etapa incremental): o rastreador
// novo passa a conhecer essas inovações e esses ids de nó, e nunca os reutiliza para outra coisa.
void InnovationTracker::reserveFor(const std::vector<std::array<int, 3>>& conns, int maxNodeId) {
    for (const auto& c : conns) {
        conn_[{c[0], c[1]}] = c[2];
        if (c[2] + 1 > nextInnov_) nextInnov_ = c[2] + 1;
    }
    if (maxNodeId + 1 > nextNode_) nextNode_ = maxNodeId + 1;
}

// Serializa o rastreador para o checkpoint. Os mapas são std::map, então a saída tem ordem fixa.
std::string InnovationTracker::saveText() const {
    // formato: nextInnov nextNode nConn {in out innov}* nSplit {innov node}*  (os mapas são std::map: ordem fixa)
    std::string t = std::to_string(nextInnov_) + " " + std::to_string(nextNode_) + " " + std::to_string(conn_.size());
    for (const auto& kv : conn_) t += " " + std::to_string(kv.first.first) + " " + std::to_string(kv.first.second) + " " + std::to_string(kv.second);
    t += " " + std::to_string(split_.size());
    for (const auto& kv : split_) t += " " + std::to_string(kv.first) + " " + std::to_string(kv.second);
    return t;
}

// Inverso de saveText. Devolve false se o texto estiver truncado; só altera o rastreador se a leitura toda deu certo.
bool InnovationTracker::loadText(const std::string& text) {
    std::istringstream in(text);
    size_t nc = 0, ns = 0;
    int ni = 0, nn = 0;
    if (!(in >> ni >> nn >> nc)) return false;
    std::map<std::pair<int, int>, int> conn;
    std::map<int, int> split;
    for (size_t i = 0; i < nc; ++i) {
        int a, b, c;
        if (!(in >> a >> b >> c)) return false;
        conn[{a, b}] = c;
    }
    if (!(in >> ns)) return false;
    for (size_t i = 0; i < ns; ++i) {
        int a, b;
        if (!(in >> a >> b)) return false;
        split[a] = b;
    }
    nextInnov_ = ni; nextNode_ = nn; conn_ = std::move(conn); split_ = std::move(split);
    return true;
}

// Id do nó criado ao dividir a conexão de inovação `innov`: a mesma divisão, na mesma geração, recebe o mesmo id.
int InnovationTracker::splitNode(int innov) {
    auto it = split_.find(innov);
    if (it != split_.end()) return it->second;
    const int id = nextNode_++;
    split_[innov] = id;
    return id;
}

void InnovationTracker::newGeneration() {
    // Mantém o registro das conexões (mesmo par = mesmo gene, para sempre), mas
    // as divisões de nó só são unificadas dentro da geração, como no NEAT original.
    split_.clear();
}

// -----------------------------------------------------------------------------
// Consultas de estrutura
// -----------------------------------------------------------------------------
const NodeGene* Genome::node(int id) const {
    auto it = std::lower_bound(nodes.begin(), nodes.end(), id, [](const NodeGene& n, int v) { return n.id < v; });
    return (it != nodes.end() && it->id == id) ? &*it : nullptr;
}

// Já existe uma conexão in → out (habilitada ou não)?
bool Genome::hasConn(int in, int out) const {
    for (const ConnGene& c : conns)
        if (c.in == in && c.out == out) return true;
    return false;
}

// Há caminho de `from` até `to`? Usada para recusar uma conexão que criaria ciclo (a CPPN tem de ser acíclica).
bool Genome::reaches(int from, int to) const {
    // Busca em profundidade por TODAS as conexões (inclusive desabilitadas, que
    // podem ser religadas depois): garante que a rede nunca terá ciclo.
    if (from == to) return true;
    std::vector<int> stack{from}, seen{from};
    while (!stack.empty()) {
        const int n = stack.back();
        stack.pop_back();
        for (const ConnGene& c : conns) {
            if (c.in != n) continue;
            if (c.out == to) return true;
            if (std::find(seen.begin(), seen.end(), c.out) == seen.end()) {
                seen.push_back(c.out);
                stack.push_back(c.out);
            }
        }
    }
    return false;
}

// Acrescenta a conexão in → out com o peso dado (truncado em ±6), mantendo as conexões ordenadas por inovação.
// Recusa: nó inexistente, laço, fluxo ao contrário (saída → ?, ? → entrada), duplicata, ciclo e, no genoma
// separado, ligação entre as partes de corpo e de ritmo (só as entradas são comuns).
bool Genome::addConnection(int in, int out, double weight, InnovationTracker& tracker) {
    const NodeGene* a = node(in);
    const NodeGene* b = node(out);
    if (!a || !b || in == out) return false;
    if (b->type == NodeType::Input || a->type == NodeType::Output) return false;  // fluxo: entrada → oculto → saída
    if (hasConn(in, out) || reaches(out, in)) return false;                       // duplicada ou criaria ciclo
    // Genoma separado: uma ligação só pode ir de uma entrada (comum) ou de um nó da
    // MESMA parte. Assim, o corpo e o ritmo nunca se misturam.
    if (separated && a->type != NodeType::Input && a->part != b->part) return false;
    ConnGene c{in, out, clampW(weight), true, tracker.connInnov(in, out)};
    conns.insert(std::upper_bound(conns.begin(), conns.end(), c.innov,
                                  [](int v, const ConnGene& x) { return v < x.innov; }),
                 c);
    return true;
}

// Parte (corpo = 0 ou ritmo = 1) de um nó; −1 para entradas (comuns às duas) e ids desconhecidos.
int Genome::partOf(int nodeId) const {
    const NodeGene* n = node(nodeId);
    if (!n || n->type == NodeType::Input) return -1;
    return n->part;
}

// Número de nós ocultos.
int Genome::hiddenCount() const {
    return static_cast<int>(std::count_if(nodes.begin(), nodes.end(), [](const NodeGene& n) { return n.type == NodeType::Hidden; }));
}

// Número de conexões habilitadas.
int Genome::enabledConnCount() const {
    return static_cast<int>(std::count_if(conns.begin(), conns.end(), [](const ConnGene& c) { return c.enabled; }));
}

// -----------------------------------------------------------------------------
// Criação e mutação
// -----------------------------------------------------------------------------
Genome Genome::random(Rng& rng, InnovationTracker& tracker, int extraNodes, bool evolveAmplitude, bool separated) {
    Genome g;
    g.separated = separated;
    for (int i = 0; i < kNumInputs; ++i) g.nodes.push_back({i, NodeType::Input, Activation::Identity});
    // Saídas 0–3 (presença e 3 materiais) são do CORPO; a 4 (fase) é do RITMO.
    for (int o = 0; o < kNumOutputs; ++o)
        g.nodes.push_back({kFirstOutput + o, NodeType::Output, Activation::Identity,
                           static_cast<uint8_t>(o == kNumOutputs - 1 ? kRhythmPart : kBodyPart)});
    for (int i = 0; i < kNumInputs; ++i)
        for (int o = 0; o < kNumOutputs; ++o)
            g.conns.push_back({i, kFirstOutput + o, clampW(rng.normal(0.0, 1.5)), true, i * kNumOutputs + o});
    g.frequency = rng.uniform(1.0, 3.0);
    if (evolveAmplitude) g.amplitude = rng.uniform(kMinAmp, kMaxAmp);
    // Algumas divisões iniciais dão curvas (seno, gaussiana...) desde a geração 0:
    // sem elas, a CPPN linear só desenharia "meios-espaços" e esferas.
    MutationRates onlyNodes;
    onlyNodes.weightPerturb = onlyNodes.addConn = onlyNodes.changeAct = onlyNodes.toggleEnable = onlyNodes.freqPerturb = 0.0;
    onlyNodes.addNode = 1.0;
    for (int k = 0; k < extraNodes; ++k) g.mutate(rng, tracker, onlyNodes, 1.0);
    return g;
}

// ----- Operadores individuais -----
// Cada um devolve true se conseguiu alterar o genoma (por exemplo, "trocar a
// função de um nó oculto" não faz nada numa rede sem nós ocultos).

bool Genome::opPerturbOneWeight(Rng& rng, double sigma, int part) {
    // Um peso só, como em evosoro/networks.py (mutate_weight). Só entre as ligações
    // habilitadas: mexer numa desligada não mudaria nada. A parte de uma ligação é a
    // parte do nó de DESTINO.
    std::vector<int> on;
    for (size_t i = 0; i < conns.size(); ++i)
        if (conns[i].enabled && (part < 0 || partOf(conns[i].out) == part)) on.push_back(static_cast<int>(i));
    if (on.empty()) return false;
    ConnGene& c = conns[on[rng.below(static_cast<uint32_t>(on.size()))]];
    c.weight = clampW(c.weight + rng.normal(0.0, sigma));
    return true;
}

// Mutação "ligação nova": sorteia pares de nós (até 20 vezes) até addConnection aceitar. `part` ≥ 0 restringe
// o destino à parte de corpo ou de ritmo, e o peso inicial é N(0; 1,5).
bool Genome::opAddConnection(Rng& rng, InnovationTracker& tracker, int part) {
    // Nova conexão entre dois nós ainda não ligados (até 20 tentativas de sorteio).
    for (int attempt = 0; attempt < 20; ++attempt) {
        const NodeGene& a = nodes[rng.below(static_cast<uint32_t>(nodes.size()))];
        const NodeGene& b = nodes[rng.below(static_cast<uint32_t>(nodes.size()))];
        if (part >= 0 && (b.type == NodeType::Input || b.part != part)) continue;  // destino tem de ser da parte
        if (addConnection(a.id, b.id, rng.normal(0.0, 1.5), tracker)) return true;
    }
    return false;
}

// Mutação "nó novo" (NEAT): divide uma conexão habilitada A→B em A→N→B. Nada de ciclo possível, e a função de
// ativação do nó é sorteada entre as curvas (randomHiddenAct).
bool Genome::opAddNode(Rng& rng, InnovationTracker& tracker, int part) {
    // Divide uma conexão habilitada A→B em A→N→B (peso 1 na entrada, peso antigo na
    // saída). O nó novo já nasce com uma função curva (seno, gaussiana...), então o
    // padrão muda, mas a "força" do caminho antigo é preservada.
    std::vector<int> enabled;
    for (size_t i = 0; i < conns.size(); ++i)
        if (conns[i].enabled && (part < 0 || partOf(conns[i].out) == part)) enabled.push_back(static_cast<int>(i));
    if (enabled.empty()) return false;
    ConnGene old = conns[enabled[rng.below(static_cast<uint32_t>(enabled.size()))]];
    const int nid = tracker.splitNode(old.innov);
    if (node(nid)) return false;  // este genoma já dividiu esta conexão antes
    for (ConnGene& c : conns)
        if (c.innov == old.innov) c.enabled = false;
    // O nó novo herda a parte do destino da ligação dividida (corpo ou ritmo).
    NodeGene n{nid, NodeType::Hidden, randomHiddenAct(rng), static_cast<uint8_t>(node(old.out)->part)};
    nodes.insert(std::upper_bound(nodes.begin(), nodes.end(), nid, [](int v, const NodeGene& x) { return v < x.id; }), n);
    addConnection(old.in, nid, 1.0, tracker);
    addConnection(nid, old.out, old.weight, tracker);
    return true;
}

// Mutação "trocar a função de um nó oculto": sorteia o nó e uma nova função (false se não há nó oculto ou se a sorteada coincide com a atual).
bool Genome::opChangeActivation(Rng& rng, int part) {
    std::vector<NodeGene*> hidden;
    for (NodeGene& n : nodes)
        if (n.type == NodeType::Hidden && (part < 0 || n.part == part)) hidden.push_back(&n);
    if (hidden.empty()) return false;
    NodeGene* n = hidden[rng.below(static_cast<uint32_t>(hidden.size()))];
    const Activation old = n->act;
    n->act = randomHiddenAct(rng);
    return n->act != old;
}

// Mutação "liga/desliga": inverte o bit `enabled` de uma conexão sorteada (habilitada ou não).
bool Genome::opToggleConnection(Rng& rng, int part) {
    std::vector<int> cand;
    for (size_t i = 0; i < conns.size(); ++i)
        if (part < 0 || partOf(conns[i].out) == part) cand.push_back(static_cast<int>(i));
    if (cand.empty()) return false;
    ConnGene& c = conns[cand[rng.below(static_cast<uint32_t>(cand.size()))]];
    c.enabled = !c.enabled;
    return true;
}

// Mutação do gene global de frequência: soma N(0, σ) e trunca em [kMinFreq, kMaxFreq] (0,5 a 4 Hz, constantes no topo deste arquivo).
bool Genome::opPerturbFrequency(Rng& rng, double sigma) {
    frequency = std::max(kMinFreq, std::min(kMaxFreq, frequency + rng.normal(0.0, sigma)));
    return true;
}

// Mutação do gene global de força do músculo: soma N(0, σ) e trunca em [kMinAmplitude, kMaxAmplitude] (5% a 20%). Sem efeito (false) se
// a força é fixa da rodada (`--muscle-amp`).
bool Genome::opPerturbAmplitude(Rng& rng, double sigma) {
    if (amplitude < 0.0 || amplitudeFixed) return false;  // este genoma não evolui a força
    amplitude = std::max(kMinAmp, std::min(kMaxAmp, amplitude + rng.normal(0.0, sigma)));
    return true;
}

// ----- Estilo Classic (NEAT original): cada tipo com a sua chance -----
void Genome::mutate(Rng& rng, InnovationTracker& tracker, const MutationRates& r, double scale) {
    auto p = [&](double base) { return std::min(1.0, base * scale); };

    // (1) Pesos: TODOS recebem perturbação gaussiana ou, raramente, um valor novo.
    if (rng.chance(p(r.weightPerturb)))
        for (ConnGene& c : conns)
            c.weight = clampW(rng.chance(r.weightReset) ? rng.normal(0.0, 1.5) : c.weight + rng.normal(0.0, r.weightSigma * scale));
    if (rng.chance(p(r.addConn))) opAddConnection(rng, tracker);         // (2) ligação nova
    if (rng.chance(p(r.addNode))) opAddNode(rng, tracker);               // (3) nó novo
    if (rng.chance(p(r.changeAct))) opChangeActivation(rng);             // (4) função de um nó
    if (rng.chance(p(r.toggleEnable))) opToggleConnection(rng);          // (5) liga/desliga
    if (rng.chance(p(r.freqPerturb))) opPerturbFrequency(rng, r.freqSigma);  // (6) ritmo
    if (amplitude >= 0.0 && !amplitudeFixed && rng.chance(p(r.freqPerturb))) opPerturbAmplitude(rng, r.ampSigma);  // (7) força
}

// ----- Estilo Small (evosoro): UMA mutação, tipo sorteado uniformemente -----
void Genome::mutateOne(Rng& rng, InnovationTracker& tracker, const MutationRates& r, int part) {
    // Como em evosoro/tools/mutation.py: sorteia o TIPO com chances iguais. Tipos
    // impossíveis neste genoma (força num genoma que não a evolui) ficam de fora;
    // tipos que falham (nó oculto inexistente) apenas não mudam nada, e a
    // repetição em varyGenome() cuida disso.
    enum Op { Weight, AddConn, AddNode, ChangeAct, Toggle, Freq, Amp };
    Op ops[7];
    int n = 0;
    // Genoma separado: a parte do CORPO só tem os 5 operadores de rede; a do RITMO tem
    // os 5 (na rede da fase) mais frequência e força.
    for (Op o : {Weight, AddConn, AddNode, ChangeAct, Toggle}) ops[n++] = o;
    if (part != kBodyPart) {
        ops[n++] = Freq;
        if (amplitude >= 0.0 && !amplitudeFixed) ops[n++] = Amp;
    }
    switch (ops[rng.below(static_cast<uint32_t>(n))]) {
        case Weight: opPerturbOneWeight(rng, r.weightSigma, part); break;
        case AddConn: opAddConnection(rng, tracker, part); break;
        case AddNode: opAddNode(rng, tracker, part); break;
        case ChangeAct: opChangeActivation(rng, part); break;
        case Toggle: opToggleConnection(rng, part); break;
        case Freq: opPerturbFrequency(rng, r.freqSigma); break;
        case Amp: opPerturbAmplitude(rng, r.ampSigma); break;
    }
}

// -----------------------------------------------------------------------------
// Cruzamento NEAT
// -----------------------------------------------------------------------------
Genome Genome::crossover(const Genome& a, const Genome& b, Rng& rng) {
    Genome child;
    child.separated = a.separated;  // as partes (corpo/ritmo) vêm com os nós de a
    child.fixedGrid = a.fixedGrid;  // corpo pronto (--fixed-grid): é da rodada, os dois pais têm o mesmo
    child.frequency = rng.chance(0.5) ? a.frequency : b.frequency;
    child.amplitude = rng.chance(0.5) ? a.amplitude : b.amplitude;
    size_t j = 0;
    for (const ConnGene& ca : a.conns) {
        while (j < b.conns.size() && b.conns[j].innov < ca.innov) ++j;  // genes só de b: descartados (a é o mais apto)
        ConnGene g = ca;
        if (j < b.conns.size() && b.conns[j].innov == ca.innov) {
            const ConnGene& cb = b.conns[j];
            if (rng.chance(0.5)) g.weight = cb.weight;                  // gene comum: peso de um dos pais
            if (!ca.enabled || !cb.enabled) g.enabled = !rng.chance(0.75);  // desligado em algum pai: 75% desligado
        }
        child.conns.push_back(g);
    }
    // Nós: todos os de a (que define a estrutura). A ativação de um nó comum vem de um dos pais.
    child.nodes = a.nodes;
    for (NodeGene& n : child.nodes)
        if (n.type == NodeType::Hidden)
            if (const NodeGene* nb = b.node(n.id); nb && rng.chance(0.5)) n.act = nb->act;
    return child;
}

// Distância de compatibilidade do NEAT (Stanley & Miikkulainen 2002, eq. 1): δ = c1·E/N + c2·D/N + c3·W̄, com
// E = genes excedentes, D = disjuntos, W̄ = diferença média de peso dos genes que casam, N = nº de genes do
// maior genoma (1 se < 20). Aqui entram também termos para a frequência e a força, genes globais do bicho.
double Genome::distance(const Genome& a, const Genome& b) {
    constexpr double c1 = 1.0, c2 = 1.0, c3 = 0.4, cFreq = 0.5, cAmp = 5.0;  // Δamp de 0,2 ≈ Δfreq de 2 Hz
    size_t i = 0, j = 0;
    int disjoint = 0, matching = 0;
    double wdiff = 0.0;
    while (i < a.conns.size() && j < b.conns.size()) {
        if (a.conns[i].innov == b.conns[j].innov) {
            wdiff += std::fabs(a.conns[i].weight - b.conns[j].weight);
            ++matching; ++i; ++j;
        } else if (a.conns[i].innov < b.conns[j].innov) { ++disjoint; ++i; }
        else { ++disjoint; ++j; }
    }
    const int excess = static_cast<int>((a.conns.size() - i) + (b.conns.size() - j));
    const size_t big = std::max(a.conns.size(), b.conns.size());
    const double N = big < 20 ? 1.0 : static_cast<double>(big);
    return c1 * excess / N + c2 * disjoint / N + c3 * (matching ? wdiff / matching : 0.0) +
           cFreq * std::fabs(a.frequency - b.frequency) +
           ((a.amplitude >= 0 && b.amplitude >= 0) ? cAmp * std::fabs(a.amplitude - b.amplitude) : 0.0);
}

// Pesos com 17 dígitos significativos: a releitura reproduz o double EXATO.
// Com 6 casas, a reavaliação de criaturas de dinâmica caótica dava outro resultado
// (ver docs/DIARIO.md, rodada A).
std::string Genome::toJson() const {
    std::string s;
    char buf[512];
    std::snprintf(buf, sizeof buf, "{\"frequency\":%.17g,\"amplitude\":%.17g,\"ampFixed\":%d,\"bilateral\":%d,\"separated\":%d,",
                  frequency, amplitude, amplitudeFixed ? 1 : 0, bilateral ? 1 : 0, separated ? 1 : 0);
    s += buf;
    if (falloff != 0.0) {  // só quando existe: sem queda o JSON é o de sempre, byte a byte
        std::snprintf(buf, sizeof buf, "\"falloff\":%.17g,", falloff);
        s += buf;
    }
    if (!fixedGrid.empty()) {  // só com --fixed-grid (corpo pronto): sem ele o JSON é o de sempre, byte a byte
        s += "\"fixedGrid\":\"" + fixedGrid + "\",";  // só os caracteres '0' a '3': não precisa de escape
    }
    s += "\"nodes\":[";
    for (size_t i = 0; i < nodes.size(); ++i) {
        std::snprintf(buf, sizeof buf, "%s[%d,%d,\"%s\",%d]", i ? "," : "", nodes[i].id, static_cast<int>(nodes[i].type),
                      activationName(nodes[i].act), static_cast<int>(nodes[i].part));
        s += buf;
    }
    s += "],\"conns\":[";
    for (size_t i = 0; i < conns.size(); ++i) {
        const ConnGene& c = conns[i];
        std::snprintf(buf, sizeof buf, "%s[%d,%d,%.17g,%d,%d]", i ? "," : "", c.in, c.out, c.weight, c.enabled ? 1 : 0, c.innov);
        s += buf;
    }
    s += "]";
    if (hasBrain()) {
        // Bloco do CÉREBRO, no FIM e só quando existe (sem cérebro o JSON é o de sempre, byte a byte). As chaves não colidem
        // com as que o leitor procura por texto ("frequency", "nodes", "conns", ...: ver fromJson, que as procura antes deste bloco).
        const BrainSpec& b = brainSpec;
        std::snprintf(buf, sizeof buf, ",\"brain\":{\"version\":2,\"visionSamples\":%d,\"visionStep\":%.17g,\"visionScale\":%.17g,\"numConv\":%d,",
                      b.visionSamples, b.visionStep, b.visionScale, b.numConv);
        s += buf;
        s += "\"convFilters\":[";
        for (int k = 0; k < b.numConv; ++k) s += (k ? "," : "") + std::to_string(b.convFilters[k]);
        s += "],\"convKernel\":[";
        for (int k = 0; k < b.numConv; ++k) s += (k ? "," : "") + std::to_string(b.convKernel[k]);
        s += "],\"convPool\":[";
        for (int k = 0; k < b.numConv; ++k) s += (k ? "," : "") + std::to_string(b.convPool[k]);
        std::snprintf(buf, sizeof buf, "],\"latent\":%d,\"columns\":%d,\"hidden\":%d,\"msgChannels\":%d,\"memory\":%d,\"period\":%d,",
                      b.latent, b.columns, b.hidden, b.msgChannels, b.memory, b.period);
        s += buf;
        std::snprintf(buf, sizeof buf, "\"touchScale\":%.17g,\"heightScale\":%.17g,\"speedScale\":%.17g,\"cmHeightScale\":%.17g,\"maskVision\":%d,\"maskSenses\":%d,\"w\":[",
                      b.touchScale, b.heightScale, b.speedScale, b.cmHeightScale, b.maskVision, b.maskSenses);
        s += buf;
        for (size_t i = 0; i < brain.size(); ++i) {
            std::snprintf(buf, sizeof buf, "%s%.17g", i ? "," : "", brain[i]);
            s += buf;
        }
        s += "]}";
    }
    s += "}";
    return s;
}

// Leitor do JSON de toJson(): procura as chaves por texto (sem biblioteca de JSON). Chaves ausentes em
// genomas antigos assumem o padrão (força −1 = a da rodada, sem simetria, sem queda, sem cérebro).
// Devolve false se o texto não tiver "frequency", "nodes" e "conns".
bool Genome::fromJson(const std::string& js, Genome& out) {
    // Leitor mínimo do formato de toJson():
    // {"frequency":F,"nodes":[[id,tipo,"ativ"],...],"conns":[[in,out,w,hab,inov],...]}
    out = Genome();
    const size_t fpos = js.find("\"frequency\":");
    const size_t npos = js.find("\"nodes\":[");
    const size_t cpos = js.find("\"conns\":[");
    if (fpos == std::string::npos || npos == std::string::npos || cpos == std::string::npos) return false;
    out.frequency = std::strtod(js.c_str() + fpos + 12, nullptr);
    if (const size_t apos = js.find("\"amplitude\":"); apos != std::string::npos && apos < npos)
        out.amplitude = std::strtod(js.c_str() + apos + 12, nullptr);  // ausente em genomas antigos: -1
    if (const size_t xpos = js.find("\"ampFixed\":"); xpos != std::string::npos && xpos < npos)
        out.amplitudeFixed = std::strtol(js.c_str() + xpos + 11, nullptr, 10) != 0;  // ausente: false
    if (const size_t bpos = js.find("\"bilateral\":"); bpos != std::string::npos && bpos < npos)
        out.bilateral = std::strtol(js.c_str() + bpos + 12, nullptr, 10) != 0;  // ausente: false
    if (const size_t opos = js.find("\"falloff\":"); opos != std::string::npos && opos < npos)
        out.falloff = std::strtod(js.c_str() + opos + 10, nullptr);  // ausente: 0
    if (const size_t gpos = js.find("\"fixedGrid\":\""); gpos != std::string::npos && gpos < npos) {
        const size_t b0 = gpos + 13, b1 = js.find('"', b0);  // ausente: corpo da CPPN
        if (b1 == std::string::npos) return false;
        out.fixedGrid = js.substr(b0, b1 - b0);
    }
    if (const size_t spos = js.find("\"separated\":"); spos != std::string::npos && spos < npos)
        out.separated = std::strtol(js.c_str() + spos + 12, nullptr, 10) != 0;  // ausente: false
    // Nós
    size_t i = npos + 9;
    while (i < js.size() && js[i] != ']') {
        if (js[i] != '[') { ++i; continue; }
        char* end = nullptr;
        const int id = static_cast<int>(std::strtol(js.c_str() + i + 1, &end, 10));
        const int type = static_cast<int>(std::strtol(end + 1, &end, 10));
        const size_t q1 = js.find('"', end - js.c_str()), q2 = js.find('"', q1 + 1);
        const std::string act = js.substr(q1 + 1, q2 - q1 - 1);
        Activation a = Activation::Identity;
        for (int k = 0; k < static_cast<int>(Activation::Count); ++k)
            if (act == activationName(static_cast<Activation>(k))) a = static_cast<Activation>(k);
        const size_t close = js.find(']', q2);
        uint8_t part = kBodyPart;  // 4º campo (parte) só existe em genomas novos
        if (const size_t comma = js.find(',', q2); comma != std::string::npos && comma < close)
            part = static_cast<uint8_t>(std::strtol(js.c_str() + comma + 1, nullptr, 10));
        out.nodes.push_back({id, static_cast<NodeType>(type), a, part});
        i = close + 1;
    }
    // Conexões
    i = cpos + 9;
    while (i < js.size() && js[i] != ']') {
        if (js[i] != '[') { ++i; continue; }
        char* end = nullptr;
        ConnGene c{};
        c.in = static_cast<int>(std::strtol(js.c_str() + i + 1, &end, 10));
        c.out = static_cast<int>(std::strtol(end + 1, &end, 10));
        c.weight = std::strtod(end + 1, &end);
        c.enabled = std::strtol(end + 1, &end, 10) != 0;
        c.innov = static_cast<int>(std::strtol(end + 1, &end, 10));
        out.conns.push_back(c);
        i = static_cast<size_t>(end - js.c_str()) + 1;
    }
    // Bloco do cérebro (opcional, depois das conexões). Versão desconhecida ou bloco malformado: RECUSA o genoma (nunca lê "cego" em silêncio).
    if (const size_t bpos = js.find("\"brain\":{"); bpos != std::string::npos && bpos > cpos) {
        const std::string blk = js.substr(bpos + 9);
        auto num = [&](const char* key, double def) {
            const size_t p = blk.find(std::string("\"") + key + "\":");
            return p == std::string::npos ? def : std::strtod(blk.c_str() + p + std::strlen(key) + 3, nullptr);
        };
        auto ints = [&](const char* key, int* dst, int n) {
            const size_t p = blk.find(std::string("\"") + key + "\":[");
            if (p == std::string::npos) return false;
            const char* q = blk.c_str() + p + std::strlen(key) + 4;
            for (int k = 0; k < n; ++k) { char* e = nullptr; dst[k] = static_cast<int>(std::strtol(q, &e, 10)); q = *e == ',' ? e + 1 : e; }
            return true;
        };
        if (num("version", -1) != 2) return false;
        BrainSpec& b = out.brainSpec;
        b.visionSamples = static_cast<int>(num("visionSamples", b.visionSamples));
        b.visionStep = num("visionStep", b.visionStep);
        b.visionScale = num("visionScale", b.visionScale);
        b.numConv = static_cast<int>(num("numConv", b.numConv));
        if (b.numConv < 1 || b.numConv > kBrainMaxConv) return false;
        if (!ints("convFilters", b.convFilters, b.numConv) || !ints("convKernel", b.convKernel, b.numConv) ||
            !ints("convPool", b.convPool, b.numConv)) return false;
        b.latent = static_cast<int>(num("latent", b.latent));
        b.columns = static_cast<int>(num("columns", b.columns));
        b.hidden = static_cast<int>(num("hidden", b.hidden));
        b.msgChannels = static_cast<int>(num("msgChannels", b.msgChannels));
        b.memory = static_cast<int>(num("memory", b.memory));
        b.period = static_cast<int>(num("period", b.period));
        b.touchScale = num("touchScale", b.touchScale);
        b.heightScale = num("heightScale", b.heightScale);
        b.speedScale = num("speedScale", b.speedScale);
        b.cmHeightScale = num("cmHeightScale", b.cmHeightScale);
        b.maskVision = static_cast<int>(num("maskVision", 0));
        b.maskSenses = static_cast<int>(num("maskSenses", 0));
        if (b.check()[0] != '\0') return false;
        const size_t wpos = blk.find("\"w\":[");
        if (wpos == std::string::npos) return false;
        const char* q = blk.c_str() + wpos + 5;
        out.brain.reserve(static_cast<size_t>(b.numGenes()));
        while (*q && *q != ']') {
            char* e = nullptr;
            out.brain.push_back(std::strtod(q, &e));
            if (e == q) return false;
            q = *e == ',' ? e + 1 : e;
        }
        if (static_cast<int>(out.brain.size()) != b.numGenes()) return false;
    }
    return out.nodes.size() >= static_cast<size_t>(kNumInputs + kNumOutputs);
}

// -----------------------------------------------------------------------------
// Rede avaliável (ordem topológica por Kahn, calculada uma vez por genoma)
// -----------------------------------------------------------------------------
CppnNetwork::CppnNetwork(const Genome& g) {
    std::map<int, int> slotOf;
    for (const NodeGene& n : g.nodes) slotOf[n.id] = numSlots_++;
    std::vector<int> indegree(numSlots_, 0);
    std::vector<std::vector<std::pair<int, double>>> in(numSlots_);  // entradas de cada nó
    std::vector<std::vector<int>> outs(numSlots_);
    for (const ConnGene& c : g.conns) {
        if (!c.enabled) continue;
        const int a = slotOf[c.in], b = slotOf[c.out];
        in[b].push_back({a, c.weight});
        outs[a].push_back(b);
        ++indegree[b];
    }
    // Kahn com fila em ordem crescente de slot: ordem determinística.
    std::vector<int> ready;
    for (int s = 0; s < numSlots_; ++s)
        if (indegree[s] == 0) ready.push_back(s);
    std::vector<int> topo;
    while (!ready.empty()) {
        std::sort(ready.begin(), ready.end(), std::greater<int>());
        const int s = ready.back();
        ready.pop_back();
        topo.push_back(s);
        for (int t : outs[s])
            if (--indegree[t] == 0) ready.push_back(t);
    }
    for (int s : topo) {
        const NodeGene& n = g.nodes[s];
        if (n.type == NodeType::Input) continue;  // entradas são escritas diretamente
        Step st{s, n.act, static_cast<int>(incoming_.size()), 0};
        for (auto [src, w] : in[s]) incoming_.push_back({src, w});
        st.end = static_cast<int>(incoming_.size());
        order_.push_back(st);
    }
    for (int o = 0; o < kNumOutputs; ++o) outputSlots_.push_back(slotOf[kFirstOutput + o]);
    value_.assign(numSlots_, 0.0);
}

// Propaga as 5 entradas pela rede, na ordem topológica fixa calculada no construtor (Kahn com fila em
// ordem de slot), e devolve as 5 saídas. A soma de cada nó segue a ordem fixa das ligações de entrada.
// Esta ordem de soma é parte do determinismo bit a bit nativo × WASM.
void CppnNetwork::eval(const double* in, double* out) const {
    for (int i = 0; i < kNumInputs; ++i) value_[i] = in[i];  // entradas ocupam os slots 0..4 (ids 0..4)
    for (const Step& st : order_) {
        double sum = 0.0;
        for (int k = st.begin; k < st.end; ++k) sum += value_[incoming_[k].src] * incoming_[k].w;
        value_[st.slot] = activate(st.act, sum);
    }
    for (int o = 0; o < kNumOutputs; ++o) out[o] = value_[outputSlots_[o]];
}

// -----------------------------------------------------------------------------
// Do genoma ao corpo
// -----------------------------------------------------------------------------
namespace {
/// Corpo PRONTO (`Genome::fixedGrid`): os materiais vêm da grade gravada no genoma; só a FASE de cada músculo vem da CPPN (a saída
/// de ritmo), avaliada no centro da célula com as mesmas entradas e a mesma conta de uma CPPN comum (π·tanh(saída)). Não há maior
/// componente, nem queda ao chão, nem piso de tamanho: a grade é dada e já está apoiada (y = 0). N sai do tamanho da cadeia (N³), não
/// do BodySpec, para que as ferramentas que passam outro `resolution` desenhem o mesmo bicho. Cadeia malformada: grade vazia
/// (corpo inviável, o que a sanidade e o log mostram), nunca um corpo diferente em silêncio.
VoxelGrid expressFixedGrid(const Genome& g) {
    const std::string& s = g.fixedGrid;
    int N = 0;
    while (static_cast<size_t>(N + 1) * (N + 1) * (N + 1) <= s.size()) ++N;
    if (N < 1 || static_cast<size_t>(N) * N * N != s.size()) return VoxelGrid();
    for (char ch : s)
        if (ch < '0' || ch > '3') return VoxelGrid();
    VoxelGrid grid(N, N, N);
    CppnNetwork net(g);
    double in[kNumInputs], out[kNumOutputs];
    for (int z = 0; z < N; ++z)
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x) {
                const Material m = static_cast<Material>(s[static_cast<size_t>(grid.index(x, y, z))] - '0');
                if (m == Material::Empty) continue;
                double phase = 0.0;
                if (m == Material::Muscle) {
                    in[0] = 2.0 * (x + 0.5) / N - 1.0;
                    in[1] = 2.0 * (y + 0.5) / N - 1.0;
                    in[2] = 2.0 * (z + 0.5) / N - 1.0;
                    in[3] = std::sqrt(in[0] * in[0] + in[1] * in[1] + in[2] * in[2]) / std::sqrt(3.0);
                    in[4] = 1.0;
                    net.eval(in, out);
                    phase = det::PI * det::tanh(out[4]);
                }
                grid.set(x, y, z, m, phase);
            }
    return grid;
}
}  // namespace

// Do genoma ao corpo (PROJETO_TECNICO §6.1): avalia a CPPN no centro de cada célula (x, y, z em [−1, 1],
// d = distância ao centro e bias). Presença: saída 0 − queda·d² > 0. Material: o maior entre as saídas 1 (mole),
// 2 (osso) e 3 (músculo). Fase do músculo: π·tanh(saída 4). Com `bilateral`, o corpo vem da CPPN em |x| (a fase não).
// Pós-processamento: maior componente conexa, apoio no chão e piso de tamanho (corpo menor que o piso = vazio).
// A ordem de varredura (z, y, x) é fixa.
VoxelGrid expressBody(const Genome& g, const BodySpec& spec) {
    if (!g.fixedGrid.empty()) return expressFixedGrid(g);  // corpo pronto (--fixed-grid); sem ele, o caminho de sempre
    // Queda radial efetiva: a do GENOMA, se ele a traz (gravada pela rodada; ver Genome::falloff), senão a do
    // BodySpec (genomas antigos e ferramentas que a recebem por argumento). Com 0 nos dois: sem queda.
    const double falloff = g.falloff != 0.0 ? g.falloff : spec.centerFalloff;
    const int N = spec.resolution;
    VoxelGrid grid(N, N, N);
    CppnNetwork net(g);
    double in[kNumInputs], out[kNumOutputs];
    for (int z = 0; z < N; ++z)
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x) {
                // Coordenadas do centro da célula normalizadas para [-1, 1].
                in[0] = 2.0 * (x + 0.5) / N - 1.0;
                in[1] = 2.0 * (y + 0.5) / N - 1.0;
                in[2] = 2.0 * (z + 0.5) / N - 1.0;
                in[3] = std::sqrt(in[0] * in[0] + in[1] * in[1] + in[2] * in[2]) / std::sqrt(3.0);
                in[4] = 1.0;
                net.eval(in, out);
                if (g.bilateral && in[0] < 0.0) {
                    // Corpo simétrico: as saídas do CORPO (presença e materiais) vêm da
                    // CPPN avaliada no ponto espelhado (|x|); a FASE (out[4], parte do
                    // ritmo) fica a da avaliação com x de verdade. Com N par, as células
                    // x e N−1−x têm coordenadas exatamente opostas, então o espelho é exato.
                    // (d não muda com o sinal de x.)
                    const double phaseOut = out[4];
                    in[0] = -in[0];
                    net.eval(in, out);
                    in[0] = -in[0];
                    out[4] = phaseOut;
                }
                if (!(out[0] - falloff * in[3] * in[3] > 0.0)) continue;  // presença (NaN também cai aqui)
                Material m = Material::Soft;
                if (out[2] > out[1] && out[2] >= out[3]) m = Material::Rigid;
                else if (out[3] > out[1] && out[3] > out[2]) m = Material::Muscle;
                grid.set(x, y, z, m, det::PI * det::tanh(out[4]));
            }
    grid.keepLargestComponent();
    grid.dropToFloor();
    // Piso de tamanho: o maior entre o mínimo absoluto e a fração da grade.
    const int floorFill = static_cast<int>(std::ceil(spec.minFill * N * N * N));
    if (grid.countFilled() < std::max(spec.minVoxels, floorFill)) return VoxelGrid(N, N, N);  // inviável: vazio
    return grid;
}

bool viableBody(const VoxelGrid& body) { return body.countFilled() > 0 && body.count(Material::Muscle) > 0; }

Genome varyGenome(const Genome& base, const BodySpec& spec, Rng& rng, InnovationTracker& tracker,
                  const MutationRates& rates, double scale, int* tries) {
    if (rates.style == MutationStyle::Classic) {
        Genome g = base;
        g.mutate(rng, tracker, rates, scale);
        if (tries) *tries = 1;
        return g;
    }
    // Estilo Small (evosoro/tools/mutation.py, create_new_children_through_mutation):
    // tenta até o filho ser viável E diferente da base. A mutação variável (operador
    // da disciplina) aumenta o número de mutações seguidas por filho.
    const int nOps = std::max(1, std::min(4, static_cast<int>(scale + 0.5)));
    const VoxelGrid baseBody = expressBody(base, spec);
    Genome cand = base;
    int t = 0;
    while (t < rates.maxTries) {
        ++t;
        cand = base;
        for (int k = 0; k < nOps; ++k) cand.mutateOne(rng, tracker, rates);
        const VoxelGrid body = expressBody(cand, spec);
        if (!viableBody(body)) continue;
        const bool globalsChanged = cand.frequency != base.frequency || cand.amplitude != base.amplitude;
        if (globalsChanged || !body.sameAs(baseBody)) break;
    }
    // Se esgotar as tentativas (raro), devolve a última; a avaliação a tratará
    // normalmente (no evosoro, o filho seguiria sem mudança).
    if (tries) *tries = t;
    return cand;
}

Genome randomViableGenome(Rng& rng, InnovationTracker& tracker, int extraNodesMax, bool evolveAmplitude,
                          const BodySpec& spec, bool separated) {
    Genome g;
    for (int t = 0; t < 1000; ++t) {
        g = Genome::random(rng, tracker, static_cast<int>(rng.below(static_cast<uint32_t>(extraNodesMax + 1))),
                           evolveAmplitude, separated);
        if (viableBody(expressBody(g, spec))) break;
    }
    return g;
}

// -----------------------------------------------------------------------------
// Variação separada (passo 5): corpo OU ritmo, nunca os dois (Cheney et al. 2018)
// -----------------------------------------------------------------------------
namespace {
/// true se os dois corpos têm o MESMO material em todo voxel (ignora as fases).
bool sameMaterials(const VoxelGrid& a, const VoxelGrid& b) {
    if (a.size() != b.size()) return false;
    for (int i = 0; i < a.size(); ++i)
        if (a.materialAt(i) != b.materialAt(i)) return false;
    return true;
}
}  // namespace

Genome varyGenomeSeparated(const Genome& base, const BodySpec& spec, Rng& rng, InnovationTracker& tracker,
                           const MutationRates& rates, double scale, bool* bodyChanged, int* tries,
                           double* occupancyChanged) {
    // UM número decide a parte: corpo se u < bodyShare (com o padrão 0,5, exatamente o `chance(0.5)` de sempre);
    // cérebro (só se o genoma tem) se u >= 1 − brainShare; senão, ritmo. O sorteio gasta o mesmo número com ou sem cérebro.
    const double u = rng.uniform();
    const bool body = u < rates.bodyShare;
    const int nOps = std::max(1, std::min(4, static_cast<int>(scale + 0.5)));  // mutação variável
    if (!body && base.hasBrain() && u >= 1.0 - rates.brainShare) {
        // Mutação de CÉREBRO: o corpo e o ritmo não mudam (não há o que conferir de viabilidade) e a idade não zera.
        Genome cand = base;
        for (int k = 0; k < nOps; ++k) brainMutate(cand.brainSpec, cand.brain, rng);
        if (bodyChanged) *bodyChanged = false;
        if (tries) *tries = 1;
        if (occupancyChanged) *occupancyChanged = 0.0;
        return cand;
    }
    const int part = body ? kBodyPart : kRhythmPart;
    const VoxelGrid baseBody = expressBody(base, spec);
    Genome cand = base;
    int t = 0;
    double occupancy = 0.0;  // fração de ocupação mudada do candidato mais recente (só medição)
    while (t < rates.maxTries) {
        ++t;
        cand = base;
        for (int k = 0; k < nOps; ++k) cand.mutateOne(rng, tracker, rates, part);
        const VoxelGrid b = expressBody(cand, spec);
        occupancy = VoxelGrid::occupancyChangedFraction(baseBody, b);
        if (!viableBody(b)) continue;
        if (body) {
            if (!sameMaterials(b, baseBody)) break;  // o corpo mudou de verdade
        } else {
            const bool globals = cand.frequency != base.frequency || cand.amplitude != base.amplitude;
            if (globals || !b.sameAs(baseBody)) break;  // o ritmo mudou (fase de algum músculo ou genes globais)
        }
    }
    if (bodyChanged) *bodyChanged = body;
    if (tries) *tries = t;
    if (occupancyChanged) *occupancyChanged = occupancy;
    return cand;
}

}  // namespace genese
