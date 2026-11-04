# Gênese — robôs moles evoluídos (SSC0713)

Trabalho da disciplina SSC0713 (ICMC-USP): coevolução de corpo e controle de robôs moles de voxels 3D, com CPPN-NEAT, AG clássico e MAP-Elites, núcleo C++ (nativo + WASM) e site em Three.js.

A especificação técnica completa, as decisões e o roadmap estão em:

@PROJETO_TECNICO.md

Regras rápidas:
- Comentários e README em **português**, código muito bem comentado (exigência do professor).
- Determinismo bit a bit entre nativo e WASM: sem `-ffast-math`, sem libm no caminho da simulação, RNG PCG32 próprio.
- Atualize o roadmap (seção 14) e as questões em aberto (seção 15) do PROJETO_TECNICO.md ao concluir etapas.
