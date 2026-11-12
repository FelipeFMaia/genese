# Especificação: terreno com obstáculos (fase 3)

> Escrita em 2026-11-11, antes do código, para ser revisada pelo Auditor. Rótulos: **[VERIFICADO: fonte]**, **[INFERÊNCIA]** (decisão minha, com o motivo), **[ABERTO]** (decisão pendente).
> Escopo desta etapa: a física do chão irregular e o gerador de pistas (CPU primeiro, depois GPU e WASM), com controle **cego** (o atual). Os sentidos vêm na etapa seguinte (seção 6, só o desenho).

## 1. Por que terreno

- No chão liso, a evolução converge para uma "catraca" (cunha ou cúpula com sola serrilhada) [VERIFICADO: DIARIO, triagem e três mundos]. Na literatura, pernas e marchas não periódicas aparecem quando o terreno exige [VERIFICADO: Strgar 2024 (bípedes em terreno acidentado, resumo); EvoGym §2 afirma que o controle periódico em malha aberta não resolve terreno irregular, sem experimento].
- É também o que o Felipe quer mostrar: bichos passando cercas, degraus e buracos.

## 2. Representação: mapa de altura

- O chão deixa de ser o plano y = 0 e vira uma função H(x, z) definida numa grade regular de células de lado **c = 5 cm** (metade de um voxel) [INFERÊNCIA: metade do voxel, para as bordas dos obstáculos não ficarem "quantizadas" no tamanho do próprio voxel].
- Fora da grade (antes do início ou depois do fim da pista, ou dos lados), a altura é 0 (chão plano) [INFERÊNCIA].
- Buraco = célula com altura −1 m (fundo do buraco, como um fosso) [INFERÊNCIA: fundo finito, para não criar NaN nem queda infinita; 1 m é mais que um corpo inteiro, ou seja, quem cai não sai].
- Mapa de altura não representa saliências ("cavernas", tetos). Isso basta para degraus, cercas, buracos e lombadas [INFERÊNCIA]. É também o que EvoGym (hrb/hob, "highest point of the terrain below the center of mass") e os robôs ANYmal usam para perceber o terreno [VERIFICADO: EvoGym, apêndice B; Rudin 2022, §3.2].

## 3. Contato e atrito (o ponto delicado)

Para cada ponto p (com a posição anterior p⁻ do sub-passo):
1. h = H(célula de p). Se p.y ≥ h, não há contato.
2. **Contato de cima** (p⁻.y ≥ h, ou seja, o ponto desceu sobre a célula): empurra para y = h, com o mesmo atrito de Coulomb de hoje (estático se |Δt| < μs·d, dinâmico senão; d = profundidade).
3. **Contato de lado** (p⁻.y < h: o ponto entrou na célula lateralmente, vindo de uma célula mais baixa): bateu numa **parede vertical**. Empurra p de volta, na horizontal, até o plano da parede (a borda da célula pela qual ele entrou, no eixo em que cruzou). O atrito age no plano da parede (componentes y e a outra horizontal), proporcional à profundidade horizontal.
4. Cruzou duas bordas no mesmo sub-passo (canto): resolve primeiro o eixo de maior penetração, depois reavalia [INFERÊNCIA].
- **Propriedades exigidas** (testes): no terreno plano (H ≡ 0), o resultado é **idêntico bit a bit** ao chão atual; independente da ordem dos pontos (cada ponto é resolvido sozinho, o que preserva o Jacobi e a GPU); determinístico.
- **Riscos** [ABERTO]: pontos "tunelando" por paredes finas num sub-passo (a 25 m/s, um ponto anda 1 cm por sub-passo, menos que a espessura mínima de 10 cm das cercas: deve ser seguro); atrito em parede pode prender corpos de forma artificial (verificar com a lagarta e o quadrúpede feitos à mão).

## 4. A pista

- Corredor reto no sentido **+x** (o PROJETO_TECNICO §8.1 já define direção fixa nos mundos com obstáculo). Largura: os obstáculos cobrem toda a largura da grade da pista (versão 1) [INFERÊNCIA; obstáculos que variam de lado ficam para a versão 2, junto com a visão 2D].
- **Comprimento:** 40 m. O melhor bicho da planície anda 31,5 m em 20 s [VERIFICADO: M_plains_s7]; a pista precisa ser maior que o alcance para não "acabar" [INFERÊNCIA].
- **Trecho inicial plano** de 1,5 m (o corpo assenta antes do primeiro obstáculo).
- **Obstáculos**, gerados por uma semente (PCG32), um a cada 0,8 a 1,5 m, com a **dificuldade crescendo com a distância** (currículo natural: ir longe = vencer obstáculos difíceis):
  - degrau (sobe ou desce) de 2 a 15 cm;
  - cerca de 3 a 20 cm de altura e 10 a 20 cm de espessura;
  - buraco de 10 a 40 cm de largura;
  - lombadas (sequência de alturas aleatórias suaves) de 2 a 8 cm.
  - Os intervalos são [INFERÊNCIA], escolhidos em relação ao tamanho do voxel (10 cm) e do corpo (~1 m). **Calibrar com os bichos feitos à mão e com os campeões da planície antes de fixar.**
- **Sorteio por avaliação:** cada avaliação usa uma pista sorteada; os sobreviventes são reavaliados numa pista nova a cada geração [VERIFICADO: protocolo de Pigozzi 2022 §4, "terreno procedural com a semente sorteada a cada avaliação e reavaliação dos retidos"].
- **Teste final:** o campeão em ≥ 10 pistas inéditas [VERIFICADO: Pigozzi 2022 (10 terrenos) e Nadizar 2023 (16 terrenos)].

## 5. Métricas

- **Nota:** avanço do centro de massa em +x entre o fim do assentamento e o fim da avaliação [VERIFICADO: EvoGym ObstacleTraverser recompensa Δx].
- **Ficha da pista** [INFERÊNCIA]: maior x alcançado; obstáculos vencidos (o centro de massa passou do fim do obstáculo); altura máxima vencida; caiu num buraco (sim/não, e onde); ficou preso (sem avanço nos últimos 5 s).
- **Generalização:** média nas pistas inéditas ÷ média no treino [VERIFICADO: Nadizar 2023, razão de generalização].
- **Forma:** ramificação (1 − volume ÷ casco convexo; Corucci 2017, [NÃO VERIFICADO no texto]), altura ÷ comprimento, pés no chão, simetria.

## 6. Próxima etapa (só o desenho; implementação depois da revisão do Auditor)

- **Sentidos:** grade 2D de alturas **presa ao corpo** (frente = para onde o bicho aponta), ~100 a 150 amostras, densa perto (10 cm até 1 m) e mais rala longe (20 cm de 1 a 2 m), até ~2 m à frente [VERIFICADO: grade ao redor do corpo, 108 amostras, alturas relativas ao corpo (Rudin 2022 §3.2); anéis ao redor de cada pé (Miki 2022); olhar 2 a 4 passos / 1,5 s à frente (Matthis 2018)]. Mais toque e deformação por voxel [VERIFICADO: Pigozzi 2022 §3].
- **Visão:** uma rede separada que resume a grade em ~16 números [VERIFICADO: o "exteroceptive encoder" de Miki 2022 é uma MLP que gera uma representação latente menor]; convolução × MLP [ABERTO: o Felipe trabalha com visão computacional e prefere convolução; o Auditor decide com base em evidência].
- **Controle:** rede por voxel, pesos compartilhados, **mensagens separadas pelos 6 lados** (zero onde não há vizinho), saída = a atuação do músculo (não uma correção de um seno) [VERIFICADO: MLP-Comm de Medvet 2020 / Pigozzi 2022 §4.1.1, em 2D com 4 lados]. O ritmo e a fase do voxel entram como entradas.
- **Tamanho:** 600 a 1.000 genes no controle. **Correção (12/11, Auditor 2, conferido na Tabela 1):** em Nadizar 2023, |θ| vai de **24 a 3.521** parâmetros (625 é só uma célula da tabela, biped/sight/RNN, e não o máximo, como estava escrito antes); 600 a 1.000 está, portanto, dentro da faixa já evoluída com sucesso [VERIFICADO: Nadizar 2023, Tabela 1]. Otimizador [ABERTO: evolução simples × CMA-ES só para os pesos].
