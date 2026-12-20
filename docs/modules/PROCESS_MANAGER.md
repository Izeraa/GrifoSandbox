# Process Manager

**Estado:** implementação inicial Linux; associação prévia ao cgroup e entrada em namespaces disponíveis por API integrada; testes reais de isolamento pendentes.

## Responsabilidade

Executar um processo filho em um grupo de processos próprio, capturar separadamente stdout e stderr e informar o resultado.

## Contrato

A interface pública está em `include/grifo_sandbox/process.h`.

- Recebe vetor de argumentos terminado em NULL.
- Usa `execvp` para iniciar o executável diretamente; não invoca shell implicitamente.
- Permite diretório de trabalho opcional.
- Por compatibilidade, `envp == NULL` herda `environ`; quando `envp` é fornecido, somente as variáveis listadas são passadas a `execvpe` (um vetor vazio produz ambiente vazio). As entradas devem estar no formato `NOME=valor`.
- `stdin_mode` controla a entrada: `GS_PROCESS_STDIN_INHERIT` preserva o stdin do chamador, `GS_PROCESS_STDIN_DEV_NULL` conecta `/dev/null`, e `GS_PROCESS_STDIN_FD` duplica `stdin_fd` para o descritor 0.
- Dentro de um PID namespace o ambiente também é respeitado: o supervisor PID 1 recebe `envp` por `gs_pid_manager_supervise_with_environment()`. (Antes da correção o `envp` era descartado e o workload herdava o ambiente completo do host.)
- O filho chama `setsid()`: nova sessão sem terminal de controle (fecha `ioctl(TIOCSTI)` em `/dev/tty`) e continua líder do próprio grupo, então `kill(-pid)` segue valendo.
- **Atenção:** os modos de herança continuam disponíveis para compatibilidade. Para workloads não confiáveis, o chamador deve fornecer um `envp` explícito (idealmente mínimo) e usar `GS_PROCESS_STDIN_DEV_NULL` ou um descritor controlado.
- A chamada é síncrona.
- `timeout_ms = 0` significa sem timeout.
- `max_output_bytes = 0` significa sem limite; quando definido, o limite é aplicado separadamente a stdout e stderr.
- Quando a saída excede o limite, os bytes excedentes são descartados, os pipes continuam sendo drenados e `output_truncated` é marcado.
- Quando o timeout expira, o grupo de processos recebe SIGKILL e `timed_out` é marcado. O mesmo deadline é usado durante o handshake do user namespace; a gravação dos mapas UID/GID é síncrona e o prazo é reavaliado imediatamente depois dela. Interrupções de `poll()` por sinais não reiniciam o prazo: o tempo restante é recalculado a cada `EINTR`.
- O chamador libera os buffers com `gs_process_result_free`.

## Execução vinculada a recursos

`gs_process_run_in_group(spec, group, result)` executa o mesmo contrato, mas exige um grupo cgroups v2 ativo.

O filho é criado e aguarda em um canal de controle antes de configurar o comando e chamar `execvp`. O pai associa o PID ao `cgroup.procs` do grupo e só então libera o filho. Se a associação falhar, o canal é fechado, o filho recebe EOF e termina sem executar o comando.

A janela entre `fork` e a associação ainda contém apenas o código mínimo de espera do próprio filho; o programa solicitado não é iniciado antes da associação. A chamada não configura limites automaticamente: o cliente deve chamar `gs_resource_group_set_limits` antes de iniciar o processo.

O Resource Group pertence ao chamador. Depois que a execução terminar, o chamador deve coletar métricas se desejar e chamar `gs_resource_group_destroy`. O grupo não é destruído automaticamente.

## Execução com namespaces

`gs_process_run_with_namespaces(spec, group, config, result)` solicita que o filho entre nos namespaces configurados antes de `execvp`. O grupo de recursos pode ser NULL. Quando há grupo, a associação ao cgroup ocorre antes da liberação do filho. Consulte `NAMESPACE_MANAGER.md` para flags, permissões e limitações.

## Execução com user namespace

`gs_process_run_with_user_namespace(spec, group, namespaces, user_namespace, result)` cria um user namespace no filho e configura os mapas a partir do pai antes de permitir a execução.

O fluxo usa um canal de controle separado do handshake de cgroup: o filho chama `unshare(CLONE_NEWUSER)`, sinaliza que está pronto e aguarda; o pai grava `setgroups=deny` quando aplicável, `uid_map` e `gid_map`, e só então libera o filho. Se a criação ou o mapeamento falhar, o filho é encerrado e o executável solicitado não é iniciado. O parâmetro `namespaces` pode ser NULL; `user_namespace` é obrigatório para essa função. O mapeamento externo é sempre validado pelo kernel.

## Execução com filesystem

`gs_process_run_with_filesystem(spec, group, namespaces, user_namespace, filesystem, result)` integra a preparação do Filesystem Manager. Exige `GS_NAMESPACE_MOUNT`; `group` e `user_namespace` podem ser NULL. O pai abre o rootfs e prepara os diretórios de destino/cwd antes do fork. O filho aguarda a associação ao cgroup (se houver), cria o user namespace e aguarda o mapeamento UID/GID (se solicitado), entra nos namespaces adicionais, aplica os mounts e muda o diretório atual para dentro do rootfs antes de `execvp`.

Nessa API, `spec->working_directory` deve ser NULL; use `filesystem->working_directory`, que é relativo ao rootfs. Após aplicar os mounts, o filho faz bind recursivo do rootfs sobre si mesmo, executa `pivot_root`, desmonta a raiz antiga e só então muda para `filesystem->working_directory` e executa o comando. Caminhos absolutos passam a ser resolvidos dentro do rootfs. Se a preparação falhar, o filho termina sem executar o comando; o encerramento do processo descarta seu mount namespace.

## Limitações de segurança

A integração oferece PID namespace com init/reaper, redução de capabilities e seccomp opt-in, mas **não transforma o Sandbox em um contêiner seguro**. A execução positiva desses caminhos privilegiados ainda não foi comprovada no CI atual: o runner bloqueou `unshare(CLONE_NEWPID)` e os testes correspondentes reportaram SKIP. A combinação da allowlist mínima com PID namespace também foi implementada para aplicar o filtro somente no filho de workload, depois do fork do supervisor, mas seu teste privilegiado foi SKIP no runner. A implementação de `pivot_root` ainda precisa de testes positivos de acesso ao host e mount escape. A hierarquia cgroups v2 deve estar previamente delegada e configurada com os controladores necessários.

O grupo de processos ajuda a encerrar processos descendentes pertencentes ao grupo, mas não é uma fronteira de segurança: um descendente pode criar outro grupo/sessão. O timeout também pode ser acionado enquanto descendentes mantêm stdout/stderr abertos.

Não executar código não confiável com esta API antes de implementar e validar as demais camadas de isolamento. Os modos de herança continuam sendo o padrão por compatibilidade. Se o chamador usar `envp == NULL` ou `GS_PROCESS_STDIN_INHERIT`, variáveis com tokens/segredos e dados enviados ao stdin do processo chamador podem ser expostos ao workload. Para workloads não confiáveis, forneça ambiente explícito e stdin controlado; isso reduz essa exposição, mas não torna o Sandbox seguro nem substitui as demais camadas de isolamento.

## Testes

`make test` executa os testes do Core, Process Manager, Resource Manager, Namespace Manager e validação de configuração do User Namespace Manager. Os testes do Process Manager cobrem execução normal, captura dos dois fluxos, código de saída, truncamento, timeout, timeout sob sinais repetidos, validação de grupo inativo e falha fechada quando a associação ao cgroup falha. Esse teste negativo usa um diretório temporário falso; não substitui um teste positivo em cgroup v2 delegado. A integração positiva exige um cgroup v2 delegado e ainda precisa de teste de integração no ambiente-alvo.

## Higiene de descritores (FD Manager)

Antes de `execvp`, depois que os handshakes de cgroup/user namespace terminaram,
os pipes de captura foram duplicados para stdout/stderr e o diretório de trabalho
foi configurado, o filho chama `gs_fd_close_from(3)`. Assim, o programa executado
mantém apenas stdin, stdout e stderr; descritores herdados do host e descritores
internos que já não são necessários são fechados.

O FD Manager usa `close_range()` quando o kernel oferece a syscall. Em kernels
mais antigos ou quando a syscall é bloqueada por uma política, usa um fallback
limitado por `RLIMIT_NOFILE`. Se a limpeza não puder ser concluída, o filho
encerra antes de `exec` (fail-closed).

A limpeza ocorre no filho e não altera os descritores do processo pai. Ela também
não substitui `O_CLOEXEC`: descritores devem continuar sendo criados com essa
flag sempre que possível, reduzindo exposição durante a preparação anterior ao
ponto de limpeza. O teste automatizado abre deliberadamente um descritor herdável
no pai e verifica que ele não existe no processo executado.

**Limite:** esta etapa protege a fronteira de `exec`; ela não é uma política de
permissões para arquivos nem substitui capabilities, seccomp ou isolamento de
namespace. Os descritores 0, 1 e 2 são preservados intencionalmente.

## Security Manager

O Security Manager é opt-in por meio de `gs_process_run_with_security()` ou
`gs_process_run_with_filesystem_security()`. As APIs anteriores mantêm o
comportamento existente.

A configuração combina:

- `GS_SECURITY_NO_NEW_PRIVS`: aplica `PR_SET_NO_NEW_PRIVS`.
- `GS_SECURITY_DROP_CAPABILITIES`: remove capabilities efetivas, permitidas,
  herdáveis, ambient e da bounding set. Se o kernel não permitir remover uma
  capability ainda presente na bounding set, a preparação falha.
- `GS_SECURITY_RESTRICT_SYSCALLS`: instala um filtro seccomp BPF que retorna
  `EPERM` para operações sensíveis (mount/umount/pivot_root, ptrace, bpf,
  carregamento de módulos, reboot, swap, setns/unshare e keyctl). O filtro
  valida a arquitetura e encerra o processo se ela não corresponder.

Seccomp exige explicitamente `GS_SECURITY_NO_NEW_PRIVS`. Sem PID namespace, a ordem no filho é: preparar namespaces e filesystem, reduzir capabilities, ativar no_new_privs, instalar seccomp, limpar descritores herdados e executar. Com PID namespace, a preparação do init/reaper ocorre antes da política; o filtro e a redução de privilégios entram no filho de workload, depois do fork interno.

**Importante:** o perfil seccomp atual é uma denylist de defesa em profundidade,
com política padrão ALLOW. Não é uma allowlist completa, não prova isolamento
contra código hostil e não substitui PID namespace, política de rede, testes
privilegiados ou revisão de kernel. O cliente deve escolher o perfil
conscientemente. Se qualquer etapa solicitada falhar, o filho termina antes
de executar o programa.
