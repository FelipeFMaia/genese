# Estudo: o que o laboratório dos Xenobots faz e nós não

> Escrito em 2026-11-05, **antes** de implementar qualquer coisa. Objetivo: decidir, com base em fontes primárias, quais mudanças têm chance real de melhorar as formas das criaturas, e quais seriam perda de tempo.
>
> **Fontes lidas por inteiro (código-fonte, não resumos):**
> - `evosoro` (github.com/skriegman/evosoro): `networks.py`, `softbot.py`, `tools/mutation.py`, `tools/selection.py`, `tools/algorithms.py`, `tools/utils.py`, `base.py`, `examples/basic.py`, e trechos do motor Voxelyze em C++ (`VX_SimGA.cpp`, `VX_Environment.cpp`, `VXS_Voxel.cpp`, `VXS_BondInternal.cpp`, `read_write_voxelyze.py`).
> - `reconfigurable_organisms` (github.com/skriegman/reconfigurable_organisms): o código do artigo dos Xenobots (Kriegman et al., PNAS 2020), em especial `exp/Locomotion_pass1.py` e `exp/Locomotion_pass2.py`.
>
> **Artigos:**
> - Cheney, MacCurdy, Clune & Lipson, *Unshackling Evolution*, GECCO 2013 (texto completo).
> - Cheney, Bongard, SunSpiral & Lipson, *Scalable co-optimization of morphology and control in embodied machines*, J. R. Soc. Interface 2018 (arXiv 1706.06133, texto completo).

---

## 1. Correções na passagem de bastão (§5.4)

Lendo o código, encontrei dois erros no que tínhamos anotado:

| Anotado antes | O que o código realmente faz |
|---|---|
| "entradas normalizadas em [0, 1] (d medido a partir do canto)" | `normalize()` leva x, y, z para **[−1, 1]**, e `d` é a distância ao **centro**, também normalizada para [−1, 1]. Ou seja, as entradas são iguais às nossas. |
| "mutação pesada (5 nós, 10 ligações, …)" como se fosse a mutação normal | Essa mutação pesada **só acontece no nascimento** de um indivíduo aleatório. Na evolução, cada filho recebe **uma única** mutação, sorteada entre 6 tipos (adicionar nó, remover nó, adicionar ligação, remover ligação, trocar função, mudar um peso), e ela é repetida até o corpo mudar. |

Faltava também um ponto essencial (§2.4): o evosoro **exige corpos grandes**, com pelo menos 30% da grade ocupada no exemplo básico e de 25% a 50% nos Xenobots. Sem esse piso, "minimizar voxels" faria a evolução preferir criaturas minúsculas.

---

## 2. A receita deles, peça por peça

### 2.1 Escala e orçamento (a diferença mais gritante)

| | Grade | População × gerações | Avaliações por rodada | Rodadas |
|---|---|---|---|---|
| Cheney 2013 (as formas "animais": L-Walker, galope) | **10³** | 30 × 1.000 | **~30 mil** | 35 |
| Cheney 2018 | 5³ e **10³** | 50 × 5.000 (25 filhos por geração) | **~125 mil** | 30 |
| Xenobots, PNAS 2020 (`Locomotion_pass1`) | 8×8×7 | 50 × 2.000 | **~100 mil** | várias sementes |
| exemplo `basic.py` do evosoro | 6³ | 15 × 1.000 | ~15 mil | — |
| **Nós, rodada B (`zooB`)** | **6³** | MAP-Elites | **6 mil** | **1** |

Em linguagem simples: a gente pedia corpos de animal com **1/5 do tempo de evolução** do artigo mais barato e numa grade com **1/5 das células** (216 contra 1.000). O próprio Cheney 2013 diz que os ganhos grandes aparecem no começo da rodada, "enquanto explora novos tipos de locomoção", e depois ela se especializa.

### 2.2 Seleção: AFPO (idade + nota), não NEAT com espécies

- O evosoro não usa as espécies do NEAT. Usa **otimização de Pareto com idade** (AFPO, Schmidt & Lipson): um indivíduo só é eliminado se existir outro **pelo menos tão bom em todos** os objetivos: andar mais, ser mais jovem e (no exemplo básico) usar menos voxels e menos músculo.
- **Analogia:** é como um campeonato com categoria "estreante". Um recém-nascido fraco não é eliminado só porque o campeão veterano anda mais, já que ele vence o veterano no quesito idade. Isso dá tempo para ideias novas amadurecerem.
- Por geração: a população é clonada, cada clone é mutado (é a mesma população, sem cruzamento), entra **1 indivíduo totalmente aleatório**, e a seleção de Pareto corta de volta para o tamanho original.
- Um corpo inválido ou parado leva uma punição extra (conta como dominado por 2× a população).
- Cheney 2013, por outro lado, usou **CPPN-NEAT de verdade** (com espécies), igual ao nosso modo AG. Então AFPO não é obrigatório para ter boas formas.

### 2.3 Mutação "até o corpo mudar"

- `create_new_children_through_mutation`: o filho recebe uma mutação; se o corpo resultante for **idêntico** ao do pai, ou inválido, ela é desfeita e tentada de novo, até 1.500 vezes.
- **Por que importa:** numa CPPN, muitas mutações não mudam nada visível (um peso que mexe em algo abaixo do limiar). Avaliar esse filho é gastar 4 a 5 s de simulação para ver de novo o mesmo bicho. **Nós avaliamos esses clones hoje** (o cache de dedup do PROJETO_TECNICO §6.2 nunca foi implementado).
- A mutação de peso usa σ = 0,5 com peso limitado a [−1, 1]. A ligação nova nasce com peso ±0,1. O nó novo entra com peso 1 na saída e herda o peso antigo na entrada.

### 2.4 Validade do corpo

- `basic.py`: ≥ **30%** da grade ocupada e ≥ **10%** de músculo.
- Xenobots: ≥ **25%** (pass1) ou ≥ **50%** (pass2) e pelo menos 1 músculo.
- Nós: **≥ 4 voxels** (0,4% de 10³). Por isso o nosso mapa tinha muitas casas de corpos minúsculos.

### 2.5 CPPN

- Começa com **todas as entradas ligadas a todas as saídas com peso 0**. O indivíduo aleatório nasce de 5 (Xenobots: 10) adições de nó, 10 adições e 5 remoções de ligação, 100 trocas de função e 100 mudanças de peso. Resultado: uma rede inicial com ~5 a 10 nós ocultos. A nossa nasce com 0 a 3.
- Ativações: sin, |x|, −|x|, x², −x², √|x|, −√|x|. Saídas: 2/(1+e⁻ˣ)−1, com limiar 0. **A função das saídas também pode ser mutada.**
- Cheney 2013 usou outro conjunto (sin, sigmoide, gaussiana, linear). Ou seja, **o conjunto de ativações não parece ser decisivo**.
- Materiais: no evosoro, em árvore (`shape` → `muscleOrTissue` → tipo de músculo ou tipo de tecido). Em Cheney 2013, uma saída de presença e o argmax de 4 saídas de material, **igual ao nosso**.

### 2.6 Controle (o ritmo dos músculos)

| | Como sai a fase de cada músculo |
|---|---|
| Cheney 2013, `basic.py` | **Dois materiais de músculo em contrafase** (fase 0 ou 180°); nada contínuo |
| Xenobots pass1 | Uma **segunda CPPN, separada**, só para a fase |
| Cheney 2018 | **Segunda CPPN separada**; cada mutação mexe **ou** no corpo **ou** no controle, nunca nos dois |
| Nós | Uma saída de fase na **mesma** CPPN do corpo: toda mutação mexe nos dois ao mesmo tempo |

### 2.7 Física do Voxelyze, comparada com a nossa

| | Voxelyze (evosoro) | Nós |
|---|---|---|
| Voxel | 1 cm (Xenobots: 5 cm) | 10 cm |
| Mole / músculo | E = 5·10⁶ Pa | k = 4·10³ / 8·10³ N/m |
| **Rígido ÷ mole** | **100×** | 37× nas molas, mas **só ~3× de fato** (limitação do Jacobi, §4.1) |
| **Força do músculo** | Cheney 2013: 20% de volume (≈ ±6% linear). Xenobots e Cheney 2018: **±14% linear** (≈ ±48% de volume) | ±20% linear (+73% / −49% de volume); `zooB`: gene de 5% a 25% |
| Frequência | 4 Hz (`basic`), 2 a 5 Hz (Xenobots) | 2 Hz (gene de 0,5 a 4 Hz) |
| Atrito | μs = 1, μd = 0,5 | μs = 1, μd = 0,8 |
| Nota | deslocamento do centro de massa, em voxels, após 1 s de assentamento | deslocamento em metros, após 0,5 s |

Em números adimensionais (quanto o corpo cede ao próprio peso, ρ·g·L/E, e a frequência relativa à vibração natural do material), as duas físicas ficam **na mesma ordem de grandeza**. A nossa não é "outro mundo".

As diferenças reais estão em dois pontos:
1. **Nosso músculo é forte.** Mesmo o máximo da literatura (±14%) é mais fraco que o nosso ±20%. Isso bate com o que já tínhamos medido: com ±20%, metade do zoológico rola ou capota e a dinâmica fica caótica.
2. **Nosso osso é mole.** Em Cheney 2013, o trote "que lembra um cavalo a galope" usa material rígido como **osso nas pernas compridas**. Na nossa física, osso é só 3× mais duro que gelatina, então essa estratégia praticamente não existe para a evolução.

---

## 3. O que os artigos mostraram que funciona (com números)

### Cheney 2013
- CPPN-NEAT, 10³, 30 × 1.000, 35 rodadas.
- **Formas que surgiram:** L-Walker (corpo em "L" com dobradiça), Incher (lagarta-mede-palmo, "espinha afiada"), Push-Pull (perna traseira grande que empurra e "cabeça com pescoço mais fino", que eles dizem ser "surpreendentemente comum"), Jitter, Jumper e Wings. Mais raros: passada com pernas alternadas, uma "tromba" que puxa o corpo, e um trote "que lembra um cavalo a galope", com osso nas pernas.
- **Custos mudam o tipo de bicho.** A nota é multiplicada por (1 − custo ÷ custo máximo), com custo para voxels, para músculos ou para ligações entre voxels. Com custo, as categorias Jitter, Jumper e Wings aparecem; sem custo, **nenhuma delas aparece**. O desempenho final quase não muda (só o custo de músculo piora, p = 1,9·10⁻⁵).
- A codificação direta (um gene por voxel) **quase não melhora** em 1.000 gerações.
- Detalhe importante: **cada rodada converge para um tipo**. A variedade vem de 35 rodadas, não de uma só.

### Cheney 2018: proteção da inovação morfológica
- **O problema que eles identificam é exatamente o nosso.** Mudar o corpo quase sempre piora a criatura no curto prazo, porque o "cérebro" (as fases) foi ajustado para o corpo antigo. Por isso a evolução rejeita mudanças de corpo, e sem proteção **"mudanças grandes de morfologia somem depois da geração 50"**.
- **Solução:** o corpo e o controle ficam em CPPNs separadas, e cada mutação mexe em um dos dois. A "idade" é **zerada quando a mutação mexe no corpo**. A seleção usa Pareto entre nota e idade, então um corpo novo tem algumas gerações para o controle se readaptar.
- **Resultados em 10³** (30 rodadas):
  - **60,7 voxels** de distância com a proteção, contra 32,6 sem ela (p = 1,2·10⁻⁴). É quase o **dobro**.
  - Proteger o controle em vez do corpo não ajuda (35,4).
  - Em 5³: 32,0 contra 21,7. Sem proteção, a rodada praticamente para de melhorar da geração 1.000 à 5.000; com proteção, continua subindo. O número de "corpos campeões diferentes" ao longo da rodada passa de 10 para 24.
- Com controlador neural (mais difícil), vale zerar a idade **só quando a mutação muda mais de 20% dos voxels**.

---

## 4. Diagnóstico: por que as nossas formas são pobres

Do mais provável ao menos provável:

1. **Grade e orçamento** (§2.1): 6³ com 6 mil avaliações. Nenhum artigo de referência obteve formas "animais" nessas condições. **Isso é necessário, mas sozinho pode não bastar.**
2. **Corpo e ritmo presos na mesma CPPN, sem proteção** (§2.6, Cheney 2018): toda mudança de corpo chega com um ritmo desajustado e perde. No MAP-Elites isso é ainda pior, porque o filho precisa bater de primeira a elite da casa dele.
3. **Clones desperdiçados** (§2.3): uma fração das avaliações reavalia corpos idênticos. **Ainda não medimos quanto.**
4. **Sem piso de tamanho** (§2.4): corpos minúsculos ocupam espaço no mapa.
5. **Física:** músculo forte demais (rolar e capotar valem a pena) e osso mole demais (pernas rígidas não funcionam) (§2.7).
6. **Detalhes da CPPN** (ativações, saídas em árvore, pesos em [−1, 1]): Cheney 2013 conseguiu boas formas com um conjunto diferente do evosoro. **Provavelmente não é o que nos trava.** Não vale gastar um dia nisso.

---

## 5. O que eu recomendo (e o que não)

**Não** recomendo "copiar o evosoro inteiro". Parte da receita dele seria um retrocesso para nós: duas fases fixas no lugar da fase contínua, Python a 15 indivíduos por geração. E parte é detalhe sem evidência de efeito, como o conjunto de ativações.

**Recomendo, em ordem**, cada passo com um teste pequeno antes do próximo:

| # | Mudança | Evidência | Custo de implementação | Como testar barato |
|---|---|---|---|---|
| 1 | **Medir** a fração de mutações que não mudam o corpo em 10³ | §2.3 | minutos | só a CPPN, sem física: segundos |
| 2 | **Mutação até o corpo mudar** + **piso de tamanho** (ex.: ≥ 25% da grade, configurável) | evosoro; Xenobots | ~1 h | galeria + passo 1 de novo |
| 3 | **Separar corpo e ritmo** em duas CPPNs (mutação em um **ou** no outro) e **proteção da inovação morfológica** (idade zerada ao mudar o corpo; Pareto nota × idade) | Cheney 2018: ~2× em 10³ | ~meio dia | rodada curta em 10³ (~2 h) comparando com e sem proteção, mesmo orçamento |
| 4 | **Rodada noturna em 10³** com a melhor configuração: ~30 mil avaliações ≈ 10 h, o orçamento de **uma** rodada de Cheney 2013 | §2.1 | — | olhar as criaturas com você |

**Decisões que dependem de você:**
- **Força do músculo:** a literatura usa no máximo ±14% linear. Você gostou do ±20% (o "pé que finca"). Proposta: manter a força como **gene**, mas com teto em 14% (o valor dos Xenobots), para ficar comparável à literatura. Ou manter o teto em 25%. É uma escolha de projeto, não um bug.
- **Osso mole (física):** é o único caminho que vejo para "pernas compridas com osso", como o galope do Cheney. Exige mexer no solver (mais iterações só onde há material rígido, ou outra formulação). É trabalho de física, de 1 a 2 dias, e com risco. Sugiro deixar para **depois** de ver o resultado do passo 4.
- **Zoológico × AG:** Cheney 2013 e 2018 obtêm as formas com **AG**, rodando muitas vezes. O MAP-Elites dá variedade numa rodada só, mas cada filho compete com a elite pronta da casa (o problema 2 do §4, agravado). Proposta: validar as formas primeiro com o AG + proteção (o que os artigos fizeram) e só depois levar a proteção ao zoológico, por exemplo dando a cada corpo novo algumas tentativas de ajuste de ritmo antes de disputar a casa.

**Orçamento honesto:** em 10³, cada avaliação de 20 s custa 4 a 5 s por thread, o que dá ~3 mil avaliações por hora com 4 núcleos. **Uma noite ≈ uma rodada de Cheney 2013.** Cinco sementes para a estatística são cinco noites. Se o passo 4 der certo, a GPU (fase 2,5) deixa de ser opcional.
