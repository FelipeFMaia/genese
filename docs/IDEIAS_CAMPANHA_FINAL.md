# Ideias para a campanha final (DISCUSSÃO, não decisões)

> Aberto em 2026-11-12. Nada aqui está decidido: o Felipe vai discutir estes pontos com vários auditores nos próximos dias. A fase atual (população de 25, 500 gerações, 1 a 5 sementes) é **exploração, aprendizado e preparo**.

## Por que uma campanha separada
- A exploração serviu para achar erros e escolher caminhos: física do osso, mutação destrutiva, operadores que travavam a forma, nota caótica, armadilhas de reprodutibilidade.
- Os resultados que vão para a apresentação ou para um artigo deveriam vir de rodadas planejadas do zero, com a régua definida antes.

## Ideias levantadas (12/11)
- **Escala:** muito mais indivíduos, gerações e sementes do que na exploração. Referências: Cheney 2018 fez ~125 mil avaliações por rodada e 30 rodadas por braço (~3,75 milhões por braço); Mouret & Clune 2015, ~1,44 milhão; nós fazemos ~13 mil por rodada. Na GPU, uma população maior (100 a 200) quase não custa mais por avaliação, porque enche o lote (ver o DIARIO de 10/11 sobre a ociosidade com 26 por geração).
- **Conta grosseira de GPU até dezembro:** ~3 a 4 semanas ≈ ~2,5 milhões de avaliações no total. Isso sugere uma ou duas configurações-vitrine em grande escala, escolhidas pela exploração. [a discutir]
- **Registro e reprodutibilidade:** linhagem completa (lineage.csv), populações salvas, a VERSÃO DO CÓDIGO (hash do git) e o executável de cada rodada (hoje o config.txt não grava o hash), as sementes, a confirmação na CPU, a nota robusta e uma cópia de segurança de `runs/` (hoje sem backup; auditoria F5).
- **Régua pré-registrada:** métricas primárias e secundárias e o teste estatístico, escritos antes de rodar.
- **Questões em aberto:** o tamanho da população × o número de gerações para um orçamento fixo; MAP-Elites × AFPO na escala final; novidade com competição local (Lehman & Stanley 2011), que exige população maior; quanto da campanha vai para a pista, os sentidos e a radiação.
