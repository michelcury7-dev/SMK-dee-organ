# MeloDee + Frodhes Rhodes — protótipo de integração (fase 1)

**Estado: scaffold de engenharia; NÃO compilável como firmware e NÃO instalável no SMK-37 Pro.**

Este pacote registra a primeira camada de integração, baseada na inspeção dos fontes fornecidos:

- `SMK-dee-main/firmware/src/core.h` — interface `engine_t` e índices de motores.
- `SMK-dee-main/firmware/src/engines.c` — tabela `ENGINES`, alocação de estado por faixa e ordem visual.
- `SMK-dee-main/firmware/src/eng_wheel.c` — implementação de referência para motor independente.
- `frodhes-main/firmware/src/engine.c` — dispatcher Frodhes e chamadas para o Rhodes.
- `frodhes-main/firmware/src/rhodes.c` — DSP Rhodes; funções e estado são `static`.

## Decisões confirmadas

1. WHEEL permanece ativo e não será removido nem renumerado.
2. Prophet, FM6, CZ-1, SID, DRUM e demais motores permanecem com seus índices existentes.
3. Rhodes entra como novo índice append-only, depois do índice 19. A proposta é `ENGI_RHODES = 20` e `NENGINES = 21`.
4. O primeiro porte será apenas Rhodes (tipos ST77/SUIT/FELT/DYNO, conforme Frodhes). VIBES/MARIMBA/WHURLI ficam fora desta fase.
5. O adaptador precisa transformar o modelo de uma engine global do Frodhes em estado por faixa do MeloDee. Não se pode compartilhar o singleton original entre quatro faixas.

## Por que este scaffold ainda não toca

No Frodhes, `rh_note_on`, `rh_note_off`, `rh_pedal_level`, `rh_render`, `rh_quiet` e o estado `rv[]` são `static` dentro do módulo integrado por `engine.c`. O motor também depende de tabelas geradas e de configuração de build específica. O MeloDee, por outro lado, chama `engine_t.note_on(track, voice)` e `engine_t.render(track, voice, ...)` por voz.

Uma integração real exige refatorar o núcleo Frodhes para uma instância `rhodes_state_t` por faixa, ou reservar uma única faixa Rhodes global e impedir que mais de uma faixa a use. A primeira alternativa é a arquitetura desejável, mas exige auditoria de todos os globais e seções de RAM/ISR.

## Próximos passos de implementação

- Refatorar `rhodes.c` em API de instância (`rh_init`, `rh_note_on`, `rh_note_off`, `rh_pedal`, `rh_render`, `rh_quiet`).
- Inventariar e namespaciar todos os símbolos globais/estáticos que pertencem ao motor.
- Separar a renderização do Rhodes da cadeia de efeitos Frodhes; entregar mono Q15 ao pipeline MeloDee.
- Adaptar nota, release velocity, sustain, pitch bend e velocity.
- Adicionar `ENGI_RHODES=20`, `ENG_RHODES` e o estado por faixa no MeloDee.
- Atualizar `NENG_SHOWN`, `ENGINE_ORDER`, validação de presets/projetos e editor sem alterar IDs anteriores.
- Compilar com o toolchain JieLi e medir ciclos/RAM/flash no alvo SMK-37 Pro.

## Critérios de aceite

- WHEEL continua selecionável e toca como antes.
- Presets/projetos antigos mantêm os mesmos índices.
- Rhodes toca notas MIDI, release velocity e sustain corretamente.
- Duas faixas Rhodes não compartilham estado acidentalmente (ou, se o porte inicial for singleton, a limitação fica explicitamente bloqueada na UI).
- Build `.fwsc` gerado e testado em hardware antes de ser chamado de instalável.

## Licença

Os dois projetos de origem identificam o código principal sob GPL-3.0-only. Este scaffold não redistribui o código-fonte do Frodhes; ele documenta a integração pretendida. Manter avisos e atribuição nos arquivos que vierem a ser portados.
