// =============================================================================
// genese-evolve — Roda uma evolução (AG NEAT + operadores) e grava os resultados
// -----------------------------------------------------------------------------
// Uso (todos opcionais):
//   genese-evolve --name run1 --grid 6 --pop 120 --gens 60 --seed 1
//                 --world plains --duration 6 --threads 4
//                 [--no-varmut] [--no-synth] [--no-randpred] [--no-genocide]
//                 [--mutation small|classic] [--min-fill 0.25] [--snapshot-every N] [--muscle-amp 0.20] [--falloff 0] [--bilateral]
//                 [--size-cost C]   (nota = distância × (1 − C·voxels/grade); Cheney 2013 usa C = 1)
//                 [--material-cost M,S,R]  (custo por voxel de músculo, mole e osso; ex.: 1,0.35,0.2)
//                 [--selection neat|afpo] [--no-protection]  (passo 5: AFPO + proteção do estreante)
//                 [--runs runs] [--viewer web/viewer/data] [--no-replays]
//
// Opções do AFPO para o experimento E2-AFPO (docs/AUDITORIA_CONSENSO_2026-11-12.md, §2 e §4).
// Sem nenhuma delas, o comportamento é IDÊNTICO ao das rodadas antigas (mesma semente = mesmos
// log.csv, best.jsonl e population.jsonl, fora as colunas/chaves novas, só acrescentadas):
//                 [--robust-record K]   recorde só aceito após reavaliar NA CPU K vezes (a exata + K−1
//                                       com o corpo deslocado ~1 mm); vale a média. 0 = desligado (padrão)
//                 [--robust-threads N]  threads da reavaliação (0 = as de --threads)
//                 [--synth-mode post|pareto]   síntese: troca o pior DEPOIS do Pareto (padrão) ou entra como
//                                       candidata do Pareto
//                 [--synth-age median|oldest]  idade da síntese no modo pareto (padrão median)
//                 [--genocide-patience N]      gerações sem recorde antes do genocídio (padrão 20)
//                 [--protect-threshold T]      a idade só zera numa mutação de corpo se a fração de células
//                                       cuja OCUPAÇÃO mudou for > T (padrão 0 = sempre zera)
//                 [--afpo-newgen]       chama InnovationTracker::newGeneration() a cada geração (padrão: não)
//                 [--reeval-survivors]  CORREÇÃO DO "SORTUDO NUNCA REAVALIADO" (docs/RELATORIO_E2_2026-11-20.md): a cada geração
//                                       cada pai válido é simulado DE NOVO (na GPU, no mesmo lote dos filhos) com a frequência
//                                       × (1 + d), |d| em [1e-9, 1e-8], sorteado por um PCG32 dedicado (semente da rodada, id do
//                                       indivíduo, nº da reavaliação); a nota de seleção vira a MÉDIA acumulada. As reavaliações
//                                       entram na coluna `evaluations` (orçamento) e são contadas à parte em `reevaluations`.
//                                       Custa ~2x a GPU por geração. Padrão desligado (= como sempre). Só AFPO
//                 [--reeval-max N]      teto de avaliações por indivíduo (a 1ª + reavaliações); 0 = sem teto (padrão)
//                 [--robust-perturb translate|freq]  como a auditoria do recorde (--robust-record) perturba as notas k >= 1:
//                                       translação de ~1 mm (padrão, só muda o arredondamento) ou frequência × (1 + d), |d| em
//                                       [1e-9, 1e-8] (perturba a dinâmica de verdade, como a S2-f)
//                 [--gpu-replicas R]    (só com --gpu) cada indivíduo é simulado R vezes na GPU (a exata + R−1 com a frequência
//                                       do ritmo perturbada em ~1e-8) e a nota é a MÉDIA: contra os "campeões-fantasma"
//                                       (sorteio feliz do float). R vezes mais GPU. Padrão 1 = como sempre
//                 [--gpu-replica-delta D]  tamanho relativo da perturbação (padrão 1e-8)
//                 [--save-pop-at G1,G2,...]  grava a população inteira nessas gerações (population_gNNN.jsonl)
//                 [--speed-rule legacy|v2]  detector de velocidade da avaliação: legacy (padrão; um ponto acima de 25 m/s invalida) ou
//                                       v2 (25 m/s vira só a métrica `spikeFrames`; invalida NaN, voxel invertido, ponto acima de 60 m/s e
//                                       centro de massa com mais de 5 m/s em janelas de 0,5 s; ver SimParams::speedRule). Vai no config.txt
//                 [--track-per-gen 1]   TERRENO CEGO (docs/PLANO_TERRENO_2026-11-22.md, etapa 3): a cada geração sorteia-se UMA pista de
//                                       obstáculos (semente derivada da semente da rodada), comum a todos os simulados na geração (filhos,
//                                       imigrantes, síntese e os pais, reavaliados na pista nova com a frequência exata). Nota = média
//                                       acumulada nas pistas vistas; liga --reeval-survivors; o recorde vem de 3 pistas fixas de validação
//                                       (--robust-record fica desligado). A nota de seleção é a média dos PERCENTIS da nota em cada pista (E3-1: `best`, `mean` e `median` do log.csv
//                                       são percentis em (0, 1); a nota bruta em metros está em `best_raw_mean`). Só AFPO, só K = 1. 0 = desligado (padrão = como sempre)
//                 [--track-spec default|calibrated|flat]  parâmetros do gerador de pistas: o TrackSpec() padrão (pista antiga), o calibrado
//                                       (calibratedTrackSpec(), DIARIO 23/11) ou `flat` = pistas PLANAS (braço de controle TR0: mesma máquina, sem
//                                       obstáculos). Padrão: default
//                 [--track-mirror 0|1]  PISTA ESPELHADA (padrão 1 com --track-per-gen, TR e TR0): H(x) = H(−x), os mesmos obstáculos dos dois lados da
//                                       largada, nota = |dx| (o sentido da marcha deixa de decidir a nota; docs/AUDITORIA_TERRENO_2_2026-11-25.md §3.2).
//                                       Vai no config.txt (`trackMirror`); 0 = a pista só para +x (o piloto TR_piloto_s12)
//                 [--wall-friction-scale F]  fator sobre μs e μk só no contato de LADO com o terreno (padrão 1,0 = como sempre; checagem de robustez S7)
//                 [--no-track-normalize]  nota = média das notas brutas em vez da média dos PERCENTIS por geração (E3-1; só para comparação)
//                 [--track-set campo=valor,...]  sobrescreve campos do TrackSpec (length, startFlat, stepMin, stepMax, fenceMin, fenceMax,
//                                       holeMin, holeMax, bumpMin, bumpMax, easy, ...); todos vão no config.txt
//                 [--track-validation N]  nº de pistas de validação do recorde (padrão 3)
//
// CÉREBRO (controle de nível 2; docs/PLANO_SENTIDOS_2026-11-27.md). Sem nenhuma destas opções a rodada é a de sempre, bit a bit
// (mesmo log.csv, linhagem e populações; config.txt sem linhas novas). Só AFPO.
//                 [--brain completa|media]   todo indivíduo novo ganha um cérebro MUDO (camada de saída em zero) com este formato
//                                       (completa = 3.169 genes; media = 1.213, só para o piloto). A mutação sorteia, com UM número
//                                       u: corpo (u < 0,5), cérebro (u ≥ 1 − brain-share) ou ritmo (o resto)
//                 [--brain-share P]     fração das mutações que vão para o cérebro (padrão 0,25; 0 = cérebro mudo para sempre, o portão 2;
//                                       com --fixed-body e cérebro, padrão 0,5)
//                 [--brain-mask vision|senses]   ablação (plano §5.5): vision = os 12 números da visão entram zerados; senses = só
//                                       relógio, identidade, mensagens e memória (tato, estiramento, velocidade, altura, equilíbrio, rumo
//                                       e visão zerados)
//                 [--fixed-body genoma.json]   CORPO FIXO (plano §5.3): a população inicial são cópias deste genoma (arquivo com o JSON do
//                                       genoma, ou uma linha .jsonl com "genome":), a mutação nunca toca no corpo, e não há imigrantes
//                                       nem genocídio. A síntese continua ligada. Sem --brain, só o ritmo evolui (braço CF-cego)
//                 [--fixed-grid nome|arquivo]  CORPO FIXO DE GRADE (DIARIO 02/12, "Natureza"): o corpo é uma GRADE de voxels pronta (um corpo embutido,
//                                       `quadrupede10`, `lagarta10` ou `hexapode10`, ou um arquivo de texto no formato de core/body/natureza.hpp), com o
//                                       material de cada voxel, colocada no cubo --grid (centrada, no chão) e gravada NO GENOMA (`fixedGrid`). Só a FASE dos
//                                       músculos evolui (parte de ritmo da CPPN), mais o cérebro com --brain. Liga o mesmo modo do --fixed-body (sem mutação de
//                                       corpo, sem imigrantes nem genocídio). Sem --fixed-body, o genoma inicial (a CPPN do ritmo) é sorteado da --seed; com
//                                       --fixed-body, é o do arquivo. Sem a opção nada muda, bit a bit
//
// EVOLUÇÃO INCREMENTAL (docs/PLANO_INCREMENTAL_2026-11-29.md; etapas que começam da população final da anterior). Sem nenhuma destas
// opções a rodada é a de sempre, bit a bit (mesmos arquivos; o config.txt não ganha linhas). Só AFPO. Detalhes em core/evo/stage.hpp.
//                 [--init-pop arquivo.jsonl]   a população da geração 0 é a do arquivo (population_gNNN.jsonl ou population.jsonl de outra rodada,
//                                       com exatamente --pop linhas): genoma exato e id do arquivo, idade 0, origem "herdado", todos REAVALIADOS na
//                                       pista da geração 0 (nota e acumulados zerados). Corpo inviável (0 voxels ou sem músculo) vira cópia do vivo de
//                                       maior rawMean (id novo, origem "cópia (etapa)"; initPopReplaced no config.txt). O md5 do arquivo vai no config.txt.
//                                       Arquivo vindo de rodada em pista exige --track-per-gen. CÉREBRO na troca de etapa (com --brain [--brain-mask]): sem cérebro
//                                       na origem → cérebro MUDO; com cérebro → só se pode LIBERAR sentidos (mask senses → vision → nenhuma); as colunas das
//                                       entradas liberadas ficam em ZERO e a visão liberada é reinicializada (brainRelease). Antes da geração 0 a
//                                       IDENTIDADE é conferida (cada indivíduo simulado antes e depois da transição, mesma pista e mesmo avaliador:
//                                       nota e validade iguais bit a bit, ou a rodada aborta): config.txt `identidadeEtapa=OK n=25`, `brainRelease=senses->vision`
//                 [--track-seed S] [--track-gen-offset G0]   (com --track-per-gen) a pista da geração g é trackSeedForGeneration(S, G0 + g) em vez de
//                                       trackSeedForGeneration(semente da rodada, g): as rodadas que estão no mesmo "instante" G0 + g veem a MESMA pista
//                                       (a cadeia I3 e o controle C3; o braço F e a cadeia). Vai no config.txt (trackSeed, trackGenOffset). Padrão: desligado
//                 [--freeze-body]      (exige --init-pop) CORPO TRAVADO POR INDIVÍDUO: sem mutação de corpo, sem imigrantes, sem genocídio; com cérebro,
//                                       50% das mutações no cérebro e 50% no ritmo. TRAVA: o filho tem a grade de materiais do pai e a síntese uma grade da
//                                       geração 0; senão a rodada aborta. É o --fixed-body para VÁRIOS corpos
//                 [--synth-group 0|1]  síntese por GRUPO de corpos idênticos (padrão 1 com --freeze-body): o consenso só usa o maior grupo de corpos
//                                       iguais, para não desenhar um corpo novo. 0 só com --no-synth
//
// CHECKPOINT E RETOMADA EXATA (estender uma etapa de 300 para 400 gerações; sem as opções nada muda):
//                 [--save-state-at G1,G2,...]   grava runs/<name>/state_gNNN.ckpt ao fim dessas gerações: o estado COMPLETO (gerador aleatório, rastreador de
//                                       inovações, população com todos os campos exatos, recorde, contadores), para a rodada poder CONTINUAR bit a bit
//                 [--resume runs/<origem>/state_gNNN.ckpt]   continua a rodada de origem a partir do checkpoint, com os MESMOS argumentos da original (menos
//                                       --name, --gens e --save-pop-at; o config.txt novo é conferido contra o da origem e qualquer diferença recusa a retomada,
//                                       salvo `exeMd5`, que tem de ser igual). A pasta nova (--name) recebe uma CÓPIA dos arquivos da origem (log.csv, lineage.csv,
//                                       audit.csv, best.jsonl, populações, config.txt) e a rodada acrescenta as gerações novas: a origem fica intacta. As pistas
//                                       por geração, as idades e a linhagem continuam como numa rodada direta com o --gens maior (portão: experiments/portao_retomada.sh)
//
// Saídas:
//   runs/<name>/log.csv      uma linha por geração (para os gráficos)
//   runs/<name>/best.jsonl   melhor genoma de cada geração (JSON por linha)
//   runs/<name>/lineage.csv  AFPO: uma linha por indivíduo vivo por geração (id, pai, origem, idade, nota,
//                            hash da silhueta e do corpo): base para contar inovações de forma
//   runs/<name>/audit.csv    AFPO com --robust-record: cada candidato a recorde e as K notas da CPU
//   runs/<name>/population_gNNN.jsonl   AFPO com --save-pop-at: população inteira da geração NNN
//   runs/<name>/config.txt   parâmetros usados (reprodutibilidade) e PROVENIÊNCIA: gitDescribe (hash do commit, com
//                            "-dirty" se havia mudança local), gitDiffMd5 (md5 de `git diff HEAD`), gitUntracked (nº de
//                            arquivos novos fora do git) e exeMd5 (md5 do próprio executável, lido de /proc/self/exe)
//   <viewer>/<name>_gNNN.json   replays de 10 s dos marcos da linhagem (0, 25, 50, 75%,
//                               última e, com --snapshot-every N, a cada N gerações)
// =============================================================================
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <string>

#include "body/natureza.hpp"
#include "evo/neat.hpp"
#include "evo/stage.hpp"
#include "io/md5.hpp"
#include "io/replay_writer.hpp"

// Proveniência (G4): gitinfo.h é gerado pelo CMake a cada build (cmake/gitinfo.cmake). Sem ele (build
// fora do CMake), os campos do config.txt ficam "unknown".
#if __has_include("gitinfo.h")
#include "gitinfo.h"
#endif
#ifndef GENESE_GIT_DESCRIBE
#define GENESE_GIT_DESCRIBE "unknown"
#define GENESE_GIT_DIFF_MD5 "unknown"
#define GENESE_GIT_UNTRACKED -1
#endif

#ifdef GENESE_WITH_GPU
#include "gpu_eval.hpp"
#endif

using namespace genese;

/// Simula o genoma por 10 s com gravação e escreve o replay para o visualizador (com o cérebro, se o genoma o tiver). O subtítulo vem de `subtitleOf`, que
/// recebe o resultado DESTA gravação (E3-6: o número do subtítulo é o do vídeo, e não o da avaliação de nascimento,
/// que num terreno por geração é em outra pista).
static void writeGenomeReplay(const Individual& ind, const EvoConfig& cfg, const WorldParams& world, const std::string& dir,
                              const std::string& name, const std::string& title,
                              const std::function<std::string(const EvalResult&)>& subtitleOf) {
    const VoxelGrid grid = expressBody(ind.genome, cfg.body);
    if (grid.countFilled() == 0) return;
    Creature cr = makeCreature(ind.genome, grid, cfg.sim);
    SoftBody& body = *cr.body;
    Recorder rec;
    const EvalResult r = evaluateCreature(cr, cfg.sim, world, 10.0, &rec);
    writeReplayJson(dir + "/" + name + ".json", ReplayMeta{name, title, subtitleOf(r), ind.genome.toJson()}, world,
                    cfg.sim, body, rec, r);
}

/// RETOMADA (--resume): confere que a linha de comando é a da rodada de origem, copia os arquivos dela para a pasta nova e prepara o config.txt novo.
/// `cfgText` = o config.txt que ESTA invocação gravaria. Recusa (false + err) se: o checkpoint é ilegível; a pasta nova já tem rodada; algum parâmetro
/// diferente dos da origem (fora name, gens, savePopAt, saveStateAt, a proveniência do git e identidadeEtapa); o executável (exeMd5) difere; o log.csv da origem
/// não termina na geração do checkpoint; ou --gens não passa da geração do checkpoint.
static bool prepareResume(const std::string& ckpt, const std::string& outDir, const std::string& name, const std::string& cfgText, int gens,
                          const std::string& savePopAtText, int* ckptGen, std::string* err) {
    namespace fs = std::filesystem;
    auto fail = [&](const std::string& m) { if (err) *err = m; return false; };
    std::ifstream in(ckpt);
    std::string l1, l2;
    if (!in || !std::getline(in, l1) || l1 != "GENESE_CKPT 1" || !std::getline(in, l2) || std::sscanf(l2.c_str(), "generation %d", ckptGen) != 1)
        return fail(ckpt + " não é um checkpoint legível");
    const fs::path srcDir = fs::path(ckpt).parent_path();
    if (fs::exists(outDir + "/log.csv")) return fail("a pasta " + outDir + " já tem uma rodada (log.csv); use outro --name");
    if (fs::weakly_canonical(srcDir) == fs::weakly_canonical(outDir)) return fail("--name igual ao da origem: a origem seria sobrescrita; use outro --name");
    if (gens <= *ckptGen + 1) return fail("--gens (" + std::to_string(gens) + ") não passa da geração do checkpoint (" + std::to_string(*ckptGen) + ")");
    // config da origem × esta invocação
    std::ifstream sc((srcDir / "config.txt").string());
    if (!sc) return fail("a origem não tem config.txt");
    std::string srcText((std::istreambuf_iterator<char>(sc)), std::istreambuf_iterator<char>());
    auto toMap = [](const std::string& t) {
        std::map<std::string, std::string> m;
        size_t a = 0;
        while (a < t.size()) {
            size_t b = t.find('\n', a);
            if (b == std::string::npos) b = t.size();
            const std::string line = t.substr(a, b - a);
            const size_t eq = line.find('=');
            if (eq != std::string::npos) m[line.substr(0, eq)] = line.substr(eq + 1);
            a = b + 1;
        }
        return m;
    };
    const auto mSrc = toMap(srcText), mNew = toMap(cfgText);
    const std::set<std::string> ignore = {"name", "gens", "savePopAt", "saveStateAt", "gitDescribe", "gitDiffMd5", "gitUntracked", "identidadeEtapa",
                                          "resumedFrom", "resumedFromMd5", "resumeGeneration"};
    std::string diffs;
    for (const auto& kv : mNew)
        if (!ignore.count(kv.first)) {
            auto it = mSrc.find(kv.first);
            if (it == mSrc.end()) diffs += "  " + kv.first + ": ausente na origem (agora " + kv.second + ")\n";
            else if (it->second != kv.second) diffs += "  " + kv.first + ": origem " + it->second + ", agora " + kv.second + "\n";
        }
    for (const auto& kv : mSrc)
        if (!ignore.count(kv.first) && !mNew.count(kv.first)) diffs += "  " + kv.first + ": só na origem (" + kv.second + ")\n";
    if (!diffs.empty()) return fail("a linha de comando não é a da rodada de origem (" + (srcDir / "config.txt").string() + "):\n" + diffs);
    // o log da origem termina na geração do checkpoint
    {
        std::ifstream lg((srcDir / "log.csv").string());
        std::string line, last;
        while (std::getline(lg, line)) if (!line.empty()) last = line;
        int lastGen = -1;
        if (std::sscanf(last.c_str(), "%d,", &lastGen) != 1 || lastGen != *ckptGen)
            return fail("o log.csv da origem termina na geração " + std::to_string(lastGen) + ", e o checkpoint é da geração " + std::to_string(*ckptGen));
    }
    // cópia dos arquivos da origem (a origem fica intacta) e o config.txt novo
    for (const char* fn : {"log.csv", "lineage.csv", "audit.csv", "best.jsonl"})
        if (fs::exists(srcDir / fn)) fs::copy_file(srcDir / fn, fs::path(outDir) / fn, fs::copy_options::overwrite_existing);
    for (const auto& e : fs::directory_iterator(srcDir)) {
        const std::string f = e.path().filename().string();
        int g = -1;
        if (std::sscanf(f.c_str(), "population_g%d.jsonl", &g) == 1 && g <= *ckptGen) fs::copy_file(e.path(), fs::path(outDir) / f, fs::copy_options::overwrite_existing);
    }
    std::string out;
    size_t a = 0;
    while (a < srcText.size()) {
        size_t b = srcText.find('\n', a);
        if (b == std::string::npos) b = srcText.size();
        std::string line = srcText.substr(a, b - a);
        if (line.rfind("name=", 0) == 0) line = "name=" + name;
        else if (line.rfind("gens=", 0) == 0) line = "gens=" + std::to_string(gens);
        else if (line.rfind("savePopAt=", 0) == 0) line = "savePopAt=" + savePopAtText;
        out += line + "\n";
        a = b + 1;
    }
    out += "resumedFrom=" + ckpt + "\nresumedFromMd5=" + Md5::ofFile(ckpt) + "\nresumeGeneration=" + std::to_string(*ckptGen + 1) + "\n";
    std::ofstream nc(outDir + "/config.txt");
    nc << out;
    return static_cast<bool>(nc);
}

// Ponto de entrada: (1) lê as opções (lista no cabeçalho do arquivo) e confere as combinações incompatíveis;
// (2) monta o EvoConfig (corpo, física, mundo, pista, cérebro, etapa incremental); (3) cria runs/<nome>/ e grava o
// config.txt com a proveniência (hash do git, md5 do executável); (4) roda Evolution::run (AG) ou runAfpo (AFPO) com
// uma função por geração que escreve log.csv, best.jsonl, lineage.csv, audit.csv e as populações; (5) grava os
// replays dos marcos (CPU) e a população final. Com --gpu, a GPU avalia os lotes e a CPU é o plano B.
int main(int argc, char** argv) {
    EvoConfig cfg;
    std::string name = "run", runsDir = "runs", viewerDir = "web/viewer/data", worldName = "plains";
    bool replays = true;
    int snapshotEvery = 0;  // 0 = só os marcos fixos
    std::set<int> savePopAt;  // gerações em que a população inteira é gravada (--save-pop-at)
    std::string savePopAtText;  // o texto original, para o config.txt
    bool trackMirror = true;           // --track-mirror 0|1: pista ESPELHADA e nota |dx| (só com --track-per-gen; padrão ligado; auditoria 25/11 §3.2)
    double wallFrictionScale = 1.0;    // --wall-friction-scale: fator sobre μ no contato de lado com o terreno (1,0 = como sempre)
    std::vector<std::string> trackSets;  // --track-set campo=valor,... (aplicados ao TrackSpec depois do laço)
    std::string brainName, brainMask, fixedBodyPath;  // --brain, --brain-mask, --fixed-body
    std::string fixedGridArg;                           // --fixed-grid (corpo fixo de grade; vazio = desligado)
    std::string initPopPath;                            // --init-pop (evolução incremental)
    std::string resumePath;                             // --resume (retomada exata a partir de um checkpoint)
    std::set<int> saveStateAt;                          // --save-state-at
    std::string saveStateAtText;
    bool freezeBodyOpt = false;                         // --freeze-body
    bool trackSeedGiven = false;                        // --track-seed / --track-gen-offset (pistas pareadas)
    uint64_t trackSeedOpt = 0;
    int trackGenOffsetOpt = 0;
    int synthGroupOpt = -1;                             // --synth-group (< 0 = não dado)
    double brainShareOpt = -1.0;                       // --brain-share (< 0 = não dado)
    for (int i = 1; i < argc; ++i) {
        auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : "0"; };
        const char* a = argv[i];
        if (!std::strcmp(a, "--name")) name = next();
        else if (!std::strcmp(a, "--grid")) cfg.body.resolution = std::atoi(next());
        else if (!std::strcmp(a, "--pop")) cfg.populationSize = std::atoi(next());
        else if (!std::strcmp(a, "--gens")) cfg.generations = std::atoi(next());
        else if (!std::strcmp(a, "--seed")) cfg.seed = std::strtoull(next(), nullptr, 10);
        else if (!std::strcmp(a, "--world")) worldName = next();
        else if (!std::strcmp(a, "--mutation")) {  // small (padrão, estilo evosoro) | classic (rodadas A e B)
            const std::string m = next();
            if (m == "classic") cfg.mutation.style = MutationStyle::Classic;
            else if (m == "small") cfg.mutation.style = MutationStyle::Small;
            else { std::fprintf(stderr, "--mutation deve ser small ou classic\n"); return 1; }
        }
        else if (!std::strcmp(a, "--gpu")) {  // simulação na GPU (só nos executáveis *-gpu)
#ifdef GENESE_WITH_GPU
            std::string info;
            if (!gpu::available(&info)) { std::fprintf(stderr, "--gpu: nenhuma GPU CUDA disponível\n"); return 1; }
            std::printf("GPU: %s (física em float; se falhar, cai para a CPU)\n", info.c_str());
            cfg.batchEvaluator = gpu::evaluateIndividuals;
            cfg.trackBatchEvaluator = gpu::evaluateIndividualsOnTracks;  // validação do recorde (--track-per-gen): 3 pistas num lote
#else
            std::fprintf(stderr, "--gpu: este executável foi compilado sem GPU; use genese-*-gpu\n");
            return 1;
#endif
        }
        else if (!std::strcmp(a, "--size-cost")) cfg.sizeCost = std::atof(next());  // custo de tamanho (Cheney 2013): 0 a 1
        else if (!std::strcmp(a, "--material-cost")) {  // custos por material: "músculo,mole,osso" (ex.: 1,0.35,0.2)
            if (std::sscanf(next(), "%lf,%lf,%lf", &cfg.costMuscle, &cfg.costSoft, &cfg.costRigid) != 3) {
                std::fprintf(stderr, "--material-cost espera músculo,mole,osso (ex.: 1,0.35,0.2)\n");
                return 1;
            }
        }
        else if (!std::strcmp(a, "--selection")) {  // neat (espécies, padrão) | afpo (Pareto + proteção do estreante)
            const std::string m = next();
            if (m == "afpo") cfg.selection = Selection::Afpo;
            else if (m == "neat") cfg.selection = Selection::NeatSpecies;
            else { std::fprintf(stderr, "--selection deve ser neat ou afpo\n"); return 1; }
        }
        else if (!std::strcmp(a, "--no-protection")) cfg.afpoProtection = false;  // AFPO sem a proteção (braço de controle)
        else if (!std::strcmp(a, "--robust-record")) cfg.robustRecordK = std::max(0, std::atoi(next()));
        else if (!std::strcmp(a, "--robust-threads")) cfg.robustThreads = std::max(0, std::atoi(next()));
        else if (!std::strcmp(a, "--synth-mode")) {  // post (padrão) | pareto
            const std::string m = next();
            if (m == "post") cfg.synthMode = SynthMode::Post;
            else if (m == "pareto") cfg.synthMode = SynthMode::Pareto;
            else { std::fprintf(stderr, "--synth-mode deve ser post ou pareto\n"); return 1; }
        }
        else if (!std::strcmp(a, "--synth-age")) {  // median (padrão) | oldest
            const std::string m = next();
            if (m == "median") cfg.synthAge = SynthAge::Median;
            else if (m == "oldest") cfg.synthAge = SynthAge::Oldest;
            else { std::fprintf(stderr, "--synth-age deve ser median ou oldest\n"); return 1; }
        }
        else if (!std::strcmp(a, "--genocide-patience")) cfg.genocidePatience = std::max(1, std::atoi(next()));
        else if (!std::strcmp(a, "--protect-threshold")) cfg.protectThreshold = std::atof(next());
        else if (!std::strcmp(a, "--afpo-newgen")) cfg.afpoNewGen = true;
        else if (!std::strcmp(a, "--reeval-survivors")) cfg.reevalSurvivors = true;
        else if (!std::strcmp(a, "--reeval-max")) cfg.reevalMax = std::max(0, std::atoi(next()));
        else if (!std::strcmp(a, "--robust-perturb")) {  // translate (padrão) | freq
            const std::string m = next();
            if (m == "translate") cfg.robustPerturb = RobustPerturb::Translate;
            else if (m == "freq") cfg.robustPerturb = RobustPerturb::Freq;
            else { std::fprintf(stderr, "--robust-perturb deve ser translate ou freq\n"); return 1; }
        }
        else if (!std::strcmp(a, "--gpu-replicas")) cfg.gpuReplicas = std::max(1, std::atoi(next()));
        else if (!std::strcmp(a, "--gpu-replica-delta")) cfg.gpuReplicaDelta = std::atof(next());
        else if (!std::strcmp(a, "--save-pop-at")) {  // "10,50,100"
            savePopAtText = next();
            std::string tok;
            for (char ch : savePopAtText + ",") {
                if (ch == ',') { if (!tok.empty()) savePopAt.insert(std::atoi(tok.c_str())); tok.clear(); }
                else tok += ch;
            }
        }
        else if (!std::strcmp(a, "--track-per-gen")) {
            cfg.trackPerGen = std::max(0, std::atoi(next()));
            if (cfg.trackPerGen > 1) { std::fprintf(stderr, "--track-per-gen: só K = 1 está implementado (decisão do Auditor)\n"); return 1; }
        }
        else if (!std::strcmp(a, "--track-spec")) {
            const std::string m = next();
            if (m == "flat") { cfg.trackSpec = calibratedTrackSpec(); cfg.trackFlat = true; }  // TR0: pistas planas (E3-5); o resto igual
            else if (m == "default") cfg.trackSpec = TrackSpec();
            else if (m == "calibrated") cfg.trackSpec = calibratedTrackSpec();
            else { std::fprintf(stderr, "--track-spec deve ser default, calibrated ou flat\n"); return 1; }
        }
        else if (!std::strcmp(a, "--track-mirror")) trackMirror = std::atoi(next()) != 0;  // pista espelhada + nota |dx| (padrão 1 com --track-per-gen)
        else if (!std::strcmp(a, "--wall-friction-scale")) wallFrictionScale = std::atof(next());  // fator do atrito no contato de lado (padrão 1,0)
        else if (!std::strcmp(a, "--track-set")) trackSets.push_back(next());  // aplicado depois do --track-spec (ordem independente)
        else if (!std::strcmp(a, "--no-track-normalize")) cfg.trackNormalize = false;  // média das notas brutas (desenho antes da auditoria; só para comparação)
        else if (!std::strcmp(a, "--track-validation")) cfg.trackValidation = std::max(1, std::atoi(next()));
        else if (!std::strcmp(a, "--explosion-speed")) cfg.sim.explosionSpeed = std::atof(next());  // teto de explosão da regra V2 [m/s]
        else if (!std::strcmp(a, "--com-max-speed")) cfg.sim.comMaxSpeed = std::atof(next());  // teto da velocidade média do centro de massa (V2) [m/s]
        else if (!std::strcmp(a, "--speed-rule")) {  // legacy (padrão) | v2 (docs/AUDITORIA_TERRENO_2026-11-23.md, §4)
            const std::string m = next();
            if (m == "v2") cfg.sim.speedRule = SpeedRule::V2;
            else if (m == "legacy") cfg.sim.speedRule = SpeedRule::Legacy;
            else { std::fprintf(stderr, "--speed-rule deve ser legacy ou v2\n"); return 1; }
        }
        else if (!std::strcmp(a, "--brain")) brainName = next();
        else if (!std::strcmp(a, "--brain-mask")) brainMask = next();
        else if (!std::strcmp(a, "--brain-share")) brainShareOpt = std::atof(next());
        else if (!std::strcmp(a, "--fixed-body")) fixedBodyPath = next();
        else if (!std::strcmp(a, "--fixed-grid")) fixedGridArg = next();
        else if (!std::strcmp(a, "--init-pop")) initPopPath = next();
        else if (!std::strcmp(a, "--freeze-body")) freezeBodyOpt = true;
        else if (!std::strcmp(a, "--resume")) resumePath = next();
        else if (!std::strcmp(a, "--save-state-at")) {  // "99,299"
            saveStateAtText = next();
            std::string tok;
            for (char ch : saveStateAtText + ",") {
                if (ch == ',') { if (!tok.empty()) saveStateAt.insert(std::atoi(tok.c_str())); tok.clear(); }
                else tok += ch;
            }
        }
        else if (!std::strcmp(a, "--track-seed")) { trackSeedOpt = std::strtoull(next(), nullptr, 10); trackSeedGiven = true; }
        else if (!std::strcmp(a, "--track-gen-offset")) { trackGenOffsetOpt = std::max(0, std::atoi(next())); trackSeedGiven = true; }
        else if (!std::strcmp(a, "--synth-group")) synthGroupOpt = std::atoi(next());
        else if (!std::strcmp(a, "--bilateral")) cfg.bilateral = true;  // corpo espelhado (empurrão)
        else if (!std::strcmp(a, "--falloff")) cfg.body.centerFalloff = std::atof(next());  // presença − k·d² (contra as paredes)
        else if (!std::strcmp(a, "--muscle-amp")) cfg.sim.muscleAmplitude = std::atof(next());  // força fixa (fração linear)
        else if (!std::strcmp(a, "--min-fill")) cfg.body.minFill = std::atof(next());  // piso de tamanho (fração da grade)
        else if (!std::strcmp(a, "--duration")) cfg.evalDuration = std::atof(next());
        else if (!std::strcmp(a, "--threads")) cfg.threads = std::atoi(next());
        else if (!std::strcmp(a, "--no-varmut")) cfg.variableMutation = false;
        else if (!std::strcmp(a, "--no-synth")) cfg.predationSynthesis = false;
        else if (!std::strcmp(a, "--no-randpred")) cfg.predationRandom = false;
        else if (!std::strcmp(a, "--no-genocide")) cfg.genocide = false;
        else if (!std::strcmp(a, "--runs")) runsDir = next();
        else if (!std::strcmp(a, "--viewer")) viewerDir = next();
        else if (!std::strcmp(a, "--no-replays")) replays = false;
        else if (!std::strcmp(a, "--snapshot-every")) snapshotEvery = std::atoi(next());  // replay do melhor a cada N gerações
        else { std::fprintf(stderr, "argumento desconhecido: %s\n", a); return 1; }
    }
    cfg.world = worldByName(worldName);
    cfg.world.wallFrictionScale = wallFrictionScale;
    // ----- Pista por geração: --track-set sobre o TrackSpec escolhido; nome do mundo; implicações -----
    {
        struct Field { const char* name; double* ptr; };
        TrackSpec& ts = cfg.trackSpec;
        const Field fields[] = {{"length", &ts.length}, {"startFlat", &ts.startFlat}, {"behind", &ts.behind},
                                {"gapMin", &ts.gapMin}, {"gapMax", &ts.gapMax}, {"stepMin", &ts.stepMin}, {"stepMax", &ts.stepMax},
                                {"fenceMin", &ts.fenceMin}, {"fenceMax", &ts.fenceMax}, {"fenceThickMin", &ts.fenceThickMin},
                                {"fenceThickMax", &ts.fenceThickMax}, {"holeMin", &ts.holeMin}, {"holeMax", &ts.holeMax},
                                {"holeDepth", &ts.holeDepth}, {"bumpMin", &ts.bumpMin}, {"bumpMax", &ts.bumpMax},
                                {"maxLevel", &ts.maxLevel}, {"easy", &ts.easy}};
        for (const std::string& list : trackSets) {
            std::string tok;
            for (char ch : list + ",") {
                if (ch != ',') { tok += ch; continue; }
                if (tok.empty()) continue;
                const size_t eq = tok.find('=');
                bool ok = false;
                if (eq != std::string::npos)
                    for (const Field& f : fields)
                        if (tok.compare(0, eq, f.name) == 0 && std::strlen(f.name) == eq) { *f.ptr = std::atof(tok.c_str() + eq + 1); ok = true; }
                if (!ok) { std::fprintf(stderr, "--track-set: campo desconhecido ou mal formado: '%s'\n", tok.c_str()); return 1; }
                tok.clear();
            }
        }
    }
    if (cfg.trackPerGen > 0) {
        if (cfg.selection != Selection::Afpo) { std::fprintf(stderr, "--track-per-gen só vale com --selection afpo\n"); return 1; }
        if (worldName != "plains") std::fprintf(stderr, "AVISO: com --track-per-gen o mundo é sempre a planície com a pista da geração; --world %s ignorado.\n", worldName.c_str());
        cfg.world = worldByName("plains");
        cfg.world.name = "track";          // o terreno é posto, a cada geração, pela própria evolução
        cfg.world.wallFrictionScale = wallFrictionScale;
        cfg.trackSpec.mirror = trackMirror;  // pista espelhada (H(x) = H(−x)) e nota |dx|: padrão ligado no modo pista (TR e TR0)
        cfg.reevalSurvivors = true;        // a reavaliação dos pais na pista nova é parte do desenho
        if (cfg.robustRecordK > 0) std::fprintf(stderr, "AVISO: --robust-record fica desligado com --track-per-gen (o recorde vem das pistas de validação).\n");
        cfg.robustRecordK = 0;
    }
    if (trackSeedGiven) {
        if (cfg.trackPerGen == 0) { std::fprintf(stderr, "--track-seed e --track-gen-offset só valem com --track-per-gen\n"); return 1; }
        cfg.trackSeedExplicit = true;
        cfg.trackSeedBase = trackSeedOpt;
        cfg.trackGenOffset = trackGenOffsetOpt;
    }
    if (cfg.selection != Selection::Afpo &&
        (cfg.robustRecordK > 0 || cfg.reevalSurvivors || cfg.synthMode != SynthMode::Post || cfg.protectThreshold > 0.0 || cfg.afpoNewGen ||
         !savePopAt.empty()))
        std::fprintf(stderr, "AVISO: --robust-record, --reeval-survivors, --synth-mode, --protect-threshold, --afpo-newgen e --save-pop-at "
                             "só valem com --selection afpo; serão ignorados.\n");

    // ----- Cérebro e corpo fixo (só com as opções; sem elas nada abaixo faz nada) -----
    if (!brainName.empty()) {
        if (brainName == "completa") cfg.brainSpec = BrainSpec::complete();
        else if (brainName == "media") cfg.brainSpec = BrainSpec::medium();
        else { std::fprintf(stderr, "--brain deve ser completa ou media\n"); return 1; }
        if (brainMask == "vision") cfg.brainSpec.maskVision = 1;
        else if (brainMask == "senses") cfg.brainSpec.maskSenses = 1;
        else if (!brainMask.empty()) { std::fprintf(stderr, "--brain-mask deve ser vision ou senses\n"); return 1; }
        cfg.brainOn = true;
    } else if (!brainMask.empty() || brainShareOpt >= 0.0) {
        std::fprintf(stderr, "--brain-mask e --brain-share precisam de --brain\n");
        return 1;
    }
    if ((cfg.brainOn || !fixedBodyPath.empty() || !fixedGridArg.empty()) && cfg.selection != Selection::Afpo) {
        std::fprintf(stderr, "--brain, --fixed-body e --fixed-grid só valem com --selection afpo\n");
        return 1;
    }
    std::string fixedBodyMd5, fixedGridMd5;
    int fixedGridVoxels = 0, fixedGridMuscles = 0, fixedGridRigid = 0;
    if (!fixedBodyPath.empty() || !fixedGridArg.empty()) {
        if (!fixedBodyPath.empty()) {
            std::ifstream ff(fixedBodyPath);
            std::string text((std::istreambuf_iterator<char>(ff)), std::istreambuf_iterator<char>());
            if (!ff && text.empty()) { std::fprintf(stderr, "--fixed-body: não abriu %s\n", fixedBodyPath.c_str()); return 1; }
            const size_t gp = text.find("\"genome\":");
            if (gp != std::string::npos) text = text.substr(gp + 9);
            if (!Genome::fromJson(text, cfg.fixedBodyGenome) || cfg.fixedBodyGenome.hasBrain()) {
                std::fprintf(stderr, "--fixed-body: genoma ilegível, ou já com cérebro, em %s\n", fixedBodyPath.c_str());
                return 1;
            }
            fixedBodyMd5 = Md5::ofFile(fixedBodyPath);
        }
        if (!fixedGridArg.empty()) {
            // Corpo de GRADE: o desenho (embutido ou arquivo) vai para o cubo --grid e a cadeia de N³ materiais é gravada no genoma.
            std::string text = natureza::textByName(fixedGridArg);
            if (text.empty()) {
                std::ifstream gf(fixedGridArg);
                text.assign(std::istreambuf_iterator<char>(gf), std::istreambuf_iterator<char>());
                if (!gf && text.empty()) {
                    std::fprintf(stderr, "--fixed-grid: '%s' não é um corpo embutido (", fixedGridArg.c_str());
                    for (const std::string& n : natureza::names()) std::fprintf(stderr, "%s ", n.c_str());
                    std::fprintf(stderr, ") nem um arquivo legível\n");
                    return 1;
                }
            }
            VoxelGrid shape;
            std::string err;
            if (!natureza::parseGrid(text, shape, &err)) { std::fprintf(stderr, "--fixed-grid %s: %s\n", fixedGridArg.c_str(), err.c_str()); return 1; }
            const std::string cells = natureza::placeInCube(shape, cfg.body.resolution, &err);
            if (cells.empty()) { std::fprintf(stderr, "--fixed-grid %s: %s\n", fixedGridArg.c_str(), err.c_str()); return 1; }
            fixedGridVoxels = shape.countFilled();
            fixedGridMuscles = shape.count(Material::Muscle);
            fixedGridRigid = shape.count(Material::Rigid);
            fixedGridMd5 = Md5::ofText(cells);
            if (fixedBodyPath.empty()) {
                // Sem genoma dado: a CPPN do RITMO é sorteada da semente da rodada (fluxo próprio; não gasta o gerador da evolução). Corpo e ritmo
                // separados (AFPO); a parte de corpo dessa CPPN não vale nada (os materiais vêm da grade) e nunca é mutada (bodyShare = 0).
                Rng baseRng(cfg.seed, 0x4E41545552455A41ULL /* "NATUREZA" */);
                InnovationTracker baseTracker;
                cfg.fixedBodyGenome = Genome::random(baseRng, baseTracker, static_cast<int>(baseRng.below(static_cast<uint32_t>(cfg.initialExtraNodesMax + 1))),
                                                     cfg.evolveAmplitude, true);
                stampRunGenes(cfg.fixedBodyGenome, cfg);  // força do músculo fixa da rodada, simetria e queda (como todo genoma da rodada)
            }
            cfg.fixedBodyGenome.fixedGrid = cells;
        }
        cfg.fixedBody = true;
        cfg.mutation.bodyShare = 0.0;      // o corpo nunca muda
        cfg.predationRandom = false;       // sem imigrantes (corpos aleatórios)
        cfg.genocide = false;              // sem genocídio (também traria corpos aleatórios)
        cfg.mutation.brainShare = 0.5;     // com cérebro: ritmo 50% e cérebro 50% (plano §5.3)
    }
    // ----- Evolução incremental: corpo travado por indivíduo (só com a opção) -----
    if (freezeBodyOpt) {
        if (initPopPath.empty()) { std::fprintf(stderr, "--freeze-body exige --init-pop (o corpo de cada indivíduo vem do arquivo)\n"); return 1; }
        if (cfg.selection != Selection::Afpo) { std::fprintf(stderr, "--freeze-body só vale com --selection afpo\n"); return 1; }
        cfg.freezeBody = true;
        cfg.mutation.bodyShare = 0.0;      // o corpo nunca muda
        cfg.predationRandom = false;       // sem imigrantes (corpos aleatórios)
        cfg.genocide = false;              // sem genocídio (também traria corpos aleatórios)
        cfg.mutation.brainShare = 0.5;     // com cérebro: ritmo 50% e cérebro 50% (como o corpo fixo, plano §5.3)
        if (synthGroupOpt == 0 && cfg.predationSynthesis) {
            std::fprintf(stderr, "--synth-group 0 só com --no-synth: a síntese sobre vários corpos desenharia um corpo novo\n");
            return 1;
        }
        cfg.synthGroup = cfg.predationSynthesis;  // a síntese, se ligada, é sempre por grupo de corpos idênticos
    } else if (synthGroupOpt >= 0) {
        std::fprintf(stderr, "--synth-group só vale com --freeze-body\n");
        return 1;
    }
    if (brainShareOpt >= 0.0) cfg.mutation.brainShare = std::min(1.0, brainShareOpt);
    // ----- Evolução incremental: a população inicial vem de um arquivo (só com a opção) -----
    std::string initPopMd5;
    if (!initPopPath.empty()) {
        if (cfg.selection != Selection::Afpo) { std::fprintf(stderr, "--init-pop só vale com --selection afpo\n"); return 1; }
        if (!fixedBodyPath.empty()) { std::fprintf(stderr, "--init-pop e --fixed-body não se combinam (o corpo fixo parte de UM genoma)\n"); return 1; }
        std::vector<StageRecord> records;
        std::string err;
        if (!readStageRecords(initPopPath, records, &err)) { std::fprintf(stderr, "--init-pop: %s\n", err.c_str()); return 1; }
        auto sp = std::make_shared<StagePopulation>();
        if (!buildStagePopulation(records, cfg, *sp, &err)) { std::fprintf(stderr, "--init-pop: %s\n", err.c_str()); return 1; }
        if (sp->fromTrackRun && cfg.trackPerGen == 0) {
            std::fprintf(stderr, "--init-pop: o arquivo veio de uma rodada em pista (tem \"bornGen\"); a etapa precisa de --track-per-gen 1\n");
            return 1;
        }
        initPopMd5 = Md5::ofFile(initPopPath);
        cfg.stage = sp;
    }
    const std::string outDir = runsDir + "/" + name;
    std::filesystem::create_directories(outDir);
    if (replays) std::filesystem::create_directories(viewerDir);

    // O config.txt é montado em MEMÓRIA: numa rodada nova vai para o arquivo; numa retomada é conferido contra o da origem (prepareResume).
    char* cfgBuf = nullptr;
    size_t cfgLen = 0;
    if (std::FILE* c = open_memstream(&cfgBuf, &cfgLen)) {
        std::fprintf(c, "name=%s\nseed=%llu\ngrid=%d\npop=%d\ngens=%d\nworld=%s\nduration=%.2f\n"
                        "variableMutation=%d\npredationSynthesis=%d\npredationRandom=%d\ngenocide=%d\n"
                        "mutation=%s\nminFill=%.3f\nsizeCost=%.3f\ncostMuscle=%.3f\ncostSoft=%.3f\ncostRigid=%.3f\n"
                        "selection=%s\nafpoProtection=%d\nmuscleAmp=%.3f\ncenterFalloff=%.3f\nbilateral=%d\n"
                        "robustRecordK=%d\nrobustShift=%.6f\nrobustThreads=%d\nsynthMode=%s\nsynthAge=%s\n"
                        "genocidePatience=%d\nprotectThreshold=%.6f\nafpoNewGen=%d\nsavePopAt=%s\n"
                        "gitDescribe=%s\ngitDiffMd5=%s\ngitUntracked=%d\nexeMd5=%s\n"
                        "threads=%d\ngpu=%d\ngpuReplicas=%d\ngpuReplicaDelta=%.3e\nreevalSurvivors=%d\nreevalMax=%d\nrobustPerturb=%s\n",
                     name.c_str(), static_cast<unsigned long long>(cfg.seed), cfg.body.resolution, cfg.populationSize,
                     cfg.generations, cfg.world.name.c_str(), cfg.evalDuration, cfg.variableMutation,
                     cfg.predationSynthesis, cfg.predationRandom, cfg.genocide,
                     cfg.mutation.style == MutationStyle::Classic ? "classic" : "small", cfg.body.minFill, cfg.sizeCost,
                     cfg.costMuscle, cfg.costSoft, cfg.costRigid,
                     cfg.selection == Selection::Afpo ? "afpo" : "neat", cfg.afpoProtection ? 1 : 0, cfg.sim.muscleAmplitude,
                     cfg.body.centerFalloff, cfg.bilateral ? 1 : 0, cfg.robustRecordK, cfg.robustShift,
                     cfg.robustThreads, cfg.synthMode == SynthMode::Pareto ? "pareto" : "post",
                     cfg.synthAge == SynthAge::Oldest ? "oldest" : "median", cfg.genocidePatience, cfg.protectThreshold,
                     cfg.afpoNewGen ? 1 : 0, savePopAtText.c_str(), GENESE_GIT_DESCRIBE, GENESE_GIT_DIFF_MD5,
                     static_cast<int>(GENESE_GIT_UNTRACKED), Md5::ofFile("/proc/self/exe").c_str(),
                     cfg.threads, cfg.batchEvaluator ? 1 : 0, cfg.gpuReplicas, cfg.gpuReplicaDelta,
                     cfg.reevalSurvivors ? 1 : 0, cfg.reevalMax, cfg.robustPerturb == RobustPerturb::Freq ? "freq" : "translate");
        std::fprintf(c, "speedRule=%s\nexplosionSpeed=%.17g\ncomWindow=%.17g\ncomMaxSpeed=%.17g\nspikeSpeed=%.17g\n",
                     cfg.sim.speedRule == SpeedRule::V2 ? "v2" : "legacy", cfg.sim.explosionSpeed, cfg.sim.comWindow,
                     cfg.sim.comMaxSpeed, cfg.sim.maxSpeed);
        if (cfg.trackPerGen > 0) {  // só com a opção: o config.txt das outras rodadas não muda
            const TrackSpec& t = cfg.trackSpec;
            std::fprintf(c, "trackNormalize=%d\ntrackFlat=%d\nlogNote=com --track-per-gen, best/mean/median do log.csv sao PERCENTIS por geracao (best_raw_mean = metros)\ntrackPerGen=%d\ntrackValidation=%d\ntrackSeedRule=%s [log.csv: track_seed]\n"
                            "trackValidationSeeds=%llu..%llu\n"
                            "trackSpec.length=%.17g\ntrackSpec.startFlat=%.17g\ntrackSpec.behind=%.17g\ntrackSpec.gapMin=%.17g\n"
                            "trackSpec.gapMax=%.17g\ntrackSpec.stepMin=%.17g\ntrackSpec.stepMax=%.17g\ntrackSpec.fenceMin=%.17g\n"
                            "trackSpec.fenceMax=%.17g\ntrackSpec.fenceThickMin=%.17g\ntrackSpec.fenceThickMax=%.17g\n"
                            "trackSpec.holeMin=%.17g\ntrackSpec.holeMax=%.17g\ntrackSpec.holeDepth=%.17g\ntrackSpec.bumpMin=%.17g\n"
                            "trackSpec.bumpMax=%.17g\ntrackSpec.maxLevel=%.17g\ntrackSpec.easy=%.17g\ntrackMirror=%d\n"
                            "validationEvaluator=%s\n",
                         cfg.trackNormalize ? 1 : 0, cfg.trackFlat ? 1 : 0, cfg.trackPerGen, cfg.trackValidation,
                         cfg.trackSeedExplicit ? "trackSeedForGeneration(trackSeed,trackGenOffset+geracao)" : "trackSeedForGeneration(seed,geracao)",
                         static_cast<unsigned long long>(validationTrackSeed(0)),
                         static_cast<unsigned long long>(validationTrackSeed(cfg.trackValidation - 1)), t.length, t.startFlat,
                         t.behind, t.gapMin, t.gapMax, t.stepMin, t.stepMax, t.fenceMin, t.fenceMax, t.fenceThickMin,
                         t.fenceThickMax, t.holeMin, t.holeMax, t.holeDepth, t.bumpMin, t.bumpMax, t.maxLevel, t.easy, t.mirror ? 1 : 0,
                         cfg.batchEvaluator ? "gpu-float" : "cpu-double");  // as pistas de validação do recorde: avaliador da rodada
        }
        if (cfg.brainOn || cfg.fixedBody) {  // só com as opções: o config.txt das outras rodadas não muda
            const BrainSpec& b = cfg.brainSpec;
            std::fprintf(c, "brainOn=%d\nbodyShare=%.17g\nbrainShare=%.17g\nfixedBody=%d\nfixedBodyFile=%s\nfixedBodyMd5=%s\n", cfg.brainOn ? 1 : 0,
                         cfg.mutation.bodyShare, cfg.mutation.brainShare, cfg.fixedBody ? 1 : 0, fixedBodyPath.c_str(), fixedBodyMd5.c_str());
            if (cfg.brainOn)
                std::fprintf(c, "brain.name=%s\nbrain.genes=%d\nbrain.visionSamples=%d\nbrain.visionStep=%.17g\nbrain.visionScale=%.17g\nbrain.numConv=%d\n"
                                "brain.convFilters=%d,%d,%d\nbrain.convKernel=%d,%d,%d\nbrain.convPool=%d,%d,%d\nbrain.latent=%d\nbrain.columns=%d\nbrain.hidden=%d\n"
                                "brain.msgChannels=%d\nbrain.memory=%d\nbrain.period=%d\nbrain.touchScale=%.17g\nbrain.heightScale=%.17g\nbrain.speedScale=%.17g\n"
                                "brain.cmHeightScale=%.17g\nbrain.maskVision=%d\nbrain.maskSenses=%d\n", brainName.c_str(), b.numGenes(), b.visionSamples,
                             b.visionStep, b.visionScale, b.numConv, b.convFilters[0], b.convFilters[1], b.convFilters[2], b.convKernel[0], b.convKernel[1],
                             b.convKernel[2], b.convPool[0], b.convPool[1], b.convPool[2], b.latent, b.columns, b.hidden, b.msgChannels, b.memory, b.period,
                             b.touchScale, b.heightScale, b.speedScale, b.cmHeightScale, b.maskVision, b.maskSenses);
        }
        if (!fixedGridArg.empty())  // só com --fixed-grid: o config.txt das outras rodadas não muda
            std::fprintf(c, "fixedGrid=%s\nfixedGridMd5=%s\nfixedGridVoxels=%d\nfixedGridMuscles=%d\nfixedGridRigid=%d\n", fixedGridArg.c_str(),
                         fixedGridMd5.c_str(), fixedGridVoxels, fixedGridMuscles, fixedGridRigid);
        if (cfg.trackSeedExplicit)  // só com --track-seed: o config.txt das outras rodadas não muda
            std::fprintf(c, "trackSeed=%llu\ntrackGenOffset=%d\n", static_cast<unsigned long long>(cfg.trackSeedBase), cfg.trackGenOffset);
        if (cfg.freezeBody)  // só com --freeze-body
            std::fprintf(c, "freezeBody=1\nsynthGroup=%d\n", cfg.synthGroup ? 1 : 0);
        if (cfg.stage)  // só com --init-pop: o config.txt das outras rodadas não muda
            std::fprintf(c, "initPop=%s\ninitPopMd5=%s\ninitPopReplaced=%d\nbrainRelease=%s\n", initPopPath.c_str(), initPopMd5.c_str(), cfg.stage->replaced,
                         cfg.stage->release.c_str());
        if (cfg.world.wallFrictionScale != 1.0) std::fprintf(c, "wallFrictionScale=%.17g\n", cfg.world.wallFrictionScale);  // só se mudou: o config das outras rodadas não muda
        if (!saveStateAt.empty()) std::fprintf(c, "saveStateAt=%s\n", saveStateAtText.c_str());  // só com --save-state-at
        std::fclose(c);
    }
    const std::string cfgText = cfgBuf ? std::string(cfgBuf, cfgLen) : std::string();
    std::free(cfgBuf);
    int resumeGen = -1;  // geração do checkpoint (a retomada começa na seguinte)
    if (!resumePath.empty()) {
        if (cfg.selection != Selection::Afpo) { std::fprintf(stderr, "--resume só vale com --selection afpo\n"); return 1; }
        std::string err;
        if (!prepareResume(resumePath, outDir, name, cfgText, cfg.generations, savePopAtText, &resumeGen, &err)) { std::fprintf(stderr, "--resume: %s\n", err.c_str()); return 1; }
        cfg.stage.reset();  // a população vem do checkpoint (o --init-pop da linha só serviu para o config.txt ser igual ao da origem)
    } else if (std::FILE* cf = std::fopen((outDir + "/config.txt").c_str(), "w")) {
        std::fwrite(cfgText.data(), 1, cfgText.size(), cf);
        std::fclose(cf);
    }
    const char* fmode = resumePath.empty() ? "w" : "a";  // retomada: continua os arquivos copiados da origem (sem cabeçalho)
    std::FILE* log = std::fopen((outDir + "/log.csv").c_str(), fmode);
    std::FILE* bestLog = std::fopen((outDir + "/best.jsonl").c_str(), fmode);
    if (!log || !bestLog) { std::fprintf(stderr, "não consegui escrever em %s\n", outDir.c_str()); return 1; }
    if (resumePath.empty()) {
    std::fprintf(log, "generation,best,mean,median,species,best_voxels,best_muscles,best_hidden,best_conns,"
                      "mutation_scale,compat_threshold,evaluations,seconds,event,best_distance,best_age,best_energy,"
                      "robust_record,robust_rejected,distinct_silhouettes,distinct_bodies,body_mutations,age_resets");
    // Colunas EXTRAS só com --reeval-survivors (sem a opção o log é idêntico, byte a byte, ao de antes).
    std::fprintf(log, cfg.reevalSurvivors ? ",reevaluations,best_neval,best_first,mean_neval" : "");
    std::fprintf(log, cfg.trackPerGen > 0 ? ",track_seed,best_raw_mean,invalid_sims,spike_sims,inv_nan,inv_explosao,inv_com,inv_voxel,inv_sem_corpo,inv_outro\n" : "\n");  // só com --track-per-gen: a semente da pista da geração
    }
    // Linhagem (AFPO): uma linha por indivíduo vivo por geração; e auditorias do recorde robusto.
    std::FILE* lineage = nullptr;
    std::FILE* audit = nullptr;
    if (cfg.selection == Selection::Afpo) {
        lineage = std::fopen((outDir + "/lineage.csv").c_str(), fmode);
        if (lineage && resumePath.empty()) std::fprintf(lineage, "generation,id,parent_id,origin,age,fitness,silhouette_hash,body_hash%s%s\n",
                                       cfg.reevalSurvivors ? ",n_eval,first_fitness" : "", cfg.trackPerGen > 0 ? ",born_gen,raw_mean" : "");
        if (cfg.robustRecordK > 0 || cfg.trackPerGen > 0) {  // com pista por geração: as validações do recorde (gpu_fitness = nota de treino; media_cpu = média nas pistas de validação, pelo avaliador da rodada)
            audit = std::fopen((outDir + "/audit.csv").c_str(), fmode);
            if (audit && resumePath.empty()) std::fprintf(audit, cfg.trackPerGen > 0 ? "generation,id,gpu_fitness,recorde_antes,media_validacao,aceito,notas_validacao\n"  // modo pista: o avaliador da rodada (config.txt: validationEvaluator), e não necessariamente a CPU
                                                  : "generation,id,gpu_fitness,recorde_antes,media_cpu,aceito,notas_cpu\n");
        }
    }
    // População inteira, um indivíduo por linha. As chaves novas ("parent") vêm ANTES de
    // "genome", que fica sempre por último (os leitores de texto cortam a linha em "genome":).
    auto writePopulation = [&](const std::string& path, const std::vector<Individual>& pop) {
        if (std::FILE* pf = std::fopen(path.c_str(), "w")) {
            for (const Individual& ind : pop)
            {
                char extra[256] = "";  // só com --reeval-survivors: nº de avaliações e a nota da 1ª (GPU); antes de "genome"
                if (cfg.reevalSurvivors) std::snprintf(extra, sizeof extra, "\"nEval\":%d,\"first\":%.6f,", ind.nEval, ind.firstFitness);
                if (cfg.sim.speedRule == SpeedRule::V2) {  // regra V2: a métrica de picos (quadros com algum ponto > 25 m/s), da 1ª avaliação
                    const size_t used = std::strlen(extra);
                    std::snprintf(extra + used, sizeof extra - used, "\"spikes\":%d,", ind.metrics.spikeFrames);
                }
                if (cfg.trackPerGen > 0) {  // com pista por geração: a geração de nascimento (a pista da 1ª avaliação)
                    const size_t used = std::strlen(extra);
                    std::snprintf(extra + used, sizeof extra - used, "\"bornGen\":%d,\"rawMean\":%.6f,", ind.bornGen, ind.sumRaw / ind.nEval);
                }
                std::fprintf(pf, "{\"id\":%d,\"fitness\":%.6f,\"distance\":%.6f,\"valid\":%d,\"voxels\":%d,\"muscles\":%d,"
                                 "\"rigid\":%d,\"age\":%d,\"energy\":%.5f,\"origin\":\"%s\",\"parent\":%d,%s\"genome\":%s}\n",
                             ind.id, ind.fitness, ind.metrics.fitness, ind.valid ? 1 : 0, ind.voxels, ind.muscles, ind.rigid,
                             ind.age, ind.energy, ind.origin.c_str(), ind.parentId, extra, ind.genome.toJson().c_str());
            }
            std::fclose(pf);
        }
    };

    // Marcos da linhagem que viram replay: 0, 25%, 50%, 75% e a última geração.
    std::set<int> milestones = {0, cfg.generations / 4, cfg.generations / 2, 3 * cfg.generations / 4, cfg.generations - 1};
    // Snapshots periódicos: para acompanhar uma rodada longa (por exemplo, de madrugada)
    // vendo o melhor bicho de tempos em tempos no visualizador.
    if (snapshotEvery > 0)
        for (int g = snapshotEvery; g < cfg.generations; g += snapshotEvery) milestones.insert(g);

    std::printf("Evolução '%s': grade %d³, população %d, %d gerações, mundo %s, semente %llu\n", name.c_str(),
                cfg.body.resolution, cfg.populationSize, cfg.generations, cfg.world.name.c_str(),
                static_cast<unsigned long long>(cfg.seed));
    std::printf("%5s %8s %8s %8s %5s %6s %6s %5s %6s %8s\n", "ger", "melhor", "media", "mediana", "esp", "voxels",
                "musc", "nos", "mut", "tempo");

    Evolution evo(cfg);
    if (!resumePath.empty()) {
        std::string err;
        if (!evo.loadState(resumePath, &err)) { std::fprintf(stderr, "--resume: %s\n", err.c_str()); return 1; }
        std::printf("Retomada do checkpoint %s: continua da geração %d até a %d (as %d primeiras vieram da origem)\n", resumePath.c_str(), evo.resumeGeneration(),
                    cfg.generations - 1, evo.resumeGeneration());
    }
    evo.run([&](const GenerationStats& s, const Evolution& e) {
        if (s.generation == 0 && cfg.stage) {  // identidade na partida: só com --init-pop (o config.txt das outras rodadas não muda)
            if (std::FILE* c = std::fopen((outDir + "/config.txt").c_str(), "a"))
                { std::fprintf(c, "identidadeEtapa=%s\n", e.stageIdentity().c_str()); std::fclose(c); }
        }
        std::fprintf(log, "%d,%.5f,%.5f,%.5f,%d,%d,%d,%d,%d,%.3f,%.3f,%lld,%.1f,%s,%.5f,%d,%.5f,%.5f,%d,%d,%d,%d,%d",
                     s.generation, s.best, s.mean, s.median, s.species, s.bestVoxels, s.bestMuscles, s.bestHidden,
                     s.bestConns, s.mutationScale, s.compatThreshold, s.evaluations, s.seconds, s.event.c_str(),
                     s.bestDistance, s.bestAge, s.bestEnergy, s.robustRecord, s.robustRejected, s.silhouettes, s.bodies,
                     s.bodyMutations, s.ageResets);
        if (cfg.reevalSurvivors)
            std::fprintf(log, ",%lld,%d,%.5f,%.3f", s.reevaluations, s.bestNEval, s.bestFirst, s.meanNEval);
        if (cfg.trackPerGen > 0) std::fprintf(log, ",%llu,%.5f,%lld,%lld,%lld,%lld,%lld,%lld,%lld,%lld", static_cast<unsigned long long>(s.trackSeed), s.bestRawMean, s.invalidSims, s.spikeSims,
                                         s.invNan, s.invExplosion, s.invCom, s.invVoxel, s.invNoBody, s.invOther);  // + inválidas POR MOTIVO (acumuladas)
        std::fprintf(log, "\n");
        std::fflush(log);
        const Individual& b = e.best();
        std::fprintf(bestLog, "{\"generation\":%d,\"fitness\":%.6f,\"voxels\":%d,\"id\":%d,\"parent\":%d,"
                              "\"origin\":\"%s\",\"genome\":%s}\n",
                     s.generation, b.fitness, b.voxels, b.id, b.parentId, b.origin.c_str(), b.genome.toJson().c_str());
        std::fflush(bestLog);
        if (lineage) {
            for (const Individual& ind : e.population())
            {
                std::fprintf(lineage, "%d,%d,%d,%s,%d,%.6f,%016llx,%016llx", s.generation, ind.id, ind.parentId,
                             ind.origin.c_str(), ind.age, ind.fitness, static_cast<unsigned long long>(ind.silhouetteHash),
                             static_cast<unsigned long long>(ind.bodyHash));
                if (cfg.reevalSurvivors) std::fprintf(lineage, ",%d,%.6f", ind.nEval, ind.firstFitness);
                if (cfg.trackPerGen > 0) std::fprintf(lineage, ",%d,%.6f", ind.bornGen, ind.sumRaw / ind.nEval);
                std::fprintf(lineage, "\n");
            }
            std::fflush(lineage);
        }
        if (audit)
            for (const AuditRecord& a : s.audits) {
                std::fprintf(audit, "%d,%d,%.5f,%.5f,%.5f,%d,", a.generation, a.id, a.gpuFitness, a.recordBefore, a.mean,
                             a.accepted ? 1 : 0);
                for (size_t k = 0; k < a.cpuValues.size(); ++k) std::fprintf(audit, "%s%.5f", k ? ";" : "", a.cpuValues[k]);
                std::fprintf(audit, "\n");
                std::fflush(audit);
            }
        if (savePopAt.count(s.generation) && cfg.selection == Selection::Afpo) {
            char fn[64];
            std::snprintf(fn, sizeof fn, "/population_g%03d.jsonl", s.generation);
            writePopulation(outDir + fn, e.population());
        }
        if (saveStateAt.count(s.generation) && cfg.selection == Selection::Afpo) {  // checkpoint: o estado completo ao fim desta geração
            char fn[64];
            std::snprintf(fn, sizeof fn, "/state_g%03d.ckpt", s.generation);
            std::string err;
            if (!e.saveState(outDir + fn, &err)) std::fprintf(stderr, "AVISO: checkpoint da geração %d não gravado: %s\n", s.generation, err.c_str());
        }
        std::printf("%5d %8.3f %8.3f %8.3f %5d %6d %6d %5d %6.2f %7.0fs %s\n", s.generation, s.best, s.mean, s.median,
                    s.species, s.bestVoxels, s.bestMuscles, s.bestHidden, s.mutationScale, s.seconds, s.event.c_str());
        std::fflush(stdout);
        if (replays && milestones.count(s.generation)) {
            char nm[64], title[64];
            std::snprintf(nm, sizeof nm, "%s_g%03d", name.c_str(), s.generation);
            std::snprintf(title, sizeof title, "Geração %d", s.generation);
            WorldParams rw = cfg.world;  // com pista por geração: o replay mostra a pista em que o melhor foi avaliado
            if (cfg.trackPerGen > 0) {
                Terrain t = cfg.trackFlat ? makeFlat(cfg.trackSpec) : makeTrack(s.trackSeed, cfg.trackSpec);
                t.seed = s.trackSeed;
                rw.terrain = std::make_shared<Terrain>(std::move(t));
            }
            const int vox = b.voxels, hid = b.genome.hiddenCount();
            const double rawMean = b.sumRaw / std::max(1, b.nEval), dur = cfg.evalDuration, born = b.metrics.fitness;
            const bool trackRun = cfg.trackPerGen > 0;
            writeGenomeReplay(b, cfg, rw, viewerDir, nm, title, [&](const EvalResult& r) {
                char sub[200];
                if (trackRun)  // a nota da GRAVAÇÃO (10 s, nesta pista) e a média bruta do treino
                    std::snprintf(sub, sizeof sub, "evoluída por CPPN-NEAT · %d voxels · %d nós ocultos · %.2f m em 10 s nesta pista (média bruta no treino: %.2f m)",
                                  vox, hid, r.fitness, rawMean);
                else
                    std::snprintf(sub, sizeof sub, "evoluída por CPPN-NEAT · %d voxels · %d nós ocultos · %.2f m em %.0f s na evolução",
                                  vox, hid, born, dur);  // distância bruta
                return std::string(sub);
            });
            writeReplayIndex(viewerDir);  // o visualizador já lista o snapshot novo
        }
    });
    std::fclose(log);
    std::fclose(bestLog);
    if (lineage) std::fclose(lineage);
    if (audit) std::fclose(audit);
    // População final inteira (um indivíduo por linha): para ver a VARIABILIDADE da
    // rodada, e não só o campeão (no AFPO, convivem bichos rápidos e caros com lentos e baratos).
    writePopulation(outDir + "/population.jsonl", evo.population());
    if (replays) writeReplayIndex(viewerDir);
    if (cfg.trackPerGen > 0 && evo.bestEver().robust >= 0.0)
        std::printf("\nMelhor de todos (recorde = média nas %d pistas de validação): %.3f m (nota de treino: %.3f; %d voxels). "
                    "Resultados em %s/\n", cfg.trackValidation, evo.bestEver().robust, evo.bestEver().fitness,
                    evo.bestEver().voxels, outDir.c_str());
    else if (cfg.robustRecordK > 0 && evo.bestEver().robust >= 0.0)
        std::printf("\nMelhor de todos (recorde robusto, média de %d notas da CPU): %.3f m (nota do avaliador: %.3f; %d voxels). "
                    "Resultados em %s/\n", cfg.robustRecordK, evo.bestEver().robust, evo.bestEver().fitness,
                    evo.bestEver().voxels, outDir.c_str());
    else
        std::printf("\nMelhor de todos: %.3f m (%d voxels). Resultados em %s/\n", evo.bestEver().fitness,
                    evo.bestEver().voxels, outDir.c_str());
    return 0;
}
