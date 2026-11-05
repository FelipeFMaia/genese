// =============================================================================
// cppn.cpp — Implementação do genoma CPPN-NEAT (ver cppn.hpp)
// =============================================================================
#include "cppn.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "../math/detmath.hpp"

namespace genese {

namespace {
// Ids fixos: entradas 0..4 (x, y, z, d, bias), saídas 5..9.
constexpr int kFirstOutput = kNumInputs;
constexpr int kFirstHidden = kNumInputs + kNumOutputs;
constexpr double kMaxWeight = 6.0;
constexpr double kMinFreq = 0.5, kMaxFreq = 4.0;
constexpr double kMinAmp = 0.05, kMaxAmp = 0.25;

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

int InnovationTracker::connInnov(int in, int out) {
    auto it = conn_.find({in, out});
    if (it != conn_.end()) return it->second;
    const int id = nextInnov_++;
    conn_[{in, out}] = id;
    return id;
}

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

bool Genome::hasConn(int in, int out) const {
    for (const ConnGene& c : conns)
        if (c.in == in && c.out == out) return true;
    return false;
}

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

bool Genome::addConnection(int in, int out, double weight, InnovationTracker& tracker) {
    const NodeGene* a = node(in);
    const NodeGene* b = node(out);
    if (!a || !b || in == out) return false;
    if (b->type == NodeType::Input || a->type == NodeType::Output) return false;  // fluxo: entrada → oculto → saída
    if (hasConn(in, out) || reaches(out, in)) return false;                       // duplicada ou criaria ciclo
    ConnGene c{in, out, clampW(weight), true, tracker.connInnov(in, out)};
    conns.insert(std::upper_bound(conns.begin(), conns.end(), c.innov,
                                  [](int v, const ConnGene& x) { return v < x.innov; }),
                 c);
    return true;
}

int Genome::hiddenCount() const {
    return static_cast<int>(std::count_if(nodes.begin(), nodes.end(), [](const NodeGene& n) { return n.type == NodeType::Hidden; }));
}

int Genome::enabledConnCount() const {
    return static_cast<int>(std::count_if(conns.begin(), conns.end(), [](const ConnGene& c) { return c.enabled; }));
}

// -----------------------------------------------------------------------------
// Criação e mutação
// -----------------------------------------------------------------------------
Genome Genome::random(Rng& rng, InnovationTracker& tracker, int extraNodes, bool evolveAmplitude) {
    Genome g;
    for (int i = 0; i < kNumInputs; ++i) g.nodes.push_back({i, NodeType::Input, Activation::Identity});
    for (int o = 0; o < kNumOutputs; ++o) g.nodes.push_back({kFirstOutput + o, NodeType::Output, Activation::Identity});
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

void Genome::mutate(Rng& rng, InnovationTracker& tracker, const MutationRates& r, double scale) {
    auto p = [&](double base) { return std::min(1.0, base * scale); };

    // (1) Pesos: perturbação gaussiana pequena ou, raramente, um peso novo.
    if (rng.chance(p(r.weightPerturb)))
        for (ConnGene& c : conns)
            c.weight = clampW(rng.chance(r.weightReset) ? rng.normal(0.0, 1.5) : c.weight + rng.normal(0.0, r.weightSigma * scale));

    // (2) Nova conexão entre dois nós ainda não ligados (até 20 tentativas).
    if (rng.chance(p(r.addConn)))
        for (int attempt = 0; attempt < 20; ++attempt) {
            const NodeGene& a = nodes[rng.below(static_cast<uint32_t>(nodes.size()))];
            const NodeGene& b = nodes[rng.below(static_cast<uint32_t>(nodes.size()))];
            if (addConnection(a.id, b.id, rng.normal(0.0, 1.5), tracker)) break;
        }

    // (3) Novo nó: divide uma conexão habilitada A→B em A→N→B (peso 1 na entrada,
    //     peso antigo na saída, então o comportamento muda pouco de início).
    if (rng.chance(p(r.addNode))) {
        std::vector<int> enabled;
        for (size_t i = 0; i < conns.size(); ++i)
            if (conns[i].enabled) enabled.push_back(static_cast<int>(i));
        if (!enabled.empty()) {
            ConnGene old = conns[enabled[rng.below(static_cast<uint32_t>(enabled.size()))]];
            const int nid = tracker.splitNode(old.innov);
            if (!node(nid)) {
                for (ConnGene& c : conns)
                    if (c.innov == old.innov) c.enabled = false;
                NodeGene n{nid, NodeType::Hidden, randomHiddenAct(rng)};
                nodes.insert(std::upper_bound(nodes.begin(), nodes.end(), nid,
                                              [](int v, const NodeGene& x) { return v < x.id; }),
                             n);
                addConnection(old.in, nid, 1.0, tracker);
                addConnection(nid, old.out, old.weight, tracker);
            }
        }
    }

    // (4) Troca a função de ativação de um nó oculto.
    if (rng.chance(p(r.changeAct))) {
        std::vector<NodeGene*> hidden;
        for (NodeGene& n : nodes)
            if (n.type == NodeType::Hidden) hidden.push_back(&n);
        if (!hidden.empty()) hidden[rng.below(static_cast<uint32_t>(hidden.size()))]->act = randomHiddenAct(rng);
    }

    // (5) Liga/desliga uma conexão.
    if (rng.chance(p(r.toggleEnable)) && !conns.empty()) {
        ConnGene& c = conns[rng.below(static_cast<uint32_t>(conns.size()))];
        c.enabled = !c.enabled;
    }

    // (6) Frequência do ritmo muscular.
    if (rng.chance(p(r.freqPerturb)))
        frequency = std::max(kMinFreq, std::min(kMaxFreq, frequency + rng.normal(0.0, r.freqSigma)));

    // (7) Força do músculo (só se este genoma a evolui).
    if (amplitude >= 0.0 && rng.chance(p(r.freqPerturb)))
        amplitude = std::max(kMinAmp, std::min(kMaxAmp, amplitude + rng.normal(0.0, r.ampSigma)));
}

// -----------------------------------------------------------------------------
// Cruzamento NEAT
// -----------------------------------------------------------------------------
Genome Genome::crossover(const Genome& a, const Genome& b, Rng& rng) {
    Genome child;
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
    char buf[160];
    std::snprintf(buf, sizeof buf, "{\"frequency\":%.17g,\"amplitude\":%.17g,\"nodes\":[", frequency, amplitude);
    s += buf;
    for (size_t i = 0; i < nodes.size(); ++i) {
        std::snprintf(buf, sizeof buf, "%s[%d,%d,\"%s\"]", i ? "," : "", nodes[i].id, static_cast<int>(nodes[i].type),
                      activationName(nodes[i].act));
        s += buf;
    }
    s += "],\"conns\":[";
    for (size_t i = 0; i < conns.size(); ++i) {
        const ConnGene& c = conns[i];
        std::snprintf(buf, sizeof buf, "%s[%d,%d,%.17g,%d,%d]", i ? "," : "", c.in, c.out, c.weight, c.enabled ? 1 : 0, c.innov);
        s += buf;
    }
    s += "]}";
    return s;
}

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
        out.nodes.push_back({id, static_cast<NodeType>(type), a});
        i = js.find(']', q2) + 1;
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
VoxelGrid expressBody(const Genome& g, const BodySpec& spec) {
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
                if (!(out[0] - spec.centerFalloff * in[3] * in[3] > 0.0)) continue;  // presença (NaN também cai aqui)
                Material m = Material::Soft;
                if (out[2] > out[1] && out[2] >= out[3]) m = Material::Rigid;
                else if (out[3] > out[1] && out[3] > out[2]) m = Material::Muscle;
                grid.set(x, y, z, m, det::PI * det::tanh(out[4]));
            }
    grid.keepLargestComponent();
    grid.dropToFloor();
    if (grid.countFilled() < spec.minVoxels) return VoxelGrid(N, N, N);  // corpo inviável: vazio
    return grid;
}

}  // namespace genese
