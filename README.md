# Grifo Sandbox

**Estado:** runtime C11 em evolução. Core, Process Manager, Resource Manager, Namespace Manager e User Namespace Manager iniciais implementados. O user namespace, o mapeamento UID/GID e a execução foram validados no CI Ubuntu. O PID namespace já possui integração inicial com PID 1 supervisor/reaper, montagem opcional de procfs e testes de integração cuja execução privilegiada depende das permissões do host. O Filesystem Manager valida planos, abre rootfs, resolve/cria diretórios e abre origens bind por descritores; aplica bind/tmpfs e integra uma primeira troca de raiz via `pivot_root`; testes privilegiados e demais camadas de isolamento ainda pendentes. Não há isolamento completo de contêiner.

O Grifo Sandbox é uma base independente e autocontida de execução controlada para IAs e aplicações.

### Ecossistema consumidor

- **Grifo Agent:** consumidor direto prioritário; poderá delegar execução de ferramentas, compilação, testes e workloads ao Sandbox.
- **OpenHat:** consumidor direto futuro; poderá reutilizar a infraestrutura quando a integração com sua plataforma Linux móvel for projetada e validada. A primeira meta x86_64 não implica suporte ARM64/mobile.
- **VulkanFox:** benefício indireto; poderá utilizar ferramentas, compiladores e processos fornecidos pelo Sandbox por meio de uma integração, sem transferir ao Sandbox responsabilidades de renderer, UI, Wayland ou runtime gráfico.
- **MuseCpp e terceiros:** consumidores possíveis da API pública.

O sentido da dependência é sempre do consumidor para o contrato público do Sandbox. O Sandbox não deve depender da lógica interna desses projetos nem criar dependências circulares.

## Critérios de qualidade

Nenhuma funcionalidade é considerada concluída apenas porque compila. O projeto distingue BUILD, TEST, INTEGRATION, PRIVILEGED e SECURITY, usando PASS, FAIL e SKIP sem tratar testes ignorados como aprovação. Consulte [Critérios de conclusão e validação](docs/architecture/QUALITY_GATES.md).

## Independência

Este repositório é a casa independente do Grifo Sandbox. O projeto mantém seu próprio código, módulos, dependências, configurações, bancos de dados, testes, documentação e CI. O Grifo Agent pode consumir o Sandbox como componente externo, sem acoplar os dois ciclos de desenvolvimento.

## Modelo de armazenamento

O Sandbox usa diretórios reais para rootfs, sessões, temporários e volumes persistentes. O SQLite guarda metadados, configurações, estado, pilha LIFO e auditoria; não substitui o filesystem. Os caminhos são configuráveis e imagens rootfs grandes não devem ser versionadas no Git. O rootfs é preparado explicitamente, sem downloads ou instalações implícitas.

O **Distribution Manager** está em proposta arquitetural. Ele preservará distribuições de processos especializadas, como Rust, Python e GCC, e distinguirá Debian como um ambiente Linux de propósito geral, baseado em rootfs próprio. Debian é uma possibilidade especial, não uma substituição das distribuições de processos nem o início de um gerenciador completo de distribuições Linux. APT/dpkg deverão permanecer confinados ao rootfs; a escolha da versão, o bootstrap e a integração efetiva ficam para etapas posteriores. O isolamento continua sendo responsabilidade do Sandbox. Consulte [Distribution Manager](docs/modules/DISTRIBUTION_MANAGER.md).

O **Dependency Manager** terá responsabilidade transversal: combinar dependências declaradas e descobertas, registrar evidências, verificar compatibilidade e coordenar provedores de resolução. A primeira base em C11 já inclui catálogo SQLite, registro de requisitos declarados e scanner inicial de metadados ELF64 x86_64. Um Compatibility Checker inicial verifica a presença de requisitos HOST obrigatórios. Um Library Resolver inicial procura SONAMEs em diretórios x86_64 convencionais e diretórios extras explícitos, validando o formato ELF64 little-endian x86_64 ET_DYN. Uma Dependency Tree inicial percorre `DT_NEEDED` recursivamente, deduplica caminhos compartilhados, detecta ciclos e persiste nós/arestas no SQLite, com limites de 4096 nós e 64 níveis. Caminhos absolutos em `DT_NEEDED` são inspecionados diretamente; caminhos relativos com barra permanecem UNKNOWN sem contexto de diretório de trabalho. Essas sondagens não comprovam ABI, versões de símbolos nem a ordem real do loader; por isso, permanecem conservadoras e nunca retornam READY. Provedores e gate integrado ao Core ainda não estão implementados. O scanner retorna UNKNOWN deliberadamente enquanto não houver resolução suficiente. Consulte [Dependency Manager](docs/modules/DEPENDENCY_MANAGER.md).

## Direção técnica

- Runtime principal em C11; Python apenas como ferramenta auxiliar opcional.
- Organização modular inspirada no Cargo, adaptada ao ecossistema C.
- API independente da linguagem do cliente.
- Execução de processos com captura separada de stdout/stderr, timeout e limite de saída.
- Resource Manager para cgroups v2 em hierarquia previamente delegada.
- Namespace Manager para mount, network, IPC e UTS.
- User Namespace Manager com mapeamento UID/GID pelo pai antes de liberar o filho.
- Security Manager inicial opt-in: no_new_privs, remoção de capabilities, seccomp denylist ampliado e allowlist mínimo experimental para ELF dinâmico simples.
- FD Manager inicial: fecha descritores herdados acima de stderr antes de exec, usando close_range com fallback por RLIMIT_NOFILE.
- Filesystem Manager parcial: validação e resolução por descritores; bind mounts read-only por padrão, read-write explícito e tmpfs limitado com rollback inicial. `gs_process_run_with_filesystem()` integra a preparação dos mounts e cwd no filho antes de exec; `pivot_root` e desmontagem da raiz antiga possuem implementação inicial, ainda sem validação privilegiada abrangente.
- SQLite do Dependency Manager implementado (catálogo versionado); SQLite próprio do Core para estado, pilha LIFO e auditoria ainda planejado; banco do Distribution Manager apenas em proposta.
- Compartilhamento de ambiente entre IAs com permissões e auditoria.

## Estrutura atual

```text
GrifoSandbox/
├── Makefile
├── include/grifo_sandbox/
│   ├── core.h
│   ├── fd_manager.h
│   ├── security.h
│   ├── process.h
│   ├── resource.h
│   ├── namespace.h
│   ├── user_namespace.h
│   ├── pid_manager.h
│   ├── filesystem.h
│   └── dependency.h
├── src/
│   ├── core/runtime.c
│   └── runtime/
│       ├── process.c
│       ├── resource.c
│       ├── namespace.c
│       ├── user_namespace.c
│       ├── pid_manager.c
│       ├── filesystem.c
│       ├── fd_manager.c
│       ├── security.c
│       └── dependency.c
├── Database/                 # Catálogos SQLite criados em runtime (não versionados)
├── tests/
│   ├── test_core.c
│   ├── test_process.c
│   ├── test_resource.c
│   ├── test_namespace.c
│   ├── test_user_namespace.c
│   ├── test_user_namespace_integration.c
│   ├── test_pid_manager.c
│   ├── test_filesystem.c
│   └── test_dependency.c
└── docs/
    ├── architecture/
    ├── modules/
    └── roadmap/
```

A estrutura de `Distributions/` e o banco `Database/distributions.sqlite` são propostas documentadas, ainda não fazem parte da estrutura implementada acima.

## Compilar e testar

Requer compilador C11, Make e cabeçalhos de desenvolvimento do SQLite 3 (por exemplo, libsqlite3-dev no Ubuntu):

```sh
make clean all
make test
make clean
```

O CI usa `-std=c11 -Wall -Wextra -Wpedantic -Werror`. O teste de integração do user namespace detecta quando a política do host impede `CLONE_NEWUSER` e informa SKIP; no runner Ubuntu documentado, o caminho de criação, mapeamento e execução passou.

## Estado de implementação

Implementado:
- Core e ciclo de vida mínimo.
- Process Manager com execução direta via `execvp`, captura de saída, timeout, truncamento, limpeza de descritores e integração opt-in com Security Manager.
- Resource Manager inicial para cgroups v2 e associação do processo antes de exec.
- Namespaces mount, network, IPC, UTS e integração inicial de PID namespace com PID 1 supervisor/reaper.
- PID Manager com encaminhamento de sinais, recolhimento de descendentes e aplicação da política de segurança no filho de workload após o fork do supervisor.
- User namespace com handshake e mapas UID/GID configurados pelo pai.
- Validação de configuração do Filesystem Manager.
- Abertura de rootfs e origens bind por descritores, sem seguir symlinks nos componentes.
- Resolução e criação de diretórios relativos à raiz por descritores.
- Aplicação inicial de bind mounts e tmpfs em mount namespace privado.
- Integração inicial do Filesystem Manager ao Process Manager, com gate antes de exec e cwd relativo ao rootfs.
- FD Manager com teste de não-herança de descritor aberto no host.
- Dependency Manager inicial: catálogo SQLite versionado por user_version, registro transacional de requisitos declarados, scanner ELF64 little-endian x86_64 para PT_INTERP e DT_NEEDED, sondagem conservadora de presença de requisitos HOST e resolução direta inicial de SONAMEs para candidatos ELF64 x86_64 ET_DYN e árvore transitiva inicial persistida em SQLite, além da extração e persistência inicial de DT_RPATH/DT_RUNPATH e expansão de $ORIGIN, sem executar ou carregar os artefatos. O Compatibility Checker não comprova ABI e nunca retorna READY.
- Testes automatizados e CI Ubuntu.

Ainda não implementado ou validado:
- Testes privilegiados abrangentes de `pivot_root`, desmontagem, rollback e acesso ao host.
- Isolamento efetivo do filesystem.
- Execução positiva em ambiente privilegiado dos testes de PID namespace/procfs, `pivot_root`, encerramento por `cgroup.kill` e morte inesperada do PID 1; o CI atual reporta SKIP nesses cenários por restrições do runner. O perfil seccomp allowlist mínimo existe, mas continua experimental e precisa de validação com workloads reais.
- SQLite, pilha LIFO, persistência e API para clientes.
- Compartilhamento multi-IA e permissões.
- Teste positivo de cgroup v2 delegado e matriz ampla de kernels/políticas.
- Validação local no ambiente-alvo do usuário.
- Distribution Manager, distribuições Rust/Python/GCC, backups ZIP e catálogo SQLite.
- Dependency Manager: catálogo SQLite inicial, declarações e scanner ELF64 x86_64 adicionados. Resolução inicial de SONAMEs usando RPATH/RUNPATH inclui propagação de DT_RPATH, precedência do RPATH local e seleção do ancestral mais próximo, cobertas por fixtures diferenciais contra glibc. Caminhos absolutos em DT_NEEDED também são resolvidos por inspeção direta e teste de integração. A reprodução integral do loader, versões de símbolos e ABI, provedores, autorização de alterações do host, gate pré-execução e integração AppImage/FUSE continuam pendentes.

A abertura e resolução de diretórios por descritores não equivale a isolamento de filesystem. Não executar código não confiável até que as camadas de isolamento restantes sejam implementadas e testadas.

Consulte [FD Manager](docs/modules/FD_MANAGER.md), [Core](docs/modules/CORE.md), [Process Manager](docs/modules/PROCESS_MANAGER.md), [Execution Control](docs/modules/EXECUTION_CONTROL.md), [Resource Manager](docs/modules/RESOURCE_MANAGER.md), [Namespace Manager](docs/modules/NAMESPACE_MANAGER.md), [User Namespace Manager](docs/modules/USER_NAMESPACE_MANAGER.md), [Filesystem Manager](docs/modules/FILESYSTEM_MANAGER.md), [Distribution Manager](docs/modules/DISTRIBUTION_MANAGER.md), [Dependency Manager](docs/modules/DEPENDENCY_MANAGER.md) e [Roadmap](docs/roadmap/ROADMAP.md).
