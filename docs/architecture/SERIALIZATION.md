# Grifo Sandbox — Serialização e binding C11

**Estado:** proposta técnica inicial; ainda não implementada nem congelada como ABI. Complementa [PUBLIC_API.md](PUBLIC_API.md) e [DATA_MODEL.md](DATA_MODEL.md).

## 1. Objetivo

Definir uma representação interoperável dos contratos da API sem acoplar o modelo lógico a C, Rust, JSON ou a um transporte específico. O primeiro binding nativo será C11, pois o runtime principal é escrito em C11.

Esta especificação não cria um serviço, socket ou endpoint. Também não certifica o isolamento do runtime.

## 2. Decisões propostas

1. **JSON UTF-8 como primeira serialização interoperável**, usando JSON Schema Draft 2020-12 para validar mensagens.
2. **C11 como primeiro binding nativo**, sem expor estruturas internas dos managers.
3. **Um envelope versionado** para requests e responses.
4. **Campos desconhecidos são rejeitados** em objetos de request normativos da mesma versão, salvo campos explicitamente definidos como extensíveis.
5. **Ausência, null e valor vazio são diferentes** e cada campo deve declarar quais formas aceita.
6. **Limites são obrigatórios**: nenhum parser deve alocar memória ilimitada com base em dados recebidos.
7. O transporte permanece independente e adiado.

CBOR ou outro formato binário poderá ser adicionado no futuro, desde que preserve exatamente a semântica e passe a mesma suíte de contrato.

## 3. Codificação e limites

- Codificação: UTF-8 válido, sem BOM.
- JSON: RFC 8259; rejeitar UTF-8 inválido, chaves duplicadas, números fora da faixa e estruturas excessivamente profundas.
- IDs: strings opacas ASCII, geradas pelo Sandbox. Clientes não podem escolher IDs internos em operações de criação.
- Timestamps: RFC 3339 em UTC, terminando em `Z`.
- Durações e tamanhos: inteiros não negativos; duração em milissegundos e tamanhos em bytes.
- Não usar ponto flutuante para limites, tamanhos, contadores ou timestamps.
- Argumentos de processo são strings individuais; nunca concatenar em shell.
- Strings de caminho são referências lógicas autorizadas, não autoridade para acessar caminhos do host.
- Segredos não devem ser serializados em respostas, logs ou metadados comuns.

### 3.1 Limites iniciais propostos

Os limites abaixo são valores de protocolo propostos, não limites já aplicados pelo runtime. O servidor pode impor limites menores e deve anunciá-los como capacidades. Nunca pode aceitar silenciosamente um valor maior.

| Item | Limite proposto |
|---|---:|
| Mensagem JSON completa | 1 MiB |
| Profundidade de objeto/array | 32 |
| Tamanho de string individual | 64 KiB em UTF-8 |
| Entradas em mapa de metadados | 128 |
| Argumentos por execução | 256 |
| Bytes por argumento | 32 KiB |
| Variáveis de ambiente por execução | 128 |
| Bytes por nome/valor de variável | 8 KiB |
| Itens por página | 100 |
| Timeout solicitado | 7 dias |
| Saída capturada por fluxo | definido pelo servidor, nunca ilimitado |

Esses limites deverão ser revisados com casos reais antes de congelar a primeira versão. Uma capacidade menor deve resultar em erro estruturado, não truncamento silencioso de requests.

## 4. Envelope de mensagens

Toda mensagem request/response contém:

- `protocol_version`: versão do envelope de serialização, inicialmente `1`.
- `api_version`: versão semântica da API pública.
- `message_type`: `request` ou `response`.
- `request_id`: identificador opaco da chamada.
- `correlation_id`: identificador opcional para rastrear uma operação entre chamadas.
- `operation`: nome estável da operação.
- `payload`: objeto específico da operação.

A identidade autenticada **não é aceita como autoridade dentro do payload**. Ela é obtida e validada pela camada confiável de autenticação do transporte/host. Um eventual campo informativo de cliente não concede identidade nem permissão.

Exemplo ilustrativo de request:

```json
{
  "protocol_version": 1,
  "api_version": "1.0.0",
  "message_type": "request",
  "request_id": "req_opaque_001",
  "operation": "get_capabilities",
  "payload": {}
}
```

Exemplo ilustrativo de response:

```json
{
  "protocol_version": 1,
  "api_version": "1.0.0",
  "message_type": "response",
  "request_id": "req_opaque_001",
  "operation": "get_capabilities",
  "status": "succeeded",
  "payload": {},
  "error": null
}
```

Regras:
- `request_id` deve ser devolvido sem alteração na response correspondente.
- Response contém exatamente um resultado ou erro: `status=succeeded` com `payload`, ou `status=failed` com `error`.
- Operações assíncronas podem retornar `accepted` e um ID de recurso/execução; isso não significa que o workload terminou.
- Uma resposta perdida não autoriza repetir cegamente uma operação não idempotente.
- `correlation_id` é rastreamento, não credencial.
- Erros de parsing anteriores à identificação de uma operação usam um envelope de erro de protocolo, se o transporte conseguir responder com segurança.

## 5. Regras de schema

Cada operação terá um schema próprio para request e response, referenciado por um schema raiz versionado.

- Todos os objetos normativos usam `additionalProperties: false`, exceto extensões explicitamente namespaced.
- Campos obrigatórios são declarados em `required`.
- Campo opcional omitido significa não especificado.
- `null` só é aceito quando o schema declara `type` incluindo `null`.
- Array vazio significa conjunto explicitamente vazio, não ausência.
- Enumerações são fechadas na versão major atual. Valor desconhecido gera erro de validação.
- Números inteiros devem respeitar faixa e sinal declarados.
- `minLength`, `maxLength`, `minItems`, `maxItems` e limites equivalentes devem ser declarados.
- IDs e referências são validados sintaticamente e depois autorizados semanticamente.
- JSON Schema valida formato e estrutura; não substitui autorização, verificação de caminhos, estado, dependências ou políticas de isolamento.

A primeira entrega de schema deverá conter schemas separados para envelope request/response, erro, capacidades, ambiente, criação de ambiente, execução, resultado e paginação. Os schemas devem ter identificadores estáveis e testes com exemplos válidos e inválidos.

## 6. Semântica de ambientes e distribuições

O campo `environment_kind` distingue o tipo de ambiente, não o nome comercial de uma distribuição:

- `process`: processo com contexto controlado, sem afirmar que existe um sistema de arquivos Linux completo.
- `toolchain`: conjunto de ferramentas e dependências administradas, como Rust, Python ou GCC. Não exige RootFS.
- `linux_rootfs`: árvore de sistema de arquivos Linux que pode ser usada como raiz de um ambiente Linux, como o Debian planejado.

Uma distribuição Rust/Python/GCC é um catálogo de ferramentas, arquivos, versões, caminhos e backups. O SQLite registra metadados e localizações; não é necessário criar um RootFS para ela. A presença de arquivos de ferramentas não prova, sozinha, que a execução esteja isolada.

Debian é o caso especial que possui RootFS próprio e pode usar APT/DPKG confinados a essa raiz. Mesmo um `linux_rootfs` não prova isolamento completo: namespaces, mounts, capacidades, seccomp, cgroups e testes positivos continuam sujeitos às capacidades reais do host e às evidências do runtime.

`rootfs_reference` deve ser obrigatório para `linux_rootfs` e ausente para `toolchain` e `process`, salvo uma extensão futura documentada. A validação dessa relação ocorre semanticamente além do JSON Schema.

## 7. Binding C11 — princípios ABI

O binding C11 deve ser uma fachada estável sobre o Core, não uma exposição das structs privadas dos managers.

Regras obrigatórias:

1. Tipos públicos prefixados com `gs_`.
2. Inteiros de largura fixa de `stdint.h`; tamanhos em `size_t` somente para buffers locais da ABI.
3. Strings recebidas pela ABI usam ponteiro + comprimento explícito; não presumir NUL-termination em dados externos.
4. Toda struct pública extensível começa com `uint32_t struct_size` e `uint32_t struct_version`.
5. Campos reservados devem ser zero; o binding rejeita valores não suportados.
6. Nenhuma struct pública contém ponteiro para struct privada, `FILE*`, `sqlite3*` ou detalhes internos de manager.
7. Não expor alocador privado, exceções, longjmp ou ownership implícito.
8. Toda função retorna `gs_status`; resultados detalhados são entregues em parâmetros de saída.
9. Funções de destruição aceitam ponteiro nulo e deixam o objeto em estado nulo após liberar, quando aplicável.
10. Objetos opacos são criados e destruídos exclusivamente por funções da ABI.
11. Buffers retornados pela biblioteca têm função de liberação correspondente; memória não pode ser liberada com `free()` pelo consumidor, salvo se o contrato declarar explicitamente essa compatibilidade.
12. A biblioteca nunca retém ponteiros do chamador após o retorno, a menos que uma API assíncrona documente explicitamente a transferência de ownership.

### 7.1 Convenção ilustrativa

O trecho abaixo é conceitual e não constitui header implementado:

```c
typedef int32_t gs_status;

typedef struct gs_bytes {
    const uint8_t *data;
    size_t length;
} gs_bytes;

typedef struct gs_mut_bytes {
    uint8_t *data;
    size_t length;
} gs_mut_bytes;

typedef struct gs_api_version {
    uint32_t struct_size;
    uint32_t struct_version;
    uint32_t major;
    uint32_t minor;
    uint32_t patch;
} gs_api_version;

typedef struct gs_client gs_client;

gs_status gs_client_create(
    uint32_t options,
    gs_client **out_client
);

void gs_client_destroy(gs_client **client);
```

A assinatura final deve ser revisada para convenções de visibilidade, calling convention, símbolos exportados e compatibilidade binária nos alvos suportados.

### 7.2 Ownership e lifetime

- Parâmetros de entrada são emprestados e válidos apenas durante a chamada síncrona.
- A biblioteca copia os dados que precisar manter após o retorno.
- Resultados pertencem ao chamador somente quando a API declara explicitamente a transferência.
- Todo resultado alocado pela biblioteca tem uma função `gs_*_free` ou destrutor específico.
- Destrutores não devem depender de ordem implícita entre objetos; dependências devem ser documentadas e validadas.
- Em erro, parâmetros de saída começam zerados/nulos e não deixam alocações parciais inacessíveis.
- O chamador nunca deve inferir sucesso pela presença de um ponteiro; deve verificar o `gs_status`.

### 7.3 Erros C

A ABI usa códigos numéricos estáveis correspondentes às categorias públicas `GS_*`. Mensagens humanas são opcionais e não normativas. Uma função de consulta poderá converter um código em texto estático, sem transferir ownership.

Não expor `errno` como único contrato de erro. Quando útil, um detalhe de sistema pode ser incluído em estrutura de diagnóstico separada, sem substituir o código estável.

## 8. Concorrência e streaming

- Um `gs_client` não é presumido thread-safe até que a implementação prove e documente isso.
- Objetos distintos podem ser usados em paralelo se a implementação declarar suporte.
- Callbacks, se introduzidos, não podem ser chamados sob locks internos que possam causar deadlock reentrante.
- Captura de stdout/stderr deve suportar limites, truncamento explícito e coleta incremental.
- A ABI não deve exigir que o consumidor mantenha um buffer ilimitado em memória.
- Cancelamento é uma solicitação; estado final depende de confirmação do runtime.
- Destruir um handle local não equivale a cancelar uma execução persistida.

## 9. Versionamento e compatibilidade

Há duas versões distintas:

- `protocol_version`: versão da codificação/envelope.
- `api_version`: versão semântica das operações e dos recursos.

A ABI também possui versão própria por struct e versão da biblioteca. Não misturar esses três conceitos.

- Mudança incompatível em significado, layout obrigatório ou comportamento exige nova versão major.
- Adições compatíveis podem usar campos opcionais no JSON e structs com `struct_size` no C.
- Uma biblioteca deve validar o tamanho mínimo conhecido da struct antes de ler campos.
- Cliente mais novo não pode assumir que servidor antigo entende campo novo.
- Cliente antigo não deve ler além do tamanho de struct que conhece.
- Símbolos removidos não podem ser reutilizados com outro significado.

## 10. Testes de conformidade necessários

Antes de congelar o contrato:

- validar exemplos JSON positivos e negativos com JSON Schema Draft 2020-12;
- testar UTF-8 inválido, chaves duplicadas, profundidade e limites;
- testar ausência versus null versus vazio;
- testar campos desconhecidos e enums desconhecidos;
- testar IDs malformados e referências não autorizadas;
- compilar header C11 em modo estrito;
- testar tamanhos de struct antigos/novos e campos reservados;
- testar ownership, liberação, erros e saídas parcialmente preenchidas;
- executar testes de contrato equivalentes através do binding C e de qualquer transporte;
- testar concorrência e streaming quando implementados.

Um teste SKIP não comprova conformidade. Schema válido não comprova segurança do runtime.

## 11. Decisões ainda abertas

- Biblioteca JSON C11 e política de alocação/parser.
- Geração ou manutenção manual dos headers e schemas.
- Nome definitivo dos arquivos de schema e estratégia de publicação.
- Limites finais após medições reais.
- API de streaming C e estratégia de buffers.
- Convenção final de símbolos exportados e ABI entre plataformas.
- Transporte local e autenticação/autorização concretos.

## 12. Critério de conclusão

Este documento registra decisões propostas, não implementação. Só poderá ser marcado como concluído quando os schemas existirem, o header C11 público compilar, os testes de conformidade executarem e as decisões pendentes relevantes forem resolvidas. A ABI não será declarada estável antes de revisão e testes de compatibilidade.
