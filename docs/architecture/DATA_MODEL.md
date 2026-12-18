# Grifo Sandbox — Modelo canônico de dados da API

**Estado:** proposta inicial de modelo lógico. Não implementado e ainda sujeito a revisão antes de congelar o schema de transporte ou os bindings C11.

Este documento complementa [PUBLIC_API.md](PUBLIC_API.md) e [SERIALIZATION.md](SERIALIZATION.md). Ele define o significado dos dados, enquanto SERIALIZATION.md registra a proposta de codificação JSON e binding C11.

## 1. Regras gerais

- Os nomes abaixo são identificadores lógicos em `snake_case`; bindings podem adaptar a convenção sem alterar o significado.
- IDs são opacos, gerados pelo Sandbox e nunca interpretados como caminhos.
- Todo objeto persistido tem `id`, `created_at` e, quando mutável, `updated_at`.
- Timestamps são UTC em formato RFC 3339 no contrato lógico; bindings binários podem usar segundos/nanos desde epoch, desde que preservem precisão e fuso.
- Tamanhos são inteiros não negativos em bytes. Durações e timeouts usam milissegundos inteiros, com limites máximos documentados.
- Campo opcional ausente significa “não especificado”; não significa permissão irrestrita, limite infinito ou herança automática.
- Campo nullable só será usado quando “conhecido como vazio” for diferente de “não conhecido/não informado”.
- Segredos, tokens, credenciais e conteúdo integral de variáveis secretas nunca fazem parte de respostas comuns nem de auditoria.
- Dados recebidos são não confiáveis: validar tamanho, codificação, enumerações, caminhos e relações antes de qualquer efeito.

## 2. Relações principais

`ClientIdentity 1—N Environment`
`Environment 1—N Execution`
`Execution 1—1 ExecutionRequest`
`Execution 1—0..1 ExecutionResult`
`Runtime 1—N Capability`

Um ambiente pode ser compartilhado com outras identidades por grants explícitos. O proprietário original não recebe implicitamente poderes de administrador global, e compartilhar não implica escrita.

## 3. ClientIdentity

Representa a identidade autenticada pelo mecanismo do host/transporte. Não é o nome que o cliente simplesmente declara em um request.

| Campo | Tipo lógico | Regra |
|---|---|---|
| `client_id` | OpaqueId | Identificador estável atribuído pelo Sandbox |
| `display_name` | String | Apenas informativo; não prova identidade |
| `identity_kind` | Enum | `local_process`, `service`, `external` |
| `status` | Enum | `active`, `disabled`, `revoked` |
| `created_at` | Timestamp | UTC |
| `metadata` | Map<String,String> | Opcional, limitado e sem segredos |

A prova de identidade (por exemplo, credencial de processo local) pertence à camada de autenticação e não é serializada como campo deste objeto.

## 4. PermissionGrant

| Campo | Tipo lógico | Regra |
|---|---|---|
| `grant_id` | OpaqueId | Identificador do grant |
| `client_id` | OpaqueId | Identidade beneficiada |
| `resource_type` | Enum | `sandbox`, `environment`, `distribution` |
| `resource_id` | OpaqueId? | Obrigatório quando escopo não for global |
| `permissions` | Set<Permission> | Conjunto explícito, nunca wildcard implícito |
| `expires_at` | Timestamp? | Ausente quando sem expiração administrativa; não é concessão automática |
| `created_at` | Timestamp | UTC |
| `created_by` | OpaqueId | Identidade que concedeu |

Permissões iniciais: `environment.read`, `environment.create`, `environment.start_stop`, `environment.destroy`, `execution.submit`, `execution.inspect`, `execution.cancel`, `execution.collect`, `environment.files.read`, `environment.files.write`, `distribution.manage`.

Permissões devem ser avaliadas no núcleo em cada operação. O cliente não pode elevar a própria permissão alterando o objeto enviado.

## 5. Environment

Environment representa um espaço de execução gerenciado. Não equivale automaticamente a um container completamente isolado.

| Campo | Tipo lógico | Regra |
|---|---|---|
| `environment_id` | OpaqueId | Gerado pelo Sandbox |
| `owner_client_id` | OpaqueId | Criador/identidade proprietária |
| `name` | String | Nome descritivo, não caminho |
| `environment_kind` | Enum | `process`, `toolchain`, `linux_rootfs` |
| `platform` | String | Ex.: `linux` |
| `architecture` | String | Ex.: `x86_64`; não inferir compatibilidade |
| `runtime_profile` | OpaqueId? | Perfil versionado aplicado |
| `rootfs_reference` | OpaqueId? | Referência administrada; nunca caminho host arbitrário |
| `state` | EnvironmentState | Ver seção 6 |
| `created_at` | Timestamp | UTC |
| `updated_at` | Timestamp | UTC |
| `labels` | Map<String,String> | Metadados não autoritativos |

A configuração de criação é um request separado; não se deve permitir que atualizar metadados mude silenciosamente a política de segurança do ambiente.

## 6. Estados de Environment

Estados conceituais:

- `created`: registro criado, ainda não iniciado.
- `preparing`: preparação em andamento.
- `ready`: preparado e apto para iniciar conforme capacidades e políticas verificadas.
- `starting`: início em andamento.
- `running`: ambiente ativo.
- `stopping`: encerramento em andamento.
- `stopped`: encerrado normalmente.
- `failed`: preparação ou ciclo de vida falhou; exige inspeção.
- `destroying`: remoção controlada em andamento.
- `destroyed`: removido; registro histórico pode permanecer.

Transições não são livres. O núcleo valida a máquina de estados. Exemplo: `destroy` não pode ignorar execuções ativas; `failed` não significa seguro para reutilizar; `ready` não significa que qualquer workload é permitido.

## 7. EnvironmentCreateRequest

| Campo | Tipo lógico | Regra |
|---|---|---|
| `name` | String | Opcional, limitado |
| `environment_kind` | Enum | Obrigatório |
| `platform` | String | Obrigatório ou resolvido por capacidade explícita |
| `architecture` | String | Obrigatório ou resolvido por capacidade explícita |
| `rootfs_reference` | OpaqueId? | Só referência cadastrada/autorizada |
| `runtime_profile` | OpaqueId | Obrigatório; não assumir perfil permissivo |
| `resource_limits` | ResourceLimits | Limites explícitos |
| `filesystem_policy` | FilesystemPolicy | Política explícita |
| `network_policy` | NetworkPolicy | Política explícita |
| `labels` | Map<String,String> | Opcional |

Não aceitar caminhos absolutos do host como substituto de uma referência autorizada. A criação deve falhar se o runtime não puder cumprir os requisitos obrigatórios do perfil solicitado.

## 8. ResourceLimits

| Campo | Tipo lógico | Regra |
|---|---|---|
| `cpu_quota` | Integer? | Unidade definida pelo binding; nunca interpretar como ilimitado se ausente |
| `memory_max_bytes` | UInt64? | Limite em bytes |
| `pids_max` | UInt32? | Máximo de processos |
| `wall_time_ms` | UInt64? | Prazo máximo da execução |
| `stdout_max_bytes` | UInt64 | Obrigatório |
| `stderr_max_bytes` | UInt64 | Obrigatório |
| `open_files_max` | UInt32? | Limite de descritores, se suportado |

Ausência de limite opcional não deve ser interpretada como “sem limite” sem política administrativa explícita. O runtime deve informar o limite efetivamente aplicado, que pode ser mais restritivo que o solicitado.

## 9. FilesystemPolicy e NetworkPolicy

FilesystemPolicy expressa mounts/volumes lógicos autorizados, modo `read_only` ou `read_write`, diretório de trabalho lógico e política temporária. Cada origem deve ser uma referência registrada e autorizada. O host path real permanece privado ao Sandbox.

NetworkPolicy usa enumeração explícita, inicialmente `disabled`, `restricted` ou `host_managed`. `host_managed` não significa acesso irrestrito; depende de política administrativa documentada. Se o runtime não conseguir impor a política pedida, a operação falha.

## 10. ExecutionRequest

| Campo | Tipo lógico | Regra |
|---|---|---|
| `environment_id` | OpaqueId | Obrigatório |
| `executable` | String | Executável resolvido dentro do contexto autorizado |
| `argv` | List<String> | Obrigatório; argv[0] não precisa duplicar executable |
| `working_directory` | LogicalPath | Relativo à raiz autorizada |
| `environment_variables` | Map<String,String> | Allowlist; sem herança implícita do host |
| `stdin` | StdinPolicy | `closed`, `null_device`, `provided_stream` |
| `timeout_ms` | UInt64 | Obrigatório ou limite administrativo efetivo |
| `stdout_max_bytes` | UInt64 | Obrigatório |
| `stderr_max_bytes` | UInt64 | Obrigatório |
| `resource_limits` | ResourceLimits | Pode apenas restringir política superior |
| `isolation_profile` | OpaqueId | Perfil explícito e conhecido |
| `idempotency_key` | String? | Limitada e com escopo por cliente |
| `correlation_id` | String? | Rastreamento, não autorização |

Não existe `shell_command` no modelo padrão. Shell exige capacidade específica e request que identifique executável e argumentos separadamente.

A herança de stdin, ambiente ou descritores do host nunca é implícita na API pública. Se um binding oferecer passthrough, ele deve ser uma capacidade explícita, autorizada e testada.

## 11. Execution e ExecutionState

Execution registra a operação aceita pelo runtime.

| Campo | Tipo lógico | Regra |
|---|---|---|
| `execution_id` | OpaqueId | Gerado pelo Sandbox |
| `environment_id` | OpaqueId | Ambiente vinculado |
| `client_id` | OpaqueId | Cliente autenticado que submeteu |
| `state` | ExecutionState | Estado atual |
| `submitted_at` | Timestamp | UTC |
| `started_at` | Timestamp? | UTC quando iniciou |
| `finished_at` | Timestamp? | UTC quando terminou |
| `correlation_id` | String? | Propagado se fornecido |

Estados: `accepted`, `queued`, `starting`, `running`, `succeeded`, `failed`, `timed_out`, `cancelling`, `cancelled`, `unknown`.

`unknown` é estado de recuperação/observabilidade quando o Sandbox não consegue comprovar o resultado após falha do serviço; não equivale a sucesso nem autoriza repetição automática.

## 12. ExecutionResult e OutputStream

ExecutionResult existe quando há resultado terminal conhecido.

| Campo | Tipo lógico | Regra |
|---|---|---|
| `execution_id` | OpaqueId | Execução correspondente |
| `outcome` | Enum | `exited`, `signaled`, `timed_out`, `cancelled`, `runtime_error` |
| `exit_code` | Int32? | Só para saída normal |
| `signal` | Int32? | Só quando encerrado por sinal |
| `failure_code` | ErrorCode? | Código estruturado quando aplicável |
| `duration_ms` | UInt64? | Duração medida |
| `isolation_evidence` | List<IsolationEvidence> | Evidências reais, não rótulos genéricos |

Cada OutputStream contém `stream_kind` (`stdout` ou `stderr`), bytes capturados ou referência paginada, `bytes_total` se conhecido, `truncated`, e `complete`. Nunca misturar stdout e stderr. O limite deve ser imposto durante a execução, não depois de acumular saída ilimitada.

A API pode retornar chunks/streaming ou páginas; ambos preservam ordem dentro de cada stream e metadados de truncamento. Não prometer ordem total entre stdout e stderr se o transporte não puder garanti-la.

## 13. Capability

| Campo | Tipo lógico | Regra |
|---|---|---|
| `capability_id` | String | Nome estável |
| `available` | Boolean | Disponibilidade no runtime/host atual |
| `platforms` | List<String> | Plataformas declaradas |
| `architectures` | List<String> | Arquiteturas declaradas |
| `constraints` | List<String> | Limitações conhecidas |
| `evidence_level` | Enum | `implemented`, `tested`, `partially_tested`, `unverified` |

Uma capacidade `available=true` não substitui autorização nem garante sucesso para todo request. `unverified` não pode ser anunciada como garantia de segurança.

## 14. IsolationEvidence

Cada evidência registra uma camada realmente avaliada:

- `mechanism`: por exemplo user namespace, mount namespace, cgroup, seccomp;
- `requested`: política pedida;
- `applied`: política realmente aplicada;
- `result`: `pass`, `fail`, `skip`, `unknown`;
- `details`: explicação segura e limitada;
- `observed_at`: timestamp UTC.

`skip`, `fail` e `unknown` nunca podem ser convertidos em `pass`. A evidência é por execução/ambiente e cenário; não deve ser generalizada para toda a plataforma.

## 15. Regras de validação e consistência

1. Toda Execution referencia um Environment existente e visível ao ClientIdentity autenticado.
2. Todo request é validado contra a versão do contrato, capacidades do runtime e grants do cliente.
3. Limites solicitados pelo cliente só podem restringir os limites administrativos; nunca ampliá-los.
4. Caminhos são resolvidos por referências autorizadas e mecanismos seguros do Filesystem Manager; strings de caminho não concedem acesso.
5. Uma execução só inicia depois que pré-condições obrigatórias e políticas de segurança forem verificadas.
6. Se uma garantia obrigatória não puder ser aplicada, o request é recusado; não há fallback permissivo.
7. Resultado terminal e evidências são imutáveis; correções de auditoria geram novo evento, não reescrevem o passado.
8. Expiração/limpeza de registros não pode apagar auditoria obrigatória nem permitir reutilização prematura de IDs/idempotency keys.

## 16. Decisões ainda abertas

- Schema serializado canônico (JSON Schema, CBOR ou outro).
- Representação C11 pública e ownership/memória de buffers.
- Representação de streams grandes e retenção de resultados.
- Política administrativa para limites omitidos.
- Modelo de grants herdados e revogação de permissões durante execuções ativas.
- Estados de preparação/restauração de distribuições e relação com Environment.
- Política de retenção e recuperação após reinício do runtime.

## 17. Critérios de aceitação

- [ ] Revisão das relações e estados de ciclo de vida.
- [ ] Definir semântica final de ausência/null e limites.
- [ ] Definir schema serializado e regras de compatibilidade.
- [ ] Definir ownership de memória e ABI do binding C11.
- [ ] Criar fixtures válidas e inválidas para testes de contrato.
- [ ] Testar autorização por identidade e recurso.
- [ ] Testar transições inválidas, limites e caminhos host não autorizados.
- [ ] Testar que SKIP/FAIL/UNKNOWN de isolamento bloqueiam requests que exigem PASS.
