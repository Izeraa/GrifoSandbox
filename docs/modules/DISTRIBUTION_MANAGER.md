# Distribution Manager

**Estado:** proposta arquitetural. Ainda não implementado.

## 1. Objetivo

O Distribution Manager administra ambientes e distribuições locais do Grifo Sandbox. A direção arquitetural agora inclui avaliar um rootfs Debian comum, com APT/dpkg próprios, sobre o qual perfis de ferramentas poderão ser preparados. O modelo de distribuições artificiais independentes continua como alternativa para ferramentas que precisem de empacotamento separado.

Uma distribuição não é uma distribuição Linux completa nem precisa ser um sistema operacional. É um pacote organizado de ferramentas, bibliotecas e arquivos necessários para disponibilizar um ambiente específico.

Os primeiros perfis de ferramentas prioritários são:

- **Rust** — toolchain Rust e ferramentas associadas.
- **Python** — interpretador e ferramentas básicas do ambiente Python.
- **GCC** — compilador GCC e componentes necessários para compilação C/C++.

Os arquivos de cada distribuição ficam armazenados localmente dentro do Grifo Sandbox. O funcionamento normal não deve depender de baixar ou instalar essas ferramentas no sistema hospedeiro.

## 2. Plataforma de referência inicial

**Plataforma inicial aprovada: Linux x86_64 (64 bits).**

As primeiras versões das distribuições Rust, Python e GCC serão preparadas e validadas para Linux na arquitetura x86_64.

ARM64 e outras arquiteturas ficam fora do primeiro ciclo de implementação. O modelo de catálogo já deverá registrar plataforma e arquitetura para permitir expansões futuras sem confundir ambientes incompatíveis.

A escolha de Linux x86_64 define a primeira plataforma de referência; não significa que todo host Linux x86_64 seja binariamente idêntico. Compatibilidade com ABI, libc, loader dinâmico e bibliotecas do sistema deverá ser verificada para cada distribuição.

## 2.1 Base Debian gerenciada

**Direção arquitetural proposta:** avaliar um rootfs Debian como ambiente-base de referência do Distribution Manager.

Em vez de manter Rust, Python, GCC e Node.js como pequenas distribuições artificiais independentes, o Sandbox poderá preparar um ambiente Debian comum e organizar toolchains e runtimes como perfis de ferramentas instalados nesse ambiente. Isso reduz duplicação de bibliotecas e aproveita o ecossistema de pacotes existente.

O Debian será o sistema de arquivos raiz do ambiente, não o sistema hospedeiro. O APT deverá operar exclusivamente contra esse rootfs, com suas próprias fontes, estado do dpkg, listas, caches e configuração. Nenhuma operação de pacote dentro do ambiente poderá modificar o banco de pacotes do host.

Responsabilidades esperadas dessa base:

- manter um rootfs Debian identificado por versão, arquitetura e origem;
- disponibilizar APT e dpkg dentro do ambiente;
- instalar, atualizar e remover pacotes somente no rootfs administrado;
- registrar o estado dos pacotes e as operações realizadas;
- permitir preparar perfis de ferramentas, como Rust, Node.js, Python e GCC;
- preservar snapshots ou backups recuperáveis do estado-base;
- permitir ambientes de trabalho separados, sem misturar arquivos de projetos do usuário com a base do sistema.

O APT é o mecanismo de gerenciamento de pacotes do ambiente Debian; não é o próprio mecanismo de isolamento. O Grifo Sandbox continuará responsável por preparar a raiz, configurar os namespaces, controlar processos e recursos e aplicar as políticas de segurança disponíveis.

### Preparação e origem do rootfs

A obtenção e a atualização do rootfs deverão ser operações explícitas, reproduzíveis e registradas. A implementação deverá documentar a origem dos arquivos, a versão Debian, arquitetura, assinaturas ou verificações de integridade aplicáveis e o método de bootstrap escolhido.

Não executar `apt`, `dpkg`, scripts de instalação ou hooks de pacotes diretamente no host para preparar o ambiente. Essas operações devem ocorrer no contexto isolado apropriado do rootfs. Como os scripts de pacotes podem executar código, a preparação também precisa respeitar os limites de segurança e não deve ser apresentada como segura antes da validação das camadas de isolamento.

### Perfis de ferramentas

Rust, Node.js, Python e GCC passam a poder ser tratados como perfis ou conjuntos de pacotes sobre uma base Debian, em vez de necessariamente exigirem uma distribuição artificial completa para cada ferramenta.

Cada perfil deverá declarar:
- pacotes Debian necessários e versões/restrições relevantes;
- ferramentas adicionais que não sejam fornecidas adequadamente pelos repositórios Debian;
- variáveis de ambiente e caminhos de execução;
- requisitos de compatibilidade e arquitetura;
- política de atualização, persistência e restauração.

A instalação de um perfil não deve modificar o host. A remoção ou restauração do perfil também não pode apagar arquivos do projeto do usuário.

### Portabilidade e persistência

Um ambiente Debian com APT não é automaticamente portátil só por estar dentro de uma pasta. A portabilidade dependerá do rootfs completo, da arquitetura, da ABI, do loader, das bibliotecas, dos mounts e das capacidades do kernel hospedeiro.

O backup deverá representar um estado consistente do rootfs e do banco dpkg. Não copiar ou restaurar o ambiente enquanto o APT/dpkg estiver executando uma transação. A estratégia de snapshots, backups incrementais ou ZIP deverá ser validada antes de ser escolhida como mecanismo definitivo.

## 3. Responsabilidades

O Distribution Manager será responsável por:

- catalogar as distribuições disponíveis;
- localizar os arquivos de cada distribuição;
- identificar versão, plataforma e arquitetura compatíveis;
- disponibilizar o diretório de ambiente para os componentes de execução;
- criar e preservar o backup limpo de cada versão;
- verificar a integridade do backup;
- restaurar o ambiente de trabalho a partir do backup;
- registrar estados e operações relevantes no SQLite.

Ele não será um agente de IA, instalador genérico do sistema hospedeiro, gerenciador de projetos do usuário nem substituto do Filesystem Manager.

## 4. Distribuição, ambiente de trabalho e backup

Cada distribuição terá uma pasta própria. A estrutura inicial proposta é:

```text
GrifoSandbox/
├── Distributions/
│   ├── Rust/
│   │   ├── Environment/
│   │   └── Backup.zip
│   ├── Python/
│   │   ├── Environment/
│   │   └── Backup.zip
│   └── GCC/
│       ├── Environment/
│       └── Backup.zip
└── Database/
    └── distributions.sqlite
```

Os nomes e a organização interna dos arquivos de cada ambiente ainda serão definidos conforme as necessidades reais de cada toolchain.

### Environment

É a cópia de trabalho da distribuição. É o diretório que poderá receber alterações durante a utilização, como pacotes adicionais, caches e arquivos temporários próprios das ferramentas.

### Backup.zip

É a cópia de referência limpa da distribuição. Deve representar o estado original preparado para aquela versão.

O backup é tratado como imutável durante o uso normal do ambiente. Alterações feitas em `Environment/` não podem modificar o conteúdo de `Backup.zip`.

O ZIP guarda os arquivos; o SQLite guarda os metadados e os caminhos. O banco não substitui o filesystem nem armazena o conteúdo integral das ferramentas.

## 5. Conteúdo e dependências dos ambientes

Cada distribuição deverá conter os executáveis, bibliotecas, arquivos de suporte e demais componentes necessários para cumprir sua função.

Não basta copiar apenas o executável principal. Por exemplo, compiladores e interpretadores podem depender de bibliotecas compartilhadas, arquivos de configuração, componentes de runtime, cabeçalhos ou ferramentas auxiliares.

A preparação deverá identificar essas dependências e decidir explicitamente quais serão:

- incluídas dentro da própria distribuição;
- compartilhadas por um mecanismo controlado e documentado;
- fornecidas pela base Linux do ambiente, quando isso fizer parte do contrato da distribuição.

O objetivo é evitar dependências acidentais do host. Um ambiente não deve funcionar apenas porque encontrou, por acaso, uma biblioteca instalada no computador hospedeiro.

As listas definitivas de arquivos e dependências de Rust, Python e GCC ainda serão especificadas separadamente. Não presumir que os três ambientes tenham a mesma estrutura interna ou o mesmo conjunto de dependências.

## 6. Ciclo de vida

### 6.1 Preparação

1. Os arquivos da distribuição são colocados dentro da pasta correspondente no Sandbox.
2. A estrutura necessária para o ambiente é preparada.
3. O estado inicial é empacotado em `Backup.zip`.
4. O Distribution Manager registra a distribuição, a versão e os caminhos no SQLite.
5. O backup recebe uma identificação de integridade, como hash criptográfico.

A preparação é explícita. O Sandbox não deve iniciar downloads ou instalações ocultas para preencher uma distribuição. Para a base Debian, bootstrap, atualização e instalação via APT também devem ser operações explícitas, registradas e confinadas ao rootfs.

### 6.2 Utilização

O ambiente de trabalho é disponibilizado aos componentes de execução do Sandbox. As ferramentas podem produzir alterações dentro de seu próprio diretório.

O diretório do projeto do usuário deve permanecer separado do diretório gerenciado da distribuição. A restauração de uma distribuição nunca pode apagar ou substituir arquivos do projeto.

### 6.3 Restauração

Quando o ambiente estiver alterado ou precisar ser recuperado:

1. interromper o uso da distribuição;
2. verificar se o backup existe e corresponde à versão registrada;
3. validar a integridade do ZIP;
4. remover ou substituir somente o diretório de trabalho daquela distribuição;
5. extrair novamente o conteúdo limpo do backup;
6. verificar o resultado e atualizar o estado no SQLite.

A implementação deverá evitar deixar o ambiente parcialmente restaurado. Uma estratégia recomendada é extrair primeiro para um diretório temporário de preparação e só depois substituir o ambiente de trabalho.

Se o backup estiver ausente, corrompido ou incompatível, a restauração deve falhar de forma explícita. Não deve apagar o ambiente existente antes de saber que há uma cópia válida para recuperação.

## 7. Versionamento independente

Cada distribuição possui seu próprio ciclo de versão.

Atualizar Rust não atualiza automaticamente Python ou GCC. Cada versão ativa deve estar associada ao backup limpo correspondente.

O registro deve permitir identificar, no mínimo:

- identificador da distribuição;
- versão da distribuição;
- sistema e arquitetura de destino;
- caminho do ambiente de trabalho;
- caminho do backup;
- hash do backup;
- estado atual.

A política de retenção de backups antigos e a possibilidade de manter várias versões instaladas ainda precisam ser definidas. Não presumir que atualizar uma distribuição autoriza apagar imediatamente todas as versões anteriores.

## 8. SQLite

Banco proposto: `Database/distributions.sqlite`.

O banco mantém o catálogo e o estado administrativo das distribuições. Não armazena binários, bibliotecas ou arquivos compactados.

O schema deverá contemplar entidades equivalentes a:

- **distributions:** identidade, nome e descrição da distribuição;
- **distribution_versions:** versão, plataforma, arquitetura e estado;
- **distribution_paths:** caminhos do ambiente e do backup;
- **distribution_backups:** hash, tamanho, formato e verificação do backup;
- **distribution_operations:** histórico de preparação, verificação, restauração e falhas.

Esses nomes são uma proposta conceitual, não um schema SQL já aprovado ou implementado. O desenho definitivo deverá evitar duplicação desnecessária e documentar as relações entre tabelas.

## 9. Relação com outros componentes

### Filesystem Manager

O Distribution Manager localiza e prepara os arquivos da distribuição. O Filesystem Manager continua responsável pelas operações de filesystem necessárias para montar e disponibilizar uma raiz de execução isolada.

Uma distribuição não é, por si só, uma colmeia em execução nem comprova que o isolamento do filesystem está completo.

### Dependency Manager

O Dependency Manager verifica os requisitos declarados e descobertos da distribuição, suas versões e compatibilidade com o ambiente de destino. Ele mantém seu próprio catálogo em Database/dependencies.sqlite e referencia a distribuição por identificador estável; não administra backups, não restaura arquivos e não instala silenciosamente dependências no host. Consulte [Dependency Manager](DEPENDENCY_MANAGER.md).

### Process Manager

O Process Manager executa os comandos e processos dentro do ambiente preparado, respeitando o contrato de execução e as camadas de isolamento disponíveis. A liberação da execução deverá ocorrer após o Core receber um resultado READY do Dependency Manager para os requisitos obrigatórios do escopo solicitado.

### Core

O Core coordena o ciclo de vida geral do Sandbox. A integração deverá ocorrer por contratos explícitos, sem concentrar a lógica específica de distribuições no Core.

## 10. Segurança e integridade

A implementação deverá:

- aceitar somente caminhos de extração contidos no diretório de destino;
- rejeitar caminhos absolutos e entradas com traversal, como componentes `..`;
- tratar links simbólicos e permissões de arquivos de forma explícita;
- limitar tamanho total e quantidade de entradas extraídas;
- verificar o hash do backup antes da restauração;
- impedir duas operações conflitantes sobre a mesma distribuição;
- não seguir caminhos externos ao diretório administrado;
- nunca remover diretórios de projetos do usuário durante restauração.

O ZIP é uma forma prática de guardar e recuperar o estado limpo, mas a extração precisa ser validada. Não se deve tratar qualquer arquivo ZIP como seguro apenas por estar dentro da pasta do Sandbox.

## 11. Dependências e implementação

O runtime principal do Grifo Sandbox permanece em C11. O Distribution Manager deverá seguir essa direção e integrar-se ao runtime por interfaces próprias. O uso de Debian/APT não exige reescrever o runtime em outra linguagem: o Sandbox pode administrar o ciclo de vida do rootfs e invocar ferramentas do ambiente por meio do Process Manager, com contratos explícitos.

SQLite será usado para o catálogo. A biblioteca ou estratégia de compactação e extração ZIP ainda não foi escolhida; essa decisão deverá considerar manutenção, portabilidade, segurança e impacto real nas dependências.

Não é necessário um agente de IA para catalogar, verificar ou restaurar distribuições. Essas operações são responsabilidades determinísticas do próprio Sandbox.

## 12. Estado e próximos passos

Tudo neste documento descreve a arquitetura proposta. Nenhuma distribuição Rust, Python ou GCC, backup ZIP, tabela SQLite ou rotina de restauração é considerada implementada apenas por estar documentada.

Sequência sugerida:

1. [ ] Definir a estrutura real de arquivos de Rust, Python e GCC para Linux x86_64.
2. [ ] Definir o contrato público do Distribution Manager.
3. [ ] Escolher e documentar a estratégia segura de ZIP.
4. [ ] Definir o schema SQLite e suas relações.
5. [ ] Implementar cadastro e consulta de distribuições.
6. [ ] Implementar verificação de integridade dos backups.
7. [ ] Implementar preparação e restauração segura.
8. [ ] Testar restauração sem afetar arquivos de projetos.
9. [ ] Integrar com Filesystem Manager e Process Manager por contratos explícitos.
10. [ ] Validar cada distribuição e versão em Linux x86_64.

Consulte também [Filesystem Manager](FILESYSTEM_MANAGER.md), que mantém a responsabilidade pelas operações de filesystem dos ambientes de execução, e [Dependency Manager](DEPENDENCY_MANAGER.md), responsável por verificar os requisitos e a compatibilidade das ferramentas.
