# Proposta do passo 5: proteger as mudanças de corpo (Cheney 2018)

> Escrita na madrugada de 6/11 para decidirmos juntos de manhã. **Nada disto foi implementado ainda.**

## 1. O problema, em uma frase

Quando uma mutação muda o corpo, o ritmo dos músculos (que foi afinado para o corpo antigo) fica desajustado. O filho quase sempre anda pior **no começo**, e a seleção o descarta antes que o ritmo se reajuste. Por isso as formas param de mudar cedo. Cheney et al. (2018) mostraram que, sem proteção, mudanças grandes de corpo somem depois da geração 50.

**Sinal disso nas nossas rodadas da noite:** a `noite1` ficou presa num rolador em cunha (17,5 m) desde a geração 9. A `noite2gpu` está num "trenó de osso" (18,4 m) desde a geração ~38. Em ambas, o melhor quase não muda de forma.

## 2. O que Cheney 2018 fez, exatamente

| Peça | Como é |
|---|---|
| Genoma | **duas CPPNs separadas**: uma para o corpo (presença e material) e outra para o controle (a fase de cada músculo) |
| Mutação | 50% de chance de mexer **ou** no corpo **ou** no controle, **nunca nos dois** |
| Seleção | **AFPO** (Schmidt & Lipson): Pareto entre **nota** (↑) e **idade** (↓). Um indivíduo só é eliminado se outro for pelo menos tão bom nas duas coisas |
| A proteção | a "idade" é **zerada quando a mutação muda o corpo**. Assim, um corpo novo concorre como "estreante" até o ritmo se ajustar |
| População | 25 pais + 25 filhos por geração, sem cruzamento, 5.000 gerações |
| Resultado em 10³ | **60,7 contra 32,6 voxels** de distância (p = 1,2·10⁻⁴); proteger o controle em vez do corpo **não** ajuda (35,4) |

## 3. Como isso se encaixa no nosso código

O que já temos e serve:
- a CPPN e a mutação pequena que repete até mudar (passo 2), que se aplicam a cada CPPN separadamente;
- a física com osso (passo 3) e a GPU (passo 3b), que deixa o teste viável: ~0,8 s por avaliação.

O que muda:
1. **Genoma:** `Genome` vira um par (CPPN do corpo, CPPN do ritmo), mais os genes globais (frequência e força, do lado do ritmo). As saídas se dividem: a do corpo dá presença e materiais; a do ritmo dá a fase.
2. **Mutação:** sorteio 50/50 entre "corpo" e "ritmo". A de corpo repete até o **corpo** mudar; a de ritmo repete até a **fase** ou os genes globais mudarem.
3. **Seleção:** um novo modo `--selection afpo`, ao lado do AG atual (NEAT com espécies), que continua existindo.

## 4. Decisões que são suas

**(a) Os operadores do professor no modo AFPO.** O AFPO não tem espécies, então precisamos adaptar:
- *predação randômica:* o AFPO já insere 1 indivíduo aleatório por geração (é a mesma ideia);
- *predação por síntese:* o pior da frente de Pareto recebe o genoma "consenso" (como hoje);
- *mutação variável:* mais mutações seguidas por filho quando estagna (como hoje);
- *genocídio:* reinicia todos, menos os 5 melhores (como hoje).

Proposta: manter os quatro, ligáveis um por um, como já é.

**(b) Qual comparação rodar.** A pergunta científica é "a proteção ajuda?". Proposta, com o mesmo orçamento por braço:

| Braço | Seleção | Idade zera ao mudar o corpo? |
|---|---|---|
| A | AFPO | **não** (idade normal: gerações desde o ancestral aleatório) |
| B | AFPO | **sim** (proteção de Cheney 2018) |
| (referência) | o AG atual (`noite2gpu`) | — |

Orçamento: ~7.500 avaliações por rodada (≈ 1,7 h na GPU). Com 3 sementes por braço, A e B cabem numa noite (~10 h).

**(c) Custo de tamanho e de músculo (achado da madrugada).** Depois do segundo genocídio, o campeão da `noite1` virou um **cubo maciço de músculo com a grade inteira** (999 voxels, 22,5 m). Sem custo, o maior bloco de músculo vence. Opções:
- como o evosoro: **"menos voxels" como terceiro objetivo** do Pareto (natural no AFPO);
- como Cheney 2013: **nota × (1 − voxels ÷ 1000)** ou × (1 − músculos ÷ 1000). Com isso, surgiram tipos de bicho que não aparecem sem custo (Jitter, Jumper, Wings).
Proposta: o terceiro objetivo do evosoro, já que vamos usar Pareto.

**(d) Tamanho da população.** Cheney usa 25 + 25. A nossa `noite2gpu` usa 50. Proposta: 25 + 25, como no artigo.

## 5. Custo de implementação

Cerca de meio dia: o genoma duplo, as mutações separadas, o AFPO, os testes (determinismo, Pareto correto em casos conhecidos e "idade zera só quando o corpo muda") e a galeria para conferir que o par de CPPNs gera os mesmos tipos de corpo de antes.

## 6. O que esperar (honestamente)

- Se der como no artigo, **mais distância e formas que continuam mudando** ao longo da rodada, em vez de travar cedo.
- Ainda assim, o corpo continua sendo desenhado por uma CPPN em voxels. Formas "de animal" nítidas não estão garantidas (ver `docs/ESTUDO_EVOSORO.md` §6).
