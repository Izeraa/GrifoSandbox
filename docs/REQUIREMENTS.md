# Requisitos do Linux e permissões

O Grifo Sandbox é C11 sem dependência de Docker. Para compilar:
compilador C11, Make e cabeçalhos do SQLite 3 (só o Dependency
Manager usa SQLite; CLI, `.bin` e Distribution Manager não).

## O que cada camada pede do host

| Camada | Precisa | Sem isso |
|---|---|---|
| Execução controlada | Linux qualquer, sem privilégio | funciona |
| Perfil seguro | `no_new_privs`, capabilities | funciona sem privilégio |
| Seccomp | kernel com seccomp (3.5+) | perfil recusa, não degrada |
| User namespace | `kernel.unprivileged_userns_clone=1` ou root | `--user-namespace` recusa |
| Mount/network/IPC/UTS/PID ns | user namespace ou CAP_SYS_ADMIN | namespace pedido recusa |
| pivot_root, bind, tmpfs | mount namespace privado | filesystem recusa |
| procfs privado | PID namespace + mount namespace | `--mount-proc` recusa |
| cgroups v2 | hierarquia delegada e gravável | `--cgroup-root` recusa |
| `cgroup.kill` | kernel 5.14+ | retorna UNSUPPORTED |

Regra do projeto: isolamento pedido que o host não permite é
**recusado**, nunca degradado para execução sem isolamento.

## Diagnóstico

```sh
grifo-sandbox doctor
```

Testa de verdade, em processo filho descartável: user namespace,
namespaces, seccomp, pivot_root com tmpfs e cgroup v2. Cada linha
diz `ok` ou `indisponivel` com o motivo. SKIP nunca é PASS: o que o
doctor não provou, ele não afirma.

## PC modesto

Nada aqui exige hardware forte: o núcleo é C11, o `.bin` é estático
e ambientes/distribuições são diretórios comuns. O custo é o do
programa executado dentro, não o da caixa.
