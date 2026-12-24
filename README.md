# GrifoSandbox

<p align="center">
  <strong>Uma base independente para preparar ambientes e executar processos de forma controlada no Linux.</strong>
</p>

<p align="center">
  <img alt="Linguagem" src="https://img.shields.io/badge/C-C11-blue">
  <img alt="Plataforma inicial" src="https://img.shields.io/badge/plataforma-Linux%20x86__64-informational">
  <img alt="Licença" src="https://img.shields.io/badge/licença-MIT-green">
  <img alt="Status" src="https://img.shields.io/badge/status-em%20desenvolvimento-orange">
</p>

O **GrifoSandbox** é um runtime Linux escrito em C11. Ele reúne ferramentas, prepara ambientes de trabalho e executa processos com controles explícitos de recursos, namespaces, filesystem e segurança.

O Sandbox não é um agente de IA e não pertence exclusivamente a um único produto. Ele é uma infraestrutura independente que pode ser utilizada por agentes, aplicações, scripts e ferramentas.

> **Princípio do projeto:** a complexidade deve existir onde é necessária, não onde é inconveniente para o usuário.

---

## Visão geral

O GrifoSandbox procura oferecer uma base comum para:

- preparar ambientes especializados com ferramentas e suas dependências;
- executar programas e comandos;
- controlar tempo de execução e saída dos processos;
- aplicar limites de recursos com cgroups v2;
- utilizar namespaces Linux e isolamento de filesystem;
- registrar operações e verificar integridade;
- disponibilizar uma interface utilizável por pessoas e automações.

A arquitetura é modular. O CLI, os scripts e os clientes externos devem utilizar os contratos do Sandbox, sem duplicar as regras internas do runtime.

## Um conceito importante: falsas distribuições

No GrifoSandbox, chamamos de **falsas distribuições** os ambientes especializados como Rust, GCC, Python e SQLite.

Elas são, literalmente, **pastas organizadas com os arquivos do respectivo programa ou ferramenta**: executáveis, bibliotecas, cabeçalhos, arquivos de suporte, runtimes e demais componentes necessários para seu funcionamento.

Por exemplo:

- **Rust:** arquivos do compilador, Cargo, sysroot e componentes necessários.
- **GCC:** compilador, subprogramas, cabeçalhos, bibliotecas e arquivos de runtime.
- **Python:** interpretador, biblioteca padrão e componentes necessários.
- **SQLite:** biblioteca e arquivos usados pela ferramenta preparada.

Essas pastas **não são sistemas operacionais completos**. Não precisam ter um rootfs Linux próprio e não devem ser confundidas com Debian. A ideia é manter os arquivos da ferramenta organizados e disponíveis em uma estrutura administrada pelo Sandbox, sem exigir que o programa seja instalado novamente no host durante o uso.

### Debian é diferente

O Debian é a exceção: trata-se de uma distribuição Linux real, preparada com seu próprio **rootfs**. Ele oferece um ambiente Linux de propósito geral; as falsas distribuições continuam sendo pastas especializadas de ferramentas.

| Ambiente | O que contém | Rootfs próprio |
|---|---|---|
| Rust, GCC, Python, SQLite | Arquivos das ferramentas e dependências | Não é necessário |
| Debian | Sistema de arquivos de uma distribuição Linux real | Sim |

Essa distinção é parte da arquitetura do projeto e deve ser preservada.

## Arquitetura em poucas palavras

| Componente | Responsabilidade |
|---|---|
| **Core** | Coordenação e ciclo de vida do runtime. |
| **Process Manager** | Criação, execução, captura de saída, timeout e encerramento de processos. |
| **Resource Manager** | Integração inicial com cgroups v2 em hierarquia delegada. |
| **Namespace Manager** | Namespaces mount, network, IPC, UTS e integração inicial de PID. |
| **User Namespace Manager** | Criação do user namespace e configuração dos mapas UID/GID. |
| **Filesystem Manager** | Preparação de rootfs, bind mounts, tmpfs e integração inicial com `pivot_root`. |
| **Security Manager** | `no_new_privs`, remoção de capabilities e políticas seccomp. |
| **FD Manager** | Controle dos descritores herdados pelo processo. |
| **Distribution Manager** | Registro, inspeção, verificação, backup e restauração de distribuições locais. |
| **Dependency Manager** | Catálogo e análise inicial de dependências ELF64 x86_64. |
| **CLI** | Interface oficial para utilizar as operações do runtime. |

O **Distribution Manager** não transforma uma falsa distribuição em um sistema operacional. Ele registra e verifica os diretórios de ferramentas e distingue o tipo especial Debian.

## Estado atual

O projeto está em desenvolvimento. Há implementação funcional em várias camadas, mas **não existe ainda uma garantia de isolamento completo de contêiner nem uma fronteira comprovada para executar código hostil**.

### Implementado ou disponível em estágio inicial

- Runtime e API interna em C11.
- Execução de processos com captura separada de stdout e stderr.
- Timeout, limite de saída e encerramento de grupos de processos.
- Integração inicial com cgroups v2.
- Namespaces mount, network, IPC e UTS.
- User namespace com handshake e mapeamento UID/GID.
- PID supervisor/reaper e integração inicial de PID namespace.
- Preparação inicial de filesystem, bind mounts, tmpfs e `pivot_root`.
- Remoção de capabilities, `no_new_privs` e políticas seccomp.
- Fechamento de descritores herdados.
- Catálogo de distribuições por manifesto e SHA-256.
- Operações de backup/restauração e formato ZIP.
- Catálogo SQLite de distribuições e comandos de CLI.
- Receitas para preparar falsas distribuições Rust, GCC, Python e SQLite, além do Debian especial.
- Catálogo e scanner inicial de dependências ELF64 x86_64.

### Em desenvolvimento ou ainda não comprovado

- Testes privilegiados abrangentes de `pivot_root`, rollback, mount escape e acesso ao host.
- Validação positiva de todos os cenários de PID namespace, procfs e cgroup v2 em hosts com as permissões necessárias.
- Recuperação transacional e segura em todos os caminhos de criação e restauração de ambientes.
- Cobertura completa de segurança do parser e da extração ZIP.
- Resolução completa de ABI, versões de símbolos e comportamento do dynamic loader.
- Integração completa do Dependency Manager como gate antes da execução.
- Matriz ampla de kernels, distribuições e políticas.

**Atenção:** abrir ou resolver diretórios por descritores não equivale, por si só, a isolamento de filesystem. Um teste marcado como `SKIP` também não comprova que o recurso funciona. Não utilize o estado atual como garantia de execução segura de código não confiável.

Consulte o [Roadmap](docs/roadmap/ROADMAP.md) e os [critérios de qualidade](docs/architecture/QUALITY_GATES.md) para acompanhar o estado e as evidências de cada camada.

## Compilação

### Requisitos

- Linux x86_64 (plataforma de referência inicial).
- Compilador C com suporte a C11.
- GNU Make.
- `curl` e `unzip` para a preparação do SQLite vendorizado.
- `python3` é opcional; alguns testes auxiliares podem depender dele.

O SQLite utilizado pelo projeto é preparado a partir do código-fonte vendorizado. O script `scripts/build-sqlite.sh` gera os arquivos `third_party/sqlite/sqlite3.c` e `third_party/sqlite/sqlite3.h`.

### Compilar e testar

Na raiz do repositório:

```sh
make clean all
make test
make sanitize
```

- `make clean all`: limpa e compila o projeto.
- `make test`: executa testes unitários, de integração e scripts de contrato.
- `make sanitize`: executa a suíte de testes configurada com AddressSanitizer e UBSan.
- `make clean`: remove os artefatos de compilação.

Alguns testes dependem de recursos do kernel, permissões ou configurações do host. Quando o ambiente não permite executá-los, eles podem retornar `SKIP`; isso deve ser tratado como cenário não validado, nunca como aprovação.

> **Estado da CI:** a auditoria identificou uma falha na geração/dependência do arquivo `third_party/sqlite/sqlite3.h` no Makefile. A correção está acompanhada pela [Issue #1](https://github.com/Izeraa/GrifoSandbox/issues/1). Portanto, não considere a CI verde até que essa correção seja aplicada e os testes sejam executados com sucesso.

## Exemplos de uso

Os exemplos abaixo refletem a interface do CLI em desenvolvimento. Consulte `grifo-sandbox help` para a sintaxe disponível na versão compilada.

### Verificar a versão e a ajuda

```sh
./build/grifo-sandbox version
./build/grifo-sandbox help
```

### Preparar falsas distribuições

As receitas copiam os componentes disponíveis na máquina para pastas próprias do Sandbox, incluindo os arquivos necessários identificados pela receita:

```sh
scripts/build-rust-distro.sh
scripts/build-gcc-distro.sh
scripts/build-python-distro.sh
scripts/build-sqlite-distro.sh
```

Essas receitas não significam que Rust, GCC, Python ou SQLite sejam sistemas Linux completos.

### Executar uma ferramenta preparada

Exemplos de execução com distribuições preparadas:

```sh
./build/grifo-sandbox run --user-namespace --distro build/distros/python -- -c "print(40+2)"
```

```sh
./build/grifo-sandbox run --user-namespace --distro build/distros/gcc -- -o /work/prova /work/prova.c
```

A disponibilidade do user namespace e de outros recursos depende das permissões e políticas do host.

### Consultar distribuições

```sh
./build/grifo-sandbox distro list CATALOGO
./build/grifo-sandbox distro verify DIRETORIO
```

### Criar um ambiente a partir de uma distribuição

A CLI também possui operações de ambiente. Consulte a ajuda da versão compilada para os argumentos exatos:

```sh
./build/grifo-sandbox env help
```

## Estrutura do repositório

```text
GrifoSandbox/
├── Makefile
├── include/grifo_sandbox/   # Contratos e API pública em C
├── src/
│   ├── core/                # Coordenação do runtime
│   ├── runtime/             # Implementações dos módulos
│   └── cli/                 # Interface de linha de comando
├── scripts/                 # Scripts auxiliares e receitas de distribuição
├── distros/                 # Ferramentas e ambientes preparados
├── third_party/sqlite/      # SQLite vendorizado/gerado
├── examples/                # Exemplos de integração
├── tests/                   # Testes unitários e de integração
└── docs/
    ├── architecture/        # Contratos e critérios arquiteturais
    ├── modules/             # Documentação dos módulos
    └── roadmap/             # Etapas futuras
```

Os diretórios de ferramentas e rootfs preparados em runtime não precisam ser versionados no Git. O código e os scripts que os preparam pertencem ao repositório; os ambientes gerados devem seguir as políticas de armazenamento do projeto.

## Relação com outros projetos

O GrifoSandbox é independente e pode ser consumido por diferentes aplicações:

- **Grifo Agent:** integração direta prioritária para delegar execução de ferramentas, compilações e testes.
- **OpenHat:** possível consumidor futuro; suporte móvel/ARM64 exige validação própria e não é presumido pela plataforma inicial x86_64.
- **VulkanFox:** benefício indireto ao utilizar ferramentas e processos fornecidos pelo Sandbox. Renderização, UI, Wayland e runtime gráfico não são responsabilidades deste projeto.
- **MuseCpp e terceiros:** possíveis consumidores da API pública.

A dependência deve sempre apontar do consumidor para os contratos públicos do Sandbox. O Sandbox não deve depender da lógica interna desses projetos nem criar dependências circulares.

## Documentação

- [Fundação arquitetural](docs/architecture/FOUNDATION.md)
- [Critérios de qualidade e validação](docs/architecture/QUALITY_GATES.md)
- [Roadmap](docs/roadmap/ROADMAP.md)
- [Core](docs/modules/CORE.md)
- [Process Manager](docs/modules/PROCESS_MANAGER.md)
- [Resource Manager](docs/modules/RESOURCE_MANAGER.md)
- [Namespace Manager](docs/modules/NAMESPACE_MANAGER.md)
- [User Namespace Manager](docs/modules/USER_NAMESPACE_MANAGER.md)
- [Filesystem Manager](docs/modules/FILESYSTEM_MANAGER.md)
- [Security Manager](docs/modules/SECURITY_MANAGER.md)
- [FD Manager](docs/modules/FD_MANAGER.md)
- [Distribution Manager](docs/modules/DISTRIBUTION_MANAGER.md)
- [Dependency Manager](docs/modules/DEPENDENCY_MANAGER.md)

## Contribuição

Antes de propor mudanças em módulos ou contratos:

1. consulte a documentação do módulo envolvido;
2. verifique o estado real da implementação;
3. adicione testes para o comportamento novo;
4. diferencie claramente o que foi implementado do que ainda é hipótese ou plano;
5. não trate `SKIP` como evidência de sucesso;
6. preserve a separação entre falsas distribuições (pastas de arquivos de ferramentas) e o rootfs real do Debian.

O projeto deve evoluir por etapas, com mudanças verificáveis e sem reorganizações desnecessárias da arquitetura.

---

**GrifoSandbox — infraestrutura independente para preparar ambientes e executar processos no Linux.**
