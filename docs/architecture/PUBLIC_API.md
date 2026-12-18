# Grifo Sandbox — API pública

**Estado:** contrato arquitetural inicial proposto. Não implementado; não existe ainda endpoint, socket, biblioteca cliente ou serviço autenticado que cumpra este documento.

## 1. Objetivo e princípios

A API pública é a fronteira estável entre o Sandbox e qualquer consumidor. Ela deve permitir que clientes escritos em linguagens diferentes solicitem operações sem importar módulos internos nem conhecer a implementação do runtime.

Princípios obrigatórios:

1. **Contrato antes do transporte:** operações, tipos, estados e erros não dependem de HTTP, socket Unix, CLI ou chamada C.
2. **Um único caminho de validação:** toda interface delega ao mesmo núcleo e às mesmas políticas. CLI, scripts e binário não implementam regras paralelas.
3. **Negação por padrão:** ausência de identidade, permissão, política ou limite explícito não concede acesso.
4. **Sem efeitos implícitos no host:** a API não instala pacotes, baixa imagens, altera configurações do host ou concede privilégios silenciosamente.
5. **Separação de responsabilidades:** o cliente decide o que deseja fazer; o Sandbox valida e executa dentro de suas capacidades.
6. **Evidência de estado:** uma solicitação aceita não significa que a operação terminou nem que o workload foi seguro.

## 2. Consumidores e fronteiras

- **Grifo Agent:** primeiro cliente de referência; solicita ambientes, execução de ferramentas, compilação e testes.
- **OpenHat:** cliente futuro; deverá negociar capacidades e validar plataforma/arquitetura. Suporte ARM64/mobile não decorre do contrato nem da meta inicial x86_64.
- **VulkanFox:** integração indireta por cliente ou serviço integrador para obter compiladores, ferramentas e execução de workloads. A API não expõe renderer, Wayland ou operações gráficas.
- **Outros clientes:** podem usar o contrato sem depender do Grifo Agent.

O Sandbox não importa tipos, bibliotecas ou lógica interna desses consumidores. Adaptadores pertencem ao lado do consumidor ou a uma camada de integração independente.

## 3. Camadas conceituais

A implementação poderá ter adaptadores de transporte diferentes, mas todos devem convergir para esta sequência lógica:

`Cliente → Adaptador → Identidade/Autorização → Validação do contrato → Core → Managers → Resultado/Auditoria`

O adaptador não pode chamar Process Manager, Filesystem Manager, Resource Manager ou outros módulos internos de forma a pular o Core ou as políticas. A API pública não expõe ponteiros, descritores internos, caminhos privilegiados ou estruturas privadas do runtime.

## 4. Recursos e operações mínimas

Os nomes abaixo são nomes conceituais estáveis para esta proposta; a codificação concreta (C ABI, JSON ou outra) será definida na implementação.

### 4.1 Capacidades e versão

- `get_api_version()`: informa versão major/minor/patch do contrato.
- `get_capabilities()`: informa recursos efetivamente disponíveis no runtime atual, plataforma, arquitetura e limitações relevantes.

Um cliente deve consultar capacidades antes de solicitar recursos opcionais. Capacidade anunciada não substitui autorização nem prova que o host permitirá a operação.

### 4.2 Ambientes

- `environment_create(request)`
- `environment_inspect(environment_id)`
- `environment_list(filter)`
- `environment_start(environment_id)`
- `environment_stop(environment_id, reason)`
- `environment_destroy(environment_id)`

O identificador é opaco e gerado pelo Sandbox. O cliente não escolhe IDs internos nem transforma caminhos arbitrários em ambientes administrados. Destruição exige autorização, estado compatível e confirmação de que não há workloads ativos ou recursos dependentes sem tratamento definido.

### 4.3 Execução

- `execution_submit(request)`
- `execution_inspect(execution_id)`
- `execution_cancel(execution_id)`
- `execution_collect(execution_id)`

A solicitação contém, no mínimo:

- `environment_id`;
- executável e argumentos como vetor de strings (nunca concatenados em uma linha de shell pelo adaptador);
- diretório de trabalho relativo a uma raiz autorizada;
- variáveis de ambiente explicitamente permitidas;
- política de stdin;
- timeout;
- limite de bytes para stdout e stderr;
- limites de recursos suportados;
- política de isolamento solicitada;
- identificador de correlação/idempotência quando aplicável.

A API não oferece um campo de shell command como caminho padrão. Se shell vier a ser suportado, deverá ser uma capacidade explícita, com executável e argumentos definidos, sujeita às mesmas políticas e nunca inferida a partir de uma string.

### 4.4 Resultados

O resultado final deve distinguir:

- estado da operação (por exemplo queued, starting, running, succeeded, failed, timed_out, cancelled);
- código de saída, quando houve término normal;
- sinal, quando terminou por sinal;
- stdout e stderr separadamente, com indicação de truncamento;
- motivo/categoria de falha;
- timestamps e duração;
- ambiente e cliente responsáveis;
- evidências e limitações de isolamento aplicadas.

A aceitação de uma execução retorna um `execution_id`; não deve bloquear implicitamente até o término. O mecanismo de consulta/streaming será definido pelo transporte, sem mudar a semântica dos resultados.

## 5. Tipos e convenções

- IDs são opacos, não reutilizáveis durante a retenção do registro e não devem codificar caminhos ou dados secretos.
- Caminhos recebidos do cliente são referências lógicas dentro de áreas autorizadas; não são autoridade para acessar qualquer caminho do host.
- Argumentos são arrays preservados sem reinterpretação por shell.
- Bytes de saída têm limite explícito e metadados de truncamento.
- Tempo é representado em unidade e formato definidos pelo binding; timestamps de auditoria usam UTC.
- Campos desconhecidos em requests de versão compatível devem ser rejeitados ou tratados conforme regra explícita do schema; nunca reinterpretados silenciosamente.
- Valores ausentes não recebem permissões ou limites mais amplos por padrão.

## 6. Identidade, autorização e auditoria

Toda chamada que acesse estado ou provoque efeitos deve estar associada a uma identidade de cliente autenticada pelo mecanismo de transporte/host. O nome declarado pelo cliente, isoladamente, não é prova de identidade.

A autorização deverá ser verificada no servidor/núcleo para cada operação e recurso. Permissões conceituais mínimas:

- `environment.read`
- `environment.create`
- `environment.start_stop`
- `environment.destroy`
- `execution.submit`
- `execution.inspect`
- `execution.cancel`
- `execution.collect`
- `distribution.manage` (quando Distribution Manager existir)

Permissões de leitura, execução e escrita de arquivos devem permanecer distintas. A API não presume que compartilhar um ambiente conceda escrita. Operações sensíveis devem registrar cliente autenticado, recurso, ação, decisão de autorização, resultado e correlação. Segredos e conteúdo sensível não devem ser copiados para logs por padrão.

O mecanismo concreto de credenciais, armazenamento de segredos, rotação e escopo local/remoto permanece pendente. Não expor serviço de rede antes de definir e testar esse modelo.

## 7. Erros

Erros são estruturados e estáveis. Cada erro contém:

- código estável em formato namespaced;
- mensagem humana não normativa;
- estágio da falha;
- indicação se a operação pode ser repetida;
- detalhes seguros opcionais;
- correlation_id.

Categorias iniciais propostas:

| Código | Significado |
|---|---|
| `GS_INVALID_ARGUMENT` | Request inválido ou campo incompatível |
| `GS_UNSUPPORTED_VERSION` | Versão de API não suportada |
| `GS_UNSUPPORTED_CAPABILITY` | Recurso não disponível nesta plataforma/runtime |
| `GS_UNAUTHENTICATED` | Cliente sem identidade autenticada |
| `GS_PERMISSION_DENIED` | Identidade sem permissão para a ação |
| `GS_NOT_FOUND` | Recurso inexistente ou não visível ao cliente |
| `GS_CONFLICT` | Estado atual impede a operação |
| `GS_RESOURCE_LIMIT` | Limite de recurso ou tamanho excedido |
| `GS_DEPENDENCY_UNKNOWN` | Compatibilidade/dependências não puderam ser comprovadas |
| `GS_ISOLATION_UNAVAILABLE` | Política de isolamento solicitada não pode ser aplicada |
| `GS_TIMEOUT` | Prazo excedido |
| `GS_CANCELLED` | Operação cancelada |
| `GS_INTERNAL` | Falha interna sem exposição de detalhes sensíveis |

Falha de isolamento ou dependência não pode ser convertida em sucesso degradado. O cliente deve receber a limitação real e o resultado deve permanecer não aprovado para workloads que exijam essa garantia.

## 8. Concorrência, cancelamento e idempotência

- Cada execução tem ID próprio e ciclo de vida observável.
- Cancelar é uma solicitação; o resultado só muda para cancelled após confirmação do runtime.
- Operações conflitantes sobre o mesmo ambiente devem retornar conflito ou ser serializadas por política explícita.
- Requests mutáveis devem aceitar chave de idempotência/correlação quando repetição de transporte puder duplicar efeitos.
- Idempotência não significa repetir cegamente uma execução de workload.
- Destruição/restauração de ambiente deve bloquear enquanto existirem execuções ativas que dependam dele.
- Recuperação após queda do processo servidor deverá distinguir estado confirmado, estado desconhecido e operação incompleta; não declarar sucesso com base apenas no último request recebido.

A semântica da pilha LIFO continua separada e não é definida por este contrato de execução.

## 9. Versionamento e compatibilidade

A API usa versionamento semântico:

- **MAJOR:** mudança incompatível em operações, tipos, estados, autorização ou significado de campos.
- **MINOR:** adição compatível de operação/capacidade/campo opcional.
- **PATCH:** correções sem alteração do contrato observável.

Bindings/transportes devem anunciar a versão suportada. O cliente consulta versão e capacidades; o servidor rejeita versões major incompatíveis com erro explícito. Campos novos não podem mudar silenciosamente o significado de campos antigos.

O contrato canônico deve ser mantido independentemente dos bindings C, JSON/IPC ou CLI. Testes de contrato deverão executar a mesma suíte contra cada adaptador.

## 10. Transporte: decisão adiada

Não escolher ainda HTTP, socket Unix, biblioteca compartilhada ou outro transporte como parte do contrato.

A seleção deverá considerar:
- primeiro alvo Linux x86_64;
- uso local e integração entre processos;
- autenticação e autorização verificáveis;
- isolamento de privilégios e superfície de ataque;
- streaming de stdout/stderr e cancelamento;
- compatibilidade entre linguagens;
- custo de manutenção e facilidade de depuração.

A primeira implementação deve preferir a menor superfície que satisfaça os casos de uso. Transporte remoto não é requisito implícito. Se for adicionado, exigirá modelo de ameaça, autenticação, autorização, proteção de canal e testes próprios.

## 11. Relação com CLI, scripts e binário

CLI, scripts `.sh` e executável nativo `.bin` são clientes/adaptadores do mesmo contrato. Não podem duplicar lógica de negócio, chamar comandos privilegiados externos para contornar o runtime nem apresentar uma operação como concluída antes da confirmação do núcleo.

O CLI deve oferecer saída humana e estruturada estável, preservar stdout/stderr do workload e propagar códigos de saída e erros do contrato. Os wrappers shell apenas localizam e invocam o CLI oficial.

## 12. Segurança e limites atuais

Este documento não certifica o isolamento existente. O runtime ainda não possui isolamento completo de contêiner e há testes privilegiados que permanecem SKIP no CI. O Dependency Manager ainda não é um gate READY obrigatório do Core. Portanto:

- a API não deve anunciar execução segura de código não confiável;
- não deve oferecer modo permissivo automático quando um namespace, cgroup, mount ou filtro falhar;
- não deve tratar SKIP como validação;
- não deve permitir que um consumidor escolha desligar controles obrigatórios;
- workloads só poderão ser liberados conforme política explícita e evidência real das camadas disponíveis.

## 13. Critérios de aceitação do contrato

- [ ] Schema canônico e bindings definidos sem dependência de linguagem.
- [ ] Operações e estados documentados e revisados.
- [ ] Catálogo de erros estável e testável.
- [ ] Identidade, permissões e auditoria implementadas antes de expor serviço.
- [ ] Requests de execução preservam argv, stdin, cwd e ambiente de forma não ambígua.
- [ ] Limites de tempo, saída e recursos são aplicados no núcleo.
- [ ] Cancelamento, concorrência, idempotência e recuperação testados.
- [ ] Adaptadores passam a mesma suíte de testes de contrato.
- [ ] Falhas de isolamento/dependência resultam em recusa explícita.
- [ ] Compatibilidade de versão testada entre cliente e runtime.

## 14. Próximas decisões

1. Revisar e congelar o modelo de recursos e estados.
2. Definir binding C11 público como primeiro binding natural do runtime, sem tornar detalhes C parte do contrato lógico.
3. Escolher o primeiro transporte local somente após comparar segurança, streaming e integração entre linguagens.
4. Implementar identidade/autorização e testes de contrato antes de conectar o Grifo Agent.
5. Criar cliente de referência do Grifo Agent; depois avaliar OpenHat e integração indireta VulkanFox.

## 15. Modelo canônico de dados

O modelo lógico inicial de identidades, permissões, ambientes, requests de execução, resultados, capacidades e evidências está descrito em [DATA_MODEL.md](DATA_MODEL.md). Esse documento é independente de linguagem e não define ainda JSON Schema, protocolo serializado ou ABI C11. Os critérios de revisão e congelamento do schema permanecem pendentes.
