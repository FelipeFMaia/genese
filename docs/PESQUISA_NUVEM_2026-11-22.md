# Pesquisa: como acelerar o processamento e quanto custa (22/11/2026)

> Pesquisa feita em 22/11/2026. Todos os preços foram consultados nessa data, salvo indicação.
> Legenda: **[medido]** = número nosso, do DIARIO; **[fonte]** = página citada; **[inferência]** = conta minha, sem medição;
> **[não confirmado]** = não consegui verificar numa fonte oficial ou atual.
> Nenhum código do projeto foi alterado.

---

## 0. Resumo em 6 linhas

1. **O dinheiro não é o problema.** Pelas estimativas, a carga inteira (550 a 700 mil avaliações) custa entre **R$ 0 e uns R$ 60** em qualquer opção razoável, e o dobro com ×2 sementes. O que custa caro é o **tempo de configuração** (2 a 4 h) e os riscos (determinismo, instância esquecida ligada).
2. **Descoberta técnica que muda a conta:** cada rodada lança só **25 blocos** (um por criatura). Processos diferentes **não** dividem a GPU ao mesmo tempo sem o **CUDA MPS** (eles se revezam). Numa GPU grande, sem MPS, uma rodada usa só 25 SMs e o resto fica parado. **Com o MPS, uma RTX 4090 faria ~70 aval./s; sem ele, ~11.** [inferência]
3. **Mais barato:** Kaggle grátis (2× T4). Uma rodada de ~10 h na 1050 levaria ~1 a 1,5 h numa T4, então **o limite de 12 h por sessão não obriga a escrever o "salvar e retomar"**. A carga cabe em 1 a 2 semanas da quota (~30 h/semana, número não oficial).
4. **Mais rápido:** RTX 4090 alugada (RunPod Community, US$ 0,34/h) **com MPS**: a carga inteira em ~2,5 a 3 h, por menos de R$ 10 de GPU (R$ 30 a 40 sem MPS, em ~15 h).
5. **Ângulo da CPU (resultados idênticos ao site):** uma VM spot com 90 vCPUs no Google Cloud (c3d-highcpu-90, ~US$ 0,77/h) faria ~24 aval./s em double, **bit a bit igual ao WASM**, por ~R$ 35, ou R$ 0 com os US$ 300 de crédito de teste. Dispensa a passada de confirmação na CPU.
6. **Antes de tudo:** um teste de 15 min (~R$ 2) numa 4090 alugada, para trocar as minhas estimativas por medidas e conferir se o float bate bit a bit entre arquiteturas (ver §4.1, há chance real de bater).

---

## 1. Câmbio usado

| Moeda | Taxa | Fonte e data |
|---|---|---|
| USD → BRL | **R$ 5,8889** (PTAX venda) | Banco Central, API PTAX, boletim de 19/11/2026 (20/11 foi feriado nacional): `https://olinda.bcb.gov.br/olinda/servico/PTAX/versao/v1/odata/CotacaoDolarPeriodo(...)`, consultada em 22/11/2026 |
| EUR → BRL | **R$ 6,5259** | BCE via Frankfurter (`https://api.frankfurter.dev/v1/latest?base=EUR`), data 20/11/2026 |
| IOF em compra internacional no cartão | **3,5%** | Decreto 12.499/2025, segundo a ARQ Finance (https://www.arqfinance.com/pt-BR/articles/aliquota-iof-compras-exterior-cartao), consultada em 22/11/2026 [não confirmado no Planalto] |
| Spread do banco sobre a PTAX | ~4% | **[não confirmado]**, varia por banco (cartões "globais" cobram menos) |

**Câmbio efetivo usado nas contas:** USD = 5,8889 × 1,035 × 1,04 ≈ **R$ 6,34**; EUR ≈ **R$ 7,02**. Os preços estão sem impostos locais do provedor; para clientes fora da UE, a Hetzner não deveria cobrar IVA europeu [não confirmado].

---

## 2. A carga e o modelo de desempenho

### 2.1 Fatos medidos (do DIARIO e do código)
- Uma avaliação = 20 s simulados, 10³, ~1.250 pontos, 48 mil sub-passos. [medido]
- GTX 1050 de notebook (5 SMs, Pascal, CC 6.1): **~1,6 avaliação/s no total**, saturando com 2 rodadas simultâneas (populações de 25). [medido]
- Memória compartilhada por bloco: ~47,9 KB em float (`gpu/gpu_eval.cu`: `2·1331·12 + 1000·16`). 256 threads por bloco. [medido no código]
- O kernel é lançado **uma vez por quadro**, com `db.b.n` = 25 blocos, e a thread da CPU dorme esperando (`cudaDeviceScheduleBlockingSync`). [código]
- Compilado com `--fmad=false`, sem `atomicAdd` em float (só um contador inteiro de regiões dos pés) e sem intrínsecas aproximadas (`rsqrtf`, `__expf` etc. não aparecem). [código, por grep]
- `CMakeLists.txt` fixa `CUDA_ARCHITECTURES 61` (só a 1050). **Para rodar em outra GPU é preciso compilar para a arquitetura dela** (75 para T4, 86 para 3090/A10/A4000/A5000, 89 para 4090/L4, 80 para A100, 90 para H100, 120 para 5090). Isso exige uma mudança de build, que **não** fiz.
- CPU (double, idêntica ao WASM): ~3,9 s por avaliação por núcleo no i5-7300HQ. [medido]

### 2.2 O ponto crítico: 25 blocos por rodada e o MPS
- Kernels de **processos diferentes** não rodam ao mesmo tempo na GPU: o driver os reveza (fatias de tempo). Só o **MPS** (Multi-Process Service, `nvidia-cuda-mps-control -d`) deixa vários processos ocuparem SMs diferentes ao mesmo tempo. Documentação: https://docs.nvidia.com/deploy/mps/ (consultada em 22/11/2026).
- Na 1050 isso quase não importa: 25 blocos já são mais do que os ~10 lugares (5 SMs × 2 blocos). O ganho com 2 rodadas veio, muito provavelmente, de esconder o tempo de CPU entre as gerações. [inferência]
- Numa GPU com 40 a 170 SMs, **uma rodada só enche 25 SMs**. Sem MPS, a vazão por GPU fica limitada a "uma rodada por vez", não importa o tamanho da placa. [inferência sólida, baseada no modelo de execução da CUDA]
- **MPS em contêiner:** no Vast.ai, o suporte diz que os contêineres "não são privilegiados", e usuários recomendam VMs para o MPS [fonte: fórum do Vast, citado na busca de 22/11; não confirmado em documentação oficial]. No RunPod, não achei nada específico. Iniciar o daemon dentro do próprio contêiner, como root e com o mesmo usuário dos processos, costuma funcionar, mas **precisa ser testado** (5 min). No Kaggle e no Colab, também não verificado.
- Alternativas ao MPS, se ele falhar: (a) uma máquina com **várias GPUs médias** (uma rodada por GPU, via `CUDA_VISIBLE_DEVICES`); (b) várias instâncias baratas em paralelo; (c) mudança de código: um processo avalia várias rodadas num único lançamento (os blocos de todas as rodadas juntos). A opção (c) muda código e fica fora deste relatório.

### 2.3 Fórmula de estimativa (inferência)
Hipótese: o kernel é limitado pela memória compartilhada e pela sincronização, e não pela quantidade de núcleos FP32. A largura de banda da memória compartilhada por SM e por ciclo é a mesma do Pascal ao Hopper (32 bancos × 4 bytes). Então a vazão escala com **nº de SMs × clock**.

- Da 1050: 1,6 / (5 SMs × 1,49 GHz) ≈ **0,215 aval./s por SM por GHz**, com 2 blocos por SM. O clock de 1,49 GHz é o boost nominal da 1050 de notebook [inferência: o clock real sob carga não foi medido].
- **GPU cheia (com MPS, ou rodadas suficientes):** R ≈ 0,215 × SMs × clock × o, com o = 1 se cabem ≥ 2 blocos de 48 KB por SM e o = 0,8 se cabe só 1 (T4 e P100, com 64 KB por SM).
- **Sem MPS (1 rodada por GPU):** cada bloco sozinho num SM; estimei que um bloco sozinho anda ~1,6× mais rápido do que dividindo o SM: T ≈ 3,9 s × (1,49 / clock) por criatura, e R ≈ 25 / T.
- **Incerteza: ±50%.** O kernel pode ter gargalos que mudam de arquitetura para arquitetura (latência de `__syncthreads`, registradores, clocks sob limite de potência de 70 W na T4 e na L4). **Por isso, o primeiro passo é medir.**

### 2.4 Tabela por GPU
Especificações: SMs e clocks de boost das fichas da NVIDIA (conhecidos; não reconsultados hoje, exceto a memória compartilhada). A memória compartilhada vem do *CUDA Programming Guide* v13.5, "Compute Capabilities" (https://docs.nvidia.com/cuda/cuda-programming-guide/05-appendices/compute-capabilities.html, atualizado em 31/10/2026, consultado em 22/11/2026) para CC 7.5 a 12.0. Para Pascal e Volta (CC 6.0, 6.1 e 7.0), a página atual não traz os valores; usei os das versões antigas do guia [não reconsultado].

| GPU | CC | SMs | Clock usado (GHz) | Mem. compart. por SM / por bloco (KB) | Blocos de 48 KB por SM | FP64 | **Aval./s sem MPS (1 rodada)** | **Aval./s GPU cheia** |
|---|---|---|---|---|---|---|---|---|
| GTX 1050 (local) | 6.1 | 5 | 1,49 | 96 / 48 | 2 | 1/32 | — | **1,6 [medido]** |
| T4 | 7.5 | 40 | 1,4 (sob 70 W) | 64 / 64 | 1 | 1/32 | 6,0 | 9,6 |
| Kaggle 2× T4 | 7.5 | 2×40 | 1,4 | 64 / 64 | 1 | 1/32 | 12 (1 rodada por GPU) | 19 |
| P100 | 6.0 | 56 | 1,3 | 64 / 48 | 1 | **1/2** | 5,6 | 12,5 |
| V100 | 7.0 | 80 | 1,4 | 96 / 96 | 2 | **1/2** | 6,0 | 24 |
| L4 | 8.9 | 58 | 1,8 (sob 72 W) | 100 / 99 | 2 | 1/64 | 7,7 | 22 |
| A10 | 8.6 | 72 | 1,6 | 100 / 99 | 2 | 1/64 | 6,9 | 25 |
| RTX A4000 | 8.6 | 48 | 1,5 | 100 / 99 | 2 | 1/64 | 6,5 | 15,5 |
| RTX A5000 | 8.6 | 64 | 1,7 | 100 / 99 | 2 | 1/64 | 7,3 | 23 |
| RTX 3060 | 8.6 | 28 | 1,8 | 100 / 99 | 2 | 1/64 | 7,7 | 11 |
| RTX 3090 | 8.6 | 82 | 1,8 | 100 / 99 | 2 | 1/64 | 7,7 | 32 |
| RTX 4090 | 8.9 | 128 | 2,6 | 100 / 99 | 2 | 1/64 | **11,2** | **72** |
| RTX 5090 | 12.0 | 170 | 2,6 | 100 / 99 | 2 | 1/64 | 11,2 | 95 [incerto] |
| A100 | 8.0 | 108 | 1,41 | 164 / 163 | 3 | **1/2** | 6,1 | 33 |
| H100 PCIe | 9.0 | 114 | 1,76 | 228 / 227 | 4 | **1/2** | 7,6 | 43 |
| H100 SXM | 9.0 | 132 | 1,98 | 228 / 227 | 4 | **1/2** | 8,5 | 56 |

Todas as colunas de aval./s, exceto a da 1050, são **[inferência]**. Para encher a GPU sem MPS, seriam necessárias ~(SMs × blocos por SM)/25 rodadas simultâneas: ~10 na 4090, ~9 na A100, ~2 na T4. A carga planejada tem ~20 a 25 rodadas (≈ 28,8 mil avaliações por rodada de 10 h na 1050 [inferência a partir de 0,8 aval./s por rodada]), então há rodadas suficientes.

**Conclusão da tabela:** sem MPS, qualquer GPU com ≥ 25 SMs dá ~6 a 11 aval./s por rodada, e o que importa é o clock (a 4090 é a mais rápida). Com MPS, o tamanho da placa passa a importar e a 4090 é, de longe, a melhor por real gasto.

### 2.5 Grades maiores (12³, 14³) com mais memória compartilhada (inferência pela fórmula do código)

| Configuração | Pontos | Memória por bloco | Cabe em |
|---|---|---|---|
| 10³ float (atual) | 1.331 | ~47,9 KB | todas |
| 12³ float | 2.197 | 2·2197·12 + 1728·16 ≈ 80 KB | Ampere/Ada/Blackwell (99 KB, 1 bloco/SM), V100 (96), A100 (2/SM), H100 (2/SM) |
| 14³ float | 3.375 | ≈ 125 KB | só A100 (163) e H100 (227) |
| 10³ **double** | 1.331 | 2·1331·24 + 16.000 ≈ 80 KB | V100 (1/SM), A100 (2/SM), H100 (2/SM); 4090/3090 cabem, mas o FP64 é 1/64 |
| 12³ double | 2.197 | ≈ 133 KB | A100, H100 |
| 14³ double | 3.375 | ≈ 206 KB | só H100 |

Para passar de 48 KB é preciso pedir a memória extra com `cudaFuncSetAttribute(..., cudaFuncAttributeMaxDynamicSharedMemorySize, ...)` e tirar a trava `shm > 48*1024` do `gpu_eval.cu`. É uma mudança pequena de código, mas é mudança (não feita). O custo por avaliação cresce mais ou menos com o nº de pontos (12³ ≈ 1,65× e 14³ ≈ 2,5× mais caro) [inferência].

---

## 3. Caminho em precisão dupla (double na GPU)

- **P100 não resolve.** O FP64 é rápido (1/2), mas a memória compartilhada por bloco é de 48 KB (CC 6.0), e a criatura em double precisa de ~80 KB. **V100, A100 e H100** cabem. [inferência, a partir das especificações]
- **Vantagem:** a versão double já bate bit a bit com a CPU (na 1050, com grades menores). Com `--fmad=false` e só operações IEEE (+, −, ×, ÷ e √ com arredondamento correto), o resultado não deve depender da arquitetura. Se bater numa A100 também, **a GPU daria o mesmo resultado do site**, e a passada de confirmação na CPU deixaria de ser necessária. [inferência; precisa do teste de hash]
- **Custo estimado:** o double dobra o tráfego da memória compartilhada e, nas GPUs de FP64 rápido, as operações custam o dobro → ~0,4 a 0,6× a vazão em float. A100 em double: ~16 aval./s com MPS; V100: ~9 aval./s (1 bloco por SM). [inferência]
- **Preço:** a A100 SXM4 no Vast sai por mediana de US$ 0,85/h e mínimo de US$ 0,40/h. A **V100 no Vast custa US$ 0,07 a 0,15/h** (mediana US$ 0,15), o que a torna uma opção curiosa e baratíssima para double, mas com hosts pequenos e de confiabilidade variável. Fonte: API pública do Vast (`console.vast.ai/api/v0/bundles`), consultada em 22/11/2026.
- **Veredito:** vale como **teste** (meio dia de código para a memória dinâmica > 48 KB, mais o teste de hash). Mas a CPU em nuvem (§5) entrega o mesmo benefício (resultado idêntico ao site) **sem nenhuma mudança de código** e com custo parecido. Para a entrega de dezembro, a CPU é o caminho de menor risco para a precisão dupla.

---

## 4. Riscos

### 4.1 Determinismo entre GPUs diferentes
- **Regra segura:** todos os braços de um experimento rodam no **mesmo modelo de GPU**, com o mesmo binário e o mesmo driver. Os resultados da 1050 e os da nuvem só se comparam estatisticamente, nunca rodada a rodada.
- **Boa notícia [inferência a verificar]:** o kernel float usa `--fmad=false`, não tem `atomicAdd` em float nem intrínsecas aproximadas, e soma as molas em ordem fixa (CSR). Isso sugere que o float também pode ser **bit a bit igual entre arquiteturas** (1050, T4, 4090...). Teste: rodar o mesmo genoma na 1050 e na GPU alugada e comparar o hash. Se bater, a regra acima fica mais leve. Cuidado: `nvcc` de versões diferentes pode gerar código diferente; use a mesma versão da CUDA (12.x).
- O float continua ≠ CPU/WASM (~4% de erro médio, até 28%; medido). Mantenha `confirmar_cpu.py` no fim de cada rodada, e lembre que ele **consome CPU da máquina alugada**: alugue com ≥ 8 vCPUs.

### 4.2 Interrupção (spot/interruptível)
- Vast "interruptible", GCP Spot e AWS Spot podem ser derrubados a qualquer momento. Sem "salvar e retomar", perde-se a rodada em andamento. Como, numa máquina rápida, uma rodada leva ~0,5 a 1,5 h, a perda máxima é pequena. A fila (`experiments/fila.sh`) já pula rodadas com `log.csv` pronto; **mas uma rodada interrompida deixa uma pasta parcial**, que precisa ser apagada antes de relançar.
- RunPod Community e Vast "on-demand" não são spot, mas o host é de terceiros e pode cair. O RunPod Secure Cloud é mais confiável (US$ 0,89/h na 4090).

### 4.3 Tempo de configuração
- ~1 a 2 h na primeira vez: conta, crédito, imagem com CUDA, compilar (para a arquitetura certa), testar o MPS, copiar dados. Kaggle: mais ~1 h para montar o notebook (compilar de um *dataset* com o código e escrever as saídas em `/kaggle/working`).
- No Kaggle e no Colab, a existência do `nvcc` na imagem padrão **não foi confirmada** nesta pesquisa (é muito provável, porque as imagens trazem a CUDA). Se faltar, dá para instalar o toolkit por `apt`/`conda` em ~5 min a cada sessão.

### 4.4 Cobrança
- **Instância esquecida ligada:** é o maior risco financeiro. A 4090 do RunPod custa R$ 52 por semana ligada; o AX162 da Hetzner, R$ 4.300 por mês. Medidas: crédito **pré-pago** pequeno (RunPod e Vast funcionam assim: ao zerar, param); no script, terminar com `runpodctl stop pod $RUNPOD_POD_ID` (ou o equivalente) depois da última rodada; alarme no celular.
- **Disco parado também cobra:** volume do RunPod a US$ 0,20/GB/mês com o pod parado; no Vast, o armazenamento continua cobrando até **destruir** a instância (não basta parar).
- **Taxas fixas:** o Hetzner AX162 tem **taxa de instalação de € 304**, o que inviabiliza aluguel curto. A nuvem da Hetzner (CCX) não tem taxa.
- **Google Cloud:** o teste grátis não deixa usar GPU nem pedir aumento de quota; para isso, é preciso ativar a conta paga (o crédito restante continua valendo até 90 dias do cadastro). Depois de ativada, o cartão é cobrado do que passar do crédito: configure um **alerta de orçamento**.

---

## 5. Tabela das opções

Data de consulta de todos os preços: **22/11/2026**. R$ pelo câmbio efetivo (§1).

### 5.1 Grátis

| Opção | Hardware | Quota grátis | Limite de sessão | Facilidade | Confiabilidade | Fonte |
|---|---|---|---|---|---|---|
| **Kaggle Notebooks** | 2× T4 (16 GB cada); a P100 teria sido retirada em 15/09/2026 [não confirmado] | ~30 h de GPU/semana (número de usuários; a doc não publica, aparece nas configurações da conta) | 12 h (CPU/GPU) | Notebook; sem SSH; execução em segundo plano ("Save & Run All"); `nvcc` provável [não confirmado] | Boa dentro da sessão; quota flutua | https://gpuperhour.com/blog/free-cloud-gpus-and-credits (21/09/2026); https://docs.nvidia.com/datascience/deployment/latest/platforms/kaggle/ ; AIMultiple (P100) |
| **Colab grátis** | GPU não garantida (normalmente T4) | não publicada | até 12 h; derruba se ocioso | Notebook; SSH proibido sem saldo pago | Baixa (pode não ter GPU) | FAQ do Colab, https://research.google.com/colaboratory/faq.html ; gpuperhour (21/09/2026) |
| **Lightning AI (Free)** | T4, L4, L40S... | 5 créditos no cadastro + 25 com cartão (~50 h em máquinas interruptíveis, segundo a página); expiram em 12 meses | T4/L4 sem limite; A100/H100 com 4 h; Studio reinicia a cada 4 h | Studio com terminal; SSH listado [não confirmado no Free] | Interruptível | https://lightning.ai/pricing |
| **Paperspace Gradient Free** | M4000 (Maxwell, 13 SMs) | — | 6 h | Notebook | Disponibilidade não testada | gpuperhour (verificado lá em 13/07/2026) |
| **Google Cloud, teste** | só CPU (sem GPU no teste) | US$ 300 por 90 dias | — | VM completa, SSH, Docker | Spot interrompível | https://docs.cloud.google.com/free/docs/free-cloud-features |
| Modal Starter | GPUs serverless | US$ 30/mês | — | Só código Python serverless (exige adaptar) | Boa | gpuperhour (21/09/2026) |
| Azure for Students | — | US$ 100 por 12 meses, sem cartão | — | VM | GPU não garantida [não confirmado] | gpuperhour (21/09/2026) |

### 5.2 GPU paga

| Opção | GPU | US$/h | R$/h | Cobrança | Docker / SSH / nvcc | Interrompível? | Fonte |
|---|---|---|---|---|---|---|---|
| RunPod Community | RTX 4090 | 0,34 | 2,16 | por segundo, pré-pago | Docker (imagens CUDA prontas, com `nvcc` na imagem "devel"), SSH, Jupyter | não (host de terceiros) | https://www.runpod.io/pricing (página "atualizada em 12/11/2026") |
| RunPod Community | RTX 3090 / A5000 / L4 | 0,22 / 0,16 / 0,44 | 1,39 / 1,01 / 2,79 | idem | idem | não | idem |
| RunPod Community | A100 PCIe / SXM | 1,19 / 1,39 | 7,54 / 8,81 | idem | idem | não | idem |
| RunPod Community | H100 PCIe / SXM | 1,99 / 2,69 | 12,6 / 17,1 | idem | idem | não | idem |
| RunPod Secure | RTX 4090 | 0,89 | 5,64 | idem | idem | não (datacenter) | idem |
| **Vast.ai** (mercado), on-demand, mediana (mín.) | RTX 4090 | 0,46 (0,34) | 2,90 | por segundo, pré-pago | Docker, SSH; MPS duvidoso em contêiner | on-demand: não; "interruptible": sim, ~30 a 50% mais barato | API pública `console.vast.ai/api/v0/bundles`, 64 ofertas, 22/11/2026 |
| Vast.ai | RTX 3090 | 0,19 (0,095) | 1,21 | idem | idem | idem | idem (64 ofertas) |
| Vast.ai | RTX 3060 | 0,071 (0,049) | 0,45 | idem | idem | idem | idem (48 ofertas) |
| Vast.ai | RTX 5090 | 0,61 (0,33) | 3,84 | idem | idem | idem | idem |
| Vast.ai | A4000 / A5000 | 0,11 / 0,22 | 0,69 / 1,37 | idem | idem | idem | idem |
| Vast.ai | T4 / L4 / P100 | 0,24 / 0,34 / 0,10 | 1,50 / 2,14 / 0,64 | idem | idem | idem | idem (poucas ofertas: 6, 14 e 5) |
| Vast.ai | V100 | 0,15 (0,07) | 0,93 | idem | idem | idem | idem (16 ofertas) |
| Vast.ai | A100 PCIe / SXM4 | 0,63 / 0,85 (0,36 / 0,40) | 3,99 / 5,36 | idem | idem | idem | idem (14 e 20 ofertas) |
| Vast.ai | H100 SXM | 1,43 a 4,60 | 9 a 29 | idem | idem | idem | idem (só 3 ofertas) |
| Lambda | A10 / A100 40 GB / H100 PCIe | 1,29 / 1,99 / 3,79 | 8,2 / 12,6 / 24,0 | por instância | VM com SSH; Lambda Stack (CUDA) | não | https://lambda.com/pricing (sem data na página) |
| TensorDock | RTX 4090 / A100 SXM4 / H100 SXM5 | ~0,35 / desde 1,80 / desde 2,25 | 2,2 / 11,4 / 14,3 | por segundo | VM, SSH | não | https://tensordock.com/cloud-gpus (sem data) [não confirmado hoje] |
| Paperspace (DigitalOcean) | A4000 / A6000 / H100 | 0,76 / 1,89 / 5,95 | 4,8 / 12,0 / 37,7 | por hora | VM/notebook | não | https://paperspace.com/pricing via busca; preços oscilaram em 2026 (CostBench) [não confirmado] |
| Colab Pro / pague pelo uso | T4 / L4 / A100 | US$ 9,99 por 100 unidades; T4 ≈ 1,19 un./h (≈ 0,12/h), L4 ≈ 1,71, A100 ≈ 5,4 | T4 ≈ 0,75 | por unidade | Notebook; SSH só com saldo pago | sessão pode cair | McCormick (unidades medidas em 10/03/2026); preço da gpuperhour (21/09/2026) [não confirmado no Google] |
| Lightning (pago) | T4 / L4 / A100 / H100 | 0,55 / 0,79 / 2,19 / 5,45 | 3,5 / 5,0 / 13,9 / 34,6 | por uso | Studio | opção interruptível | https://lightning.ai/pricing |
| Google Cloud / AWS spot com GPU | T4, L4, A100... | **[não confirmado]**: a página de preços spot do GCP é grande demais para a ferramenta, e não achei número atual confiável | — | por segundo | VM completa | sim | https://cloud.google.com/spot-vms/pricing |

### 5.3 CPU paga (double, idêntico ao site)
Estimativa de vazão [inferência]: o i5-7300HQ tem 1.944 pontos em *single thread* no PassMark, contra 2.988 do EPYC 9454P (Zen 4) e 4.144 do Ryzen 9 7950X3D (https://www.cpubenchmark.net, valores "as of 22/11/2026"). Isso dá **~2,0 a 2,5 s por avaliação por núcleo** num servidor Zen 4, ou ~1,8 s no 7950X3D, e +20% com SMT (2 threads por núcleo). Por vCPU (= 1 thread de SMT): ~0,27 aval./s.

| Opção | Núcleos | Preço | R$/h | Aval./s (estimado) | Taxa fixa | Interrompível? | Fonte |
|---|---|---|---|---|---|---|---|
| **GCP Spot c3d-highcpu-90** | 90 vCPU (45 núcleos AMD Genoa) | US$ 0,768/h (us-central1); sob demanda, US$ 3,36 | 4,87 | ~24 | — | sim | https://www.devzero.io/instances/gcp/c3d-highcpu-90 (agregador, sem data) [não confirmado no Google]; holori dá US$ 0,75 |
| GCP Spot c2d-highcpu-112 | 112 vCPU (Milan) | US$ 0,92 a 1,41/h, conforme a fonte | 5,8 a 8,9 | ~26 | — | sim | holori, vantage, sparecores (via busca) [não confirmado] |
| AWS Spot c7a.24xlarge | 96 vCPU (Genoa, **sem SMT**: 96 núcleos) | US$ 1,15 a 2,3/h, conforme a fonte; sob demanda, US$ 4,93 | 7,3 a 14,6 | ~40 | — | sim | https://instances.vantage.sh/aws/ec2/c7a.24xlarge e holori [não confirmado; data não informada] |
| Hetzner Cloud CCX63 | 48 vCPU dedicadas (AMD) | € 1,1626/h (teto de € 725/mês) | 8,17 | ~13 | nenhuma | não | https://www.hetzner.com/cloud/general-purpose/ (22/11/2026). Conta nova pode precisar pedir aumento de limite [não confirmado] |
| Hetzner AX162 (dedicado) | EPYC 9454P, 48 núcleos / 96 threads | € 0,984/h ou € 614/mês | 6,91 | ~26 | **€ 304 de instalação** | não | https://www.hetzner.com/dedicated-rootserver/ax162/ (22/11/2026) |
| Hetzner AX102 | Ryzen 9 7950X3D, 16 núcleos | € 0,415/h (desde € 159/mês) | 2,92 | ~10 | € 129 de instalação | não | https://www.hetzner.com/dedicated-rootserver/matrix-ax/ |
| Hetzner leilão | variado | desde € 78,70/mês | — | — | sem taxa [não confirmado] | não | https://www.hetzner.com/dedicated-rootserver/ |
| OVHcloud | até 384 núcleos (Scale 2026) | só preço mensal | — | — | — | — | Repreço de 02/03/2026; **[não confirmado]**, sem preço por hora encontrado |
| RunPod CPU Pods | — | **[não confirmado]**, não aparecem na página de preços | — | — | — | — | — |

---

## 6. Estimativa de custo para a carga

Carga: **550 a 700 mil avaliações** (uso o meio, 625 mil, e mostro a faixa); ×2 sementes = **1,25 milhão**.
Conta: horas = avaliações ÷ (aval./s × 3.600); custo = horas × preço/h (+ taxa fixa) × câmbio efetivo.
**As vazões são inferências (±50%)**; os preços são os das tabelas acima.

| Opção | Aval./s | Horas (625 mil) | Custo (625 mil) | Faixa 550–700 mil | ×2 sementes (1,25 milhão) |
|---|---|---|---|---|---|
| **Kaggle 2× T4, uma rodada por GPU (sem MPS)** | 12 | 625.000 / (12 × 3.600) = **14,5 h** | **R$ 0** | 12,7 a 16,2 h | 29 h ≈ 1 semana de quota (2 se a quota for menor) |
| Kaggle 2× T4 com MPS | 19 | 9,0 h | R$ 0 | 8 a 10 h | 18 h |
| **RunPod 4090 Community com MPS** | 72 | 625.000 / (72 × 3.600) = **2,4 h** | 2,4 × 0,34 = US$ 0,82 → **R$ 5** | R$ 5 a 6 | 4,8 h, R$ 10 |
| RunPod 4090 Community sem MPS | 11,2 | 15,5 h | 15,5 × 0,34 = US$ 5,3 → **R$ 33** | R$ 29 a 37 | 31 h, R$ 67 |
| Vast RTX 3090 sem MPS (mediana) | 7,7 | 22,5 h (ou 7,5 h de relógio com 3 instâncias em paralelo) | US$ 4,3 → R$ 27 | R$ 24 a 31 | R$ 55 |
| Vast RTX 3060 sem MPS (mediana) | 7,7 | 22,5 h | US$ 1,6 → R$ 10 | R$ 9 a 11 | R$ 20 |
| Vast A100 SXM4, **double**, com MPS | ~16 | 10,9 h | US$ 9,2 → R$ 58 | R$ 51 a 65 | R$ 116 |
| Vast V100, double | ~9 | 19,3 h | US$ 2,8 → R$ 18 | R$ 16 a 20 | R$ 36 |
| **GCP Spot c3d-highcpu-90 (CPU, double)** | ~24 | 625.000 / (24 × 3.600) = **7,2 h** | 7,2 × 0,768 = US$ 5,6 → **R$ 35** (R$ 0 com o crédito de teste) | R$ 31 a 39 | 14,5 h, R$ 70 |
| Hetzner CCX63 (CPU) | ~13 | 13,6 h | € 15,8 → R$ 111 | R$ 97 a 124 | R$ 222 |
| Hetzner AX162 (CPU) | ~26 | 6,8 h | € 6,7 + € 304 = € 311 → **R$ 2.180** | — | R$ 2.230 (só compensa num mês inteiro) |
| GTX 1050 local | 1,6 [medido] | 109 h ≈ 4,5 dias | R$ 0 (energia) | 4 a 5 dias | 9 dias |

**Custos extras não incluídos:** horas de configuração e teste (~1 h de máquina, R$ 2 a 5); a confirmação na CPU (precisa de vCPUs na mesma máquina); armazenamento (~30 MB por rodada, desprezível); depósito mínimo pré-pago do RunPod e do Vast (provavelmente US$ 5 a 10, **[não confirmado]**), que fica como saldo.

---

## 7. Recomendação

1. **Mais barato: Kaggle grátis (2× T4).** Custa R$ 0 e cabe na quota em 1 a 2 semanas, mesmo com ×2 sementes. O ponto que muda tudo: numa T4, uma rodada leva ~1 a 1,5 h (e não 10 h), então **cabem várias rodadas numa sessão de 12 h sem precisar do "salvar e retomar"**. Contras: ~30 h por semana (número não oficial), notebook sem SSH, `nvcc` a confirmar, e dá trabalho montar o fluxo (código num *dataset*, saídas em `/kaggle/working`).
2. **Mais rápido: RTX 4090 no RunPod Community (US$ 0,34/h) com MPS.** A carga inteira leva ~2,5 a 3 h e custa < R$ 10 (R$ 30 a 40 se o MPS não funcionar, em ~15 h). Mesmo que as estimativas errem por 3×, continua abaixo de R$ 100. Com SSH e Docker, é o fluxo mais parecido com o da máquina local (`fila.sh` funciona igual).
3. **Mais rigoroso (idêntico ao site): CPU no Google Cloud Spot (c3d-highcpu-90).** ~R$ 35 (ou R$ 0 com o crédito de US$ 300), ~7 h, double, **sem divergência float × CPU e sem passada de confirmação**. Ponto a verificar: a quota de vCPUs de uma conta nova (no teste, não dá para pedir aumento; talvez seja preciso ativar a conta paga, mantendo o crédito).
4. **Vale pagar?** Sim, e pouco. A diferença entre o Kaggle grátis e o RunPod é de ~R$ 10 a 40 e troca **1 a 2 semanas de calendário** (com a apresentação em dezembro) por **uma tarde**. Sugestão: reservar um teto de **R$ 100** (US$ 15 de crédito pré-pago) e usar o Kaggle em paralelo para as sementes extras.
5. **Não vale:** Hetzner dedicado (taxa de instalação), Lambda/Paperspace/Lightning pagos (2 a 5× mais caros pela mesma vazão), H100 (com 25 blocos por rodada, não compensa sobre a 4090) e A100 em float (paga-se por SMs que ficam parados).

**Ordem prática sugerida:** (a) teste de 15 min no RunPod 4090: compila, mede aval./s com 1 rodada e com 10 rodadas + MPS, e compara o hash float com o da 1050; (b) se o MPS funcionar, roda toda a campanha lá; (c) se a ideia do double/CPU idêntico ao site interessar, uma rodada de teste na GCP Spot para medir a vazão real em CPU.

---

## 8. Passo a passo mínimo (RunPod RTX 4090 com MPS)

> Comandos de referência; conferir os nomes exatos na interface. Nada disso foi executado.

1. **Conta e crédito:** criar a conta no runpod.io, colocar **US$ 15** de crédito pré-pago (sem recarga automática). Cadastrar a chave SSH pública.
2. **Pod:** Deploy → GPU **RTX 4090**, Community Cloud, 1 GPU, template oficial com CUDA 12.x **devel** (precisa do `nvcc`), disco de contêiner de 20 GB, sem volume de rede (evita cobrança parada). Conferir se o pod tem ≥ 8 vCPUs (para a confirmação na CPU).
3. **Código:** `ssh root@<ip> -p <porta>`, depois `apt-get install -y cmake g++ python3` (se faltar) e `git clone` do repositório (ou `scp` de um `.tar.gz`).
4. **Compilar para a 4090:** a build fixa `CUDA_ARCHITECTURES 61`; é preciso compilar com 89 (por exemplo, trocar para `"61;75;86;89"` numa variável do CMake). **É uma mudança de código/build, a fazer pelo Coder**, que também pode mudar `-arch=sm_61` no `gpu/build.sh`. Depois: `cmake -B build-cuda ... && cmake --build build-cuda -j`.
5. **Teste de identidade:** rodar um genoma conhecido e comparar o hash/nota float com o da 1050 (ver §4.1). Anotar o resultado no DIARIO.
6. **MPS:**
   ```bash
   export CUDA_MPS_PIPE_DIRECTORY=/tmp/mps-pipe CUDA_MPS_LOG_DIRECTORY=/tmp/mps-log
   mkdir -p $CUDA_MPS_PIPE_DIRECTORY $CUDA_MPS_LOG_DIRECTORY
   nvidia-cuda-mps-control -d          # sobe o daemon
   ```
   Teste: 1 rodada curta sozinha, depois 10 simultâneas (`experiments/fila.sh jobs.txt 10`), e comparar as aval./s no `log.csv`. Se 10 rodadas não ficarem bem mais rápidas que 1, o MPS não pegou (ver `nvidia-smi`, que deve mostrar o processo `nvidia-cuda-mps-server`).
7. **Campanha:** `nohup experiments/fila.sh experiments/<jobs>.txt 10 &` (com P ≈ 10). Todos os braços de cada experimento na mesma 4090.
8. **Desligar sozinho:** no fim do arquivo de jobs, `BARRIER` e uma linha que copie os resultados e chame `runpodctl stop pod $RUNPOD_POD_ID` (ou `runpodctl remove pod`, para apagar o disco). Copiar `runs/` para casa: `rsync -avz -e "ssh -p <porta>" root@<ip>:~/<repo>/runs/ runs/`.
9. **Conferir no painel** que o pod está *terminated* e o saldo parou de cair. Ao terminar: `echo quit | nvidia-cuda-mps-control`.

---

## 9. O que não consegui confirmar
- A quota semanal oficial do Kaggle, se a P100 ainda existe, se 2× T4 conta em dobro na quota e se o `nvcc` vem na imagem.
- Preços spot oficiais do GCP e da AWS (só agregadores, sem data); spot de GPU no GCP/AWS.
- Se o MPS funciona dentro dos contêineres do RunPod, do Vast e do Kaggle.
- Preços atuais da TensorDock, da Paperspace e da OVH; CPU Pods do RunPod; depósitos mínimos.
- O clock real da 1050 sob carga (afeta toda a extrapolação) e, principalmente, **todas as vazões da §2.4, que são inferências**: o teste de 15 min do §7 resolve isso.
