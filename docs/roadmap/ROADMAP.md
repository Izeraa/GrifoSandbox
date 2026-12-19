# Grifo Sandbox — Roadmap

**Estado:** runtime mínimo em evolução; integração inicial com cgroups v2; user namespace validado no CI Ubuntu; isolamento completo de contêiner ainda não implementado.

## Etapa 0 — Contratos e modelo de ameaça
- [ ] Definir API e ciclo de vida dos ambientes.
- [x] Documentar limites de segurança do Process Manager.
- [ ] Definir semântica da pilha LIFO e concorrência.
- [x] Documentar dependências do Linux e permissões necessárias: `docs/REQUIREMENTS.md` por camada e `grifo-sandbox doctor` testando o host de verdade.

## Etapa 1 — Runtime mínimo
- [x] Core e ciclo de vida inicial.
- [x] Criação e encerramento de processos filhos.
- [x] Captura separada de stdout e stderr.
- [x] Retorno de código de saída e sinal.
- [x] Timeout opcional e limite de captura por fluxo.
- [x] Aplicar o deadline ao handshake de user namespace e recalcular o tempo após EINTR, com testes de timeout e sinais repetidos.
- [x] Grupo de processos próprio e encerramento no timeout.
- [x] Fechamento de descritores herdados do host antes de exec (FD Manager inicial).
- [x] CI Ubuntu com C11 estrito e suíte automatizada.
- [ ] Revisar descendentes que escapem do grupo de processos.

## Etapa 2 — Isolamento
- [x] Namespaces mount, network, IPC e UTS.
- [x] User Namespace Manager e mapeamento UID/GID por handshake.
- [x] Teste de integração com preflight e SKIP explícito quando o host negar user namespaces.
- [x] Caminho de sucesso de criação, mapeamento e exec confirmado no CI Ubuntu.
- [ ] Ampliar matriz de distribuições, kernels e políticas.
- [x] Núcleo inicial do PID Manager: supervisor/subreaper, encaminhamento de sinais e recolhimento de filhos.
- [x] Criar PID namespace e integrar o PID 1 ao Process Manager (ver [Process Hive](../modules/PROCESS_HIVE.md)).
- [x] Implementar montagem opcional de `/proc` dentro do PID/mount namespace e testes condicionais de isolamento entre colmeias.
- [ ] Executar positivamente os testes de PID namespace, procfs e isolamento entre colmeias em host que permita `CLONE_NEWPID`; o CI atual reporta SKIP.
- [x] Contrato C11 e validação lexical do Filesystem Manager.
- [x] Abertura do rootfs por descritores sem seguir symlinks no caminho.
- [ ] Resolver origens e destinos de mounts por descritores.
- [x] Implementação inicial de bind mounts read-only por padrão, read-write explícito e tmpfs limitado, com rollback em falhas.
- [x] Implementação inicial de `pivot_root` e desmontagem da raiz antiga.
- [ ] Testes privilegiados de pivot, rollback, mount escape e acesso ao host.
- [x] Integração inicial do filesystem com Process Manager; associação ao cgroup e mapeamento de user namespace ocorrem antes da preparação do filesystem e do exec.
- [ ] Limites de CPU/memória testados em cgroup v2 delegado.
- [x] Primeira redução de capabilities, no_new_privs e seccomp denylist opt-in.
- [x] Ampliar denylist seccomp para APIs modernas de montagem, io_uring, userfaultfd, perf e acesso a processos.
- [x] Verificar CapEff=0, CapPrm=0, CapInh=0 e CapAmb=0 no teste de remoção de capabilities; a bounding set é removida com CAP_SETPCAP, sempre presente num user namespace novo; CapBnd=0 provado em `tests/test_capabilities.sh`.
- [x] Perfil seccomp allowlist mínimo experimental (ELF dinâmico básico) com política default-deny e teste de /bin/true.
- [x] Aplicar a política no filho do workload depois do fork interno do PID supervisor, sem filtrar as syscalls necessárias ao init/reaper.
- [x] Testar a fronteira de segurança do PID supervisor com allowlist fora de PID namespace; teste combinado com PID namespace permanece SKIP no CI atual.
- [x] Profile Manager inicial: resolução de CUSTOM/MINIMAL e recusa segura dos perfis ainda não implementados.
- [~] Perfis allowlist próprios para shell, compilação, rede e workloads reais; matriz de compatibilidade: perfis shell/development/network funcionais por denylist e matriz executável em `tests/test_profile_matrix.sh` (minimal só sustenta binário simples, por desenho); allowlist própria por workload ainda pendente.
- [x] Adicionar opções explícitas de ambiente (`envp`) e stdin (herdado, `/dev/null` ou descritor fornecido); herança permanece padrão por compatibilidade e os testes cobrem ambiente controlado e EOF via `/dev/null`.
- [~] Tornar o perfil seguro padrão explícito no ciclo de vida do Sandbox: CLI já nasce seguro (ambiente filtrado, stdin /dev/null, no_new_privs + capabilities, herança só opt-in); a API de baixo nível ainda preserva herança quando não configurada.
- [ ] Endurecer a fase pré-exec e auditar descritores temporários herdados durante a preparação.
- [~] Testes negativos de isolamento e acesso ao host: `tests/test_negative_isolation.sh` prova arquivo do host invisível, `..` sem escape, segredo de ambiente sem vazamento e escrita contida; matriz privilegiada completa ainda pendente.

## Etapa 3 — API e ambientes persistentes
- [x] Definir CLI/terminal como cliente oficial da API/runtime: `src/cli/main.c` com `run`/`version`/`help` sobre a API pública (ver [CLI](../modules/CLI.md)).
- [x] Definir interface de automação por scripts `.sh`, sem duplicar lógica do núcleo: `scripts/grifo-sandbox.sh` localiza o executável oficial e delega argumentos, saída e código.
- [x] Gerar executável nativo `.bin` a partir do mesmo ponto de entrada do CLI: `make build/grifo-sandbox.bin`, ligação estática, roda dentro de rootfs/distribuição sem loader do host.
- [x] Definir saída estruturada para automação, códigos de saída e contrato de erros: códigos de saída definidos no CLI (124 timeout, 128+sinal, 2 uso) e envelope JSON de resultado no `run --json` com `schema_version` e schema formal em `docs/schema/run-result.schema.json`.
- [x] Testar equivalência de comportamento entre chamada direta, `.sh` e binário nativo: `tests/test_sh_equivalence.sh` compara envelope JSON e código de saída dos três caminhos.
- [ ] API local autenticada/autorizada.
- [~] Ambientes que sobrevivem entre chamadas: `env create DIR` + `run --environment DIR` com rootfs persistente provado entre duas chamadas; ciclo de vida básico provado, recuperação de crash ainda pendente.
- [x] Filesystem temporário com limites: `run --tmp BYTES` monta tmpfs limitado em /tmp, nasce e morre com a execução; limite provado com I/O error ao estourar.
- [~] Gestão de ciclo de vida e limpeza após falhas: `env create/remove` com marcador de segurança (sem marcador recusa, symlink nunca seguido) e limpeza do `.grifo-oldroot` provada após comando falhando; recuperação de crash do hospedeiro ainda pendente.

## Etapa 4 — SQLite próprio
- [~] Schema e migrações documentados: journal v1 em `docs/JOURNAL.md`; SQLite próprio ligado no Makefile (`third_party/sqlite`, gerado por `scripts/build-sqlite.sh` a partir do MyFriend), catálogo de distribuições em SQLite e `journal import ARQUIVO DB` migrando o journal para SQLite na mesma ordem, com o arquivo como fonte de recuperação.
- [~] Pilha LIFO transacional: `gs_journal_push/pop/peek` append-only com recuperação de linha parcial provada em `tests/test_journal.c`; concorrência entre escritores com flock em `<journal>.lock` durante ler+anexar, provada com 20 escritores simultâneos sem id duplicado.
- [x] Registro de operações e resultados: `run --journal ARQUIVO` empilha started/finished/timed_out com cliente e permissão; `journal peek|pop` lê a pilha.
- [x] Testes de concorrência e recuperação: linha parcial de crash truncada, 20 escritores simultâneos gerando 40 linhas sem id duplicado.

## Etapa 5 — Compartilhamento
- [x] Identidade de clientes: `client add` gera token, arquivo guarda só SHA-256; API local autenticada por socket Unix (`serve`/`api`).
- [x] Permissões de leitura, execução e escrita: `--permission read|execute|write`, leitura não executa, escrita só do dono e sem lock de outro cliente.
- [x] Proteção contra conflitos de edição: `env lock|unlock DIR CLIENTE`, um escritor por vez, escrita recusada enquanto outro cliente segura o lock.
- [x] Auditoria por cliente e ambiente: journal registra cliente, permissão e ambiente; `journal audit ARQUIVO [--client NOME] [--environment DIR]` consulta sem consumir.

## Etapa 6 — Ambientes de desenvolvimento
- [~] Ambientes reproduzíveis: `env create DIR --distro DISTRO` copia falsa distro verificada e declara nome/versão/hash no marcador; C/C++ via GCC e Rust provados como falsas distros.
- [~] Ferramentas e versões declaradas por ambiente: marcador do ambiente declara distro, versão, entrada e SHA-256; múltiplas ferramentas por ambiente pendente.
- [x] Cache configurável: `run --cache DIR` (bind gravável em `/cache`); de quebra `--bind ORIGEM:DESTINO:rw` passou a pedir escrita de verdade.
- [x] Não exigir compiladores no host: falsas distros GCC e Rust compilam dentro da caixa sem compilador do host.

## Etapa 7 — Distribution Manager
- [x] Definir Linux x86_64 como primeira plataforma de referência.
- [x] Estrutura local das falsas distros Rust, Python, GCC, SQLite e Debian especial: receitas em `scripts/build-*-distro.sh`, manifesto + hash, provadas executando/compilando dentro da caixa.
- [ ] Definir contrato e responsabilidades do Distribution Manager.
- [ ] Escolher estratégia ZIP segura e documentar dependências.
- [~] Schema SQLite do catálogo: `distro catalog-add|catalog-list` e `run --catalog DB --tool NOME`; backups/operações no catálogo pendentes.
- [x] Implementar cadastro e consulta de distribuições: manifesto `grifo-distribution.txt`, `gs_distribution_register/inspect/list`, CLI `distro register|list`, teste `test_distribution` na suíte.
- [x] Implementar verificação de integridade dos backups: SHA-256 próprio da entrada, `gs_distribution_verify`, backup/restauração verificados antes e depois, symlinks recusados.
- [~] Preparação do ambiente: `env create --distro` a partir de falsa distro verificada; restauração completa pendente.
- [ ] Garantir que restauração não afete arquivos dos projetos do usuário.
- [~] Integrar com Filesystem Manager e Process Manager por contratos explícitos: `run --distro DIR` verifica e executa a entrada com rootfs/pivot; contrato de biblioteca dedicado ainda pendente.
- [ ] Testar cada distribuição por plataforma, arquitetura e versão.

## Etapa 8 — Dependency Manager

**Progresso parcial:** API C11 inicial, catálogo SQLite, scanner ELF64 x86_64, sondagem de presença, resolução direta inicial de SONAMEs e árvore transitiva inicial persistida foram adicionados. O schema atual usa `user_version=4`; banco novo percorre a criação base e a migração contextual, bancos v3 migram para v4 e bancos v4 são validados na abertura. Versões 1/2, versões futuras e schemas parciais/inconsistentes são recusados. Migrações usam transação e rollback. A abertura exige `GS_DEPENDENCY_MANAGER_INIT` e rejeita uma segunda abertura na mesma conexão. A compilação C11 estrita e a suíte completa passaram no GitHub Actions Ubuntu. Permanecem abertas as capacidades não implementadas; o scanner atual retorna UNKNOWN e não libera execução.
- [x] Definir modelo híbrido de declaração e descoberta.
- [x] Definir categorias INTERNAL, HOST e OPTIONAL e escopos de requisitos.
- [x] Definir estados de evidência e resultados READY, MISSING, INCOMPATIBLE, NEEDS_ACTION e UNKNOWN.
- [x] Definir responsabilidades de Scanner, Catalog, Compatibility Checker, Resolver e Validator.
- [x] Definir arquitetura de provedores e autorização explícita para alterações no host.
- [x] Documentar contrato de integração com Core, Distribution Manager, Filesystem Manager e Process Manager.
- [x] Documentar modelo lógico inicial do catálogo SQLite.
- [x] Implementar schema SQLite inicial, chaves estrangeiras e migrações versionadas com rollback; a validação estrutural atual confere as tabelas esperadas, mas não substitui auditoria de todas as colunas/constraints.
- [x] Implementar estruturas C11 iniciais de requisitos, evidências e relatórios.
- [x] Implementar ingestão inicial de declarações e catálogo transacional.
- [x] Implementar scanner ELF64 x86_64 inicial sem executar o artefato analisado.
- [x] Implementar sondagem conservadora de presença de requisitos HOST em caminhos absolutos e diretórios x86_64 convencionais (sem validação de ABI).
- [x] Extrair e persistir metadados ELF DT_RPATH/DT_RUNPATH e expansão inicial de $ORIGIN.
- [x] Usar RPATH/RUNPATH na resolução inicial da árvore, com precedência parcial documentada e teste de RUNPATH.
- [x] Implementar propagação inicial de DT_RPATH, precedência do RPATH local e busca herdada do ancestral mais próximo, com fixtures diferenciais contra glibc.
- [x] Resolver caminhos absolutos em DT_NEEDED por inspeção direta e teste de integração; caminhos relativos com barra permanecem UNKNOWN sem contexto de execução.
- [ ] Reproduzir integralmente a ordem do dynamic loader, incluindo cache, LD_LIBRARY_PATH, hwcaps, tokens e combinações ainda não cobertas.
- [ ] Implementar resolução completa de bibliotecas, loader, arquitetura e ABI.
- [ ] Implementar verificações de recursos do sistema e permissões.
- [ ] Implementar interface de provedores e consultas ao host sem alterações implícitas.
- [ ] Implementar autorização explícita para ações que alterem o host.
- [ ] Integrar gate READY no Core antes do Process Manager.
- [ ] Integrar requisitos das distribuições Rust, Python e GCC.
- [ ] Testar estados negativos, conflitos, dependências opcionais e compartilhadas.
- [ ] Validar cenário AppImage/FUSE em hosts compatíveis.

## Etapa 9 — Integração com o ecossistema

- [x] Documentar a proposta inicial do contrato público independente de linguagem em [PUBLIC_API.md](../architecture/PUBLIC_API.md); schema canônico, bindings, autenticação/autorização e transporte concreto ainda pendentes.
- [x] Documentar o modelo lógico inicial de identidades, permissões, ambientes, execuções, resultados, capacidades e evidências em [DATA_MODEL.md](../architecture/DATA_MODEL.md); schema serializado e ABI ainda pendentes.
- [x] Documentar proposta inicial de serialização JSON/JSON Schema e binding C11 em [SERIALIZATION.md](../architecture/SERIALIZATION.md); schemas executáveis, header público, testes de conformidade e ABI estável ainda pendentes.
- [x] Criar um cliente/adaptador de referência para o Grifo Agent, sem acoplar o runtime à lógica do agente: `examples/grifo_agent_adapter.c` consome só a API pública com perfil shell e limites.
- [x] Documentar requisitos e limites para futura integração direta com OpenHat, incluindo a diferença entre Linux x86_64 inicial e plataformas móveis/ARM64: `docs/INTEGRATION.md`.
- [x] Definir o fluxo de integração indireta do VulkanFox para uso de compiladores, ferramentas e execução de workloads, sem misturar responsabilidades gráficas: `docs/INTEGRATION.md`, ferramentas na caixa e GPU fora.
- [~] Criar testes de contrato para garantir que clientes externos não contornem validações, permissões ou isolamento: `tests/test_contract.sh` recusa perfil/namespace/opção desconhecidos, seccomp inválido ou conflitante, remoção sem marcador e distribuição adulterada; autenticação ainda pendente.
- [ ] Validar versionamento e compatibilidade da API entre versões do Sandbox e de seus consumidores.

## Etapas futuras
- [ ] Snapshots e restauração.
- [ ] Ambientes paralelos.
- [ ] Integrações com clientes externos.
- [ ] Avaliação de virtualização para workloads de alto risco.

## Critério de conclusão

Uma etapa só poderá ser marcada como concluída quando houver implementação, testes apropriados e evidências documentadas. Compilar não basta; PASS, FAIL e SKIP seguem [os critérios de qualidade](../architecture/QUALITY_GATES.md), e SKIP nunca equivale a PASS. O user namespace passou no CI Ubuntu, mas ainda requer validação no ambiente-alvo e em mais kernels/políticas. A integração positiva com cgroup v2 delegado também permanece pendente. Abertura de um diretório por descritor não equivale a isolamento de filesystem.

Consulte [Filesystem Manager](../modules/FILESYSTEM_MANAGER.md) para o estado real da preparação do rootfs e [Distribution Manager](../modules/DISTRIBUTION_MANAGER.md) para a proposta de ambientes restauráveis e [Dependency Manager](../modules/DEPENDENCY_MANAGER.md) para o contrato de verificação e resolução de dependências.
