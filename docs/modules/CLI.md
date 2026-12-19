# CLI — cliente oficial da API/runtime

`src/cli/main.c` é o cliente oficial do Grifo Sandbox (Etapa 3 do
roadmap). Ele não duplica lógica do núcleo: traduz argumentos para a
API pública e o resultado para códigos de saída estruturados, para
automação por scripts `.sh` e outros clientes confiarem no contrato.

```bash
make            # gera build/libgrifosandbox.a e build/grifo-sandbox
./build/grifo-sandbox version
./build/grifo-sandbox run [--timeout MS] [--max-output BYTES] [--cwd DIR] -- comando [args...]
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

Primeiro degrau: `run`, `version` e `help` sobre `gs_process_run`,
provado localmente (echo, timeout 124, código do comando). Ainda
faltam: opções de namespaces/filesystem/security no CLI, saída
estruturada (JSON) para automação, ambientes persistentes e o
executável `.bin` a partir do mesmo ponto de entrada.
