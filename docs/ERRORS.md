# Catálogo estável de erros e códigos de saída

Contrato para quem consome o GrifoSandbox (CLI, `.sh`, `.bin`, API
local, terminal): estes códigos não mudam de significado entre
versões. Campo novo no JSON só com `schema_version` maior.

| Código | Significado | Quem decide |
|---|---|---|
| `0` | sucesso; no `run`, o comando saiu com 0 | comando |
| outro `1..123` | código de saída do próprio comando | comando |
| `124` | timeout: o Sandbox matou o comando | Sandbox |
| `126` | **recusa do Sandbox**: nada executou, ou a operação foi negada | Sandbox |
| `128+sinal` | comando morto por sinal (ex.: `137` = SIGKILL, limite) | sistema |
| `2` | uso errado: opção desconhecida, argumento faltando ou inválido | cliente |

## O que é recusa (126)

Recusa é o Sandbox dizendo "não" antes ou em vez de executar —
nunca é degradação silenciosa. Exemplos que retornam 126:

- falsa distro adulterada (manifesto/hash não conferem);
- ferramenta fora do catálogo (`--tool` desconhecido);
- cliente não autenticado, permissão `read` tentando executar,
  escrita em ambiente de outro dono, ambiente travado por outro;
- Dependency Manager diferente de READY (`deps check`);
- journal recusando o registro (a execução nem começa);
- remover diretório sem marcador de ambiente;
- pacote zip adulterado na extração;
- isolamento pedido que o host não permite (recusa, nunca degrada).

## Regras

- Recusa nunca executa parcialmente: se retornou 126, o comando
  não rodou.
- Timeout (124) é diferente de recusa: o comando rodou e foi
  interrompido; o journal registra `timed_out`.
- Mensagem em stderr explica o motivo em português; o código é o
  contrato estável, o texto pode melhorar.
