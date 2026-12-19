# CLI — cliente oficial da API/runtime

`src/cli/main.c` é o cliente oficial do Grifo Sandbox (Etapa 3 do
roadmap). Ele não duplica lógica do núcleo: traduz argumentos para a
API pública e o resultado para códigos de saída estruturados, para
automação por scripts `.sh` e outros clientes confiarem no contrato.

```bash
make            # gera build/libgrifosandbox.a e build/grifo-sandbox
./build/grifo-sandbox version
./build/grifo-sandbox run [--timeout MS] [--max-output BYTES] [--cwd DIR]
                          [--namespace mount,network,ipc,uts,pid] [--user-namespace]
                          [--security minimal|no-new-privs,drop-capabilities,seccomp-denylist,seccomp-allowlist]
                          [--json] -- comando [args...]
```

`run` executa o comando direto, sem shell implícito, captura stdout
e stderr separados e repassa os dois. O comando roda no seu próprio
grupo de processos, com timeout e limite de captura opcionais.

## Códigos de saída

| Código | Significado |
|---|---|
| 0–125 | código de saída do comando executado |
| 124 | timeout (convenção do coreutils `timeout`) |
| 126 | erro do runtime |
| 128+N | comando morto pelo sinal N |
| 2 | uso errado do CLI |

## Estado

`run`, `version` e `help` sobre a API pública. A pilha de isolamento
é alcançável pelo CLI: `--namespace`, `--user-namespace` (mapeia o
usuário atual para root dentro) e `--security` roteiam para
`gs_process_run_with_security`. Isolamento pedido é obrigatório: se
falhar, o CLI recusa — nunca degrada para execução sem isolamento.
`--json` devolve envelope estruturado com `exit_code`, `term_signal`,
`timed_out`, `output_truncated`, `stdout` e `stderr` escapados.

Provado compilando e rodando: echo com JSON, namespace network+uts,
perfil `minimal` sobre `/bin/true`, user namespace com `id` mostrando
uid=0 dentro, e rootfs com `pivot_root` executando `/bin/echo` de
dentro da raiz nova. Ainda faltam: ambientes persistentes e o
executável `.bin` a partir do mesmo ponto de entrada.

`--rootfs DIR` entra na raiz nova (mount namespace é acrescentado
automaticamente), `--bind ORIGEM:DESTINO[:rw]` e
`--tmpfs DESTINO:BYTES` montam dentro dela, `--mount-proc` monta
procfs (exige `--namespace pid`), e `--cgroup-root DIR` com
`--memory-max`/`--cpu-quota-us` associa o comando a um cgroup v2
delegado antes do exec.

## Padrão seguro

O `run` nasce seguro, sem herança silenciosa:

- ambiente filtrado para `PATH`, `LANG`, `LC_ALL` e `TZ` — segredos
  do processo pai não vazam para o comando;
- stdin em `/dev/null`;
- `no_new_privs` e capabilities removidas, mesmo sem `--security`.

Herança é opt-in nomeado: `--inherit-env`, `--inherit-stdin`, e
variáveis individuais com `--env NOME=valor`. `--security` explícito
substitui o padrão de security, nunca o enfraquece em silêncio.


`run --distro DIR` executa a entrada de uma distribuição registrada:
verifica manifesto e SHA-256 antes de qualquer processo nascer
(adulterada, recusa com 126), usa o diretório como rootfs e trata os
argumentos depois de `--` como argumentos da entrada. Provado com
user namespace + pivot executando de dentro da distribuição e recusa
após adulterar um byte.


`make build/grifo-sandbox.bin` gera o executável nativo `.bin` do
mesmo ponto de entrada, com ligação estática: roda dentro de um
rootfs/distribuição sem depender do loader do host. Provado
registrando o próprio `.bin` como distribuição e executando
`run --distro` com `version` de dentro da raiz nova.


Ambiente persistente: `grifo-sandbox env create DIR` cria `DIR/rootfs`
sem apagar o que existe; `run --environment DIR` executa com esse
rootfs. Provado: primeira chamada gravou `/memoria.txt` dentro do
ambiente, segunda chamada leu o mesmo arquivo.
