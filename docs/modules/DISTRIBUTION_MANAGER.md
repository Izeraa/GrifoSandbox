# Distribution Manager

**Estado:** primeiro degrau implementado — catálogo por manifesto
com integridade SHA-256; restante desta proposta continua futuro.

Implementado: `include/grifo_sandbox/distribution.h` e
`src/runtime/distribution.c` (SHA-256 próprio, sem dependência).
Cada distribuição é um diretório com `grifo-distribution.txt`
(nome, versão, plataforma, arquitetura, tipo process/debian, arquivo
de entrada e SHA-256 da entrada gravado no registro). API:
`gs_distribution_register`, `gs_distribution_inspect`,
`gs_distribution_verify` (recalcula o hash; divergência recusa) e
`gs_distribution_list`. CLI oficial:
`grifo-sandbox distro register DIR NOME VERSAO ENTRADA [process|debian]`,
`distro list CATALOGO`, `distro verify DIR`.
Provado: registro, listagem, verificação com hash idêntico ao
`sha256sum` do sistema e recusa após adulterar um byte da entrada.
Backup e restauração implementados no mesmo degrau:
`gs_distribution_backup` verifica, copia a árvore recursivamente
(recusando symlinks e recusando destino dentro da própria origem) e verifica a cópia; `gs_distribution_restore`
só restaura de backup verificado e verifica o destino. CLI:
`distro backup DIR BACKUP` e `distro restore BACKUP DIR`. Provado:
backup, adulteração detectada no original, restauração íntegra e
executável restaurado funcionando.
Ainda não: SQLite, download/preparação e
integração Debian/APT.

## 1. Objetivo

O Distribution Manager administra ambientes e distribuições locais do Grifo Sandbox. Ele preserva distribuições de processos especializadas e independentes, como Rust, Python e GCC, e distingue Debian como um ambiente Linux especial de propósito geral, baseado em rootfs próprio. Debian não é uma base comum obrigatória para as distribuições de processos e não inicia um gerenciador completo de distribuições Linux. APT/dpkg, quando integrados futuramente, deverão operar somente dentro do rootfs Debian.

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

## 2.1 Ambiente Debian especial

Debian terá uma posição técnica diferente das distribuições de processos. Não será tratado apenas como mais um pacote de ferramentas: será um ambiente Linux de propósito geral, baseado em um rootfs próprio e administrado pelo Grifo Sandbox.

As distribuições de processos, como Rust, Python e GCC, continuam existindo como ambientes especializados e independentes. Elas não serão removidas nem obrigadas a depender do Debian. Cada uma mantém seu propósito e seu ciclo de vida.

A ideia de um ambiente Debian é oferecer, quando necessário, uma base familiar com ferramentas e utilitários de sistema e suporte ao APT/dpkg dentro do próprio rootfs. Isso não significa transformar o Grifo Sandbox em um gerenciador completo de distribuições Linux, nem implementar agora uma plataforma avançada de imagens, snapshots ou gerenciamento de pacotes.

### Limites desta etapa

- Registrar Debian como um tipo especial de ambiente, distinto das distribuições de processos.
- Preservar a separação entre o rootfs Debian e o sistema hospedeiro.
- Manter qualquer estado do APT/dpkg dentro desse rootfs, sem alterar o banco de pacotes do host.
- Deixar a escolha da versão Debian, o método de bootstrap e a integração efetiva do APT para uma etapa posterior.
- Não exigir Docker, Podman ou outro gerenciador de containers dentro do ambiente.

O Grifo Sandbox continua sendo responsável pela preparação do filesystem e pela execução controlada dos processos. Debian fornece o espaço de usuário e suas ferramentas; não fornece, por si só, o isolamento.

A implementação inicial não precisa oferecer atualização automática, snapshots sofisticados, múltiplas versões Debian ou gerenciamento completo de repositórios. Essas possibilidades ficam fora do escopo atual.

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


### 3.1 Acesso pelo CLI, scripts e binário nativo

O Distribution Manager não terá uma interface administrativa paralela. Suas operações serão expostas pelo contrato público do Grifo Sandbox e poderão ser acionadas pelo CLI oficial.

As operações administrativas previstas incluem:

- listar distribuições e versões disponíveis;
- inspecionar estado, plataforma, arquitetura e caminhos registrados;
- verificar a integridade do backup;
- preparar uma distribuição a partir de uma origem explicitamente informada;
- restaurar o ambiente de trabalho a partir de um backup validado.

Exemplos ilustrativos de comandos (a sintaxe final ainda não foi definida):

```sh
grifo-sandbox distro list
grifo-sandbox distro inspect rust
grifo-sandbox distro verify rust
grifo-sandbox distro restore rust
```

Esses exemplos descrevem operações desejadas, não comandos já implementados. O comando de restauração deverá recusar operações enquanto houver processos usando a distribuição e nunca poderá aceitar um destino arbitrário fora da área administrada.

Os scripts `.sh` deverão apenas localizar e chamar o CLI oficial, encaminhando argumentos, saída e código de retorno sem reproduzir regras de negócio. O executável nativo `.bin` será compilado a partir do mesmo ponto de entrada do CLI. Os três meios deverão produzir os mesmos efeitos e respeitar as mesmas validações e controles de segurança.

Para automação, o CLI deverá oferecer saída estruturada estável (por exemplo JSON), além da saída legível para pessoas. Erros não poderão ser convertidos em sucesso por wrappers; códigos de saída deverão ser preservados.

A administração de distribuições não autoriza o CLI, scripts ou binário a contornar o Core, o Dependency Manager, o Filesystem Manager ou as políticas de isolamento do Process Manager.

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
│   ├── GCC/
│   │   ├── Environment/
│   │   └── Backup.zip
│   └── Debian/
│       └── Rootfs/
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

## Falsa distro SQLite

Primeira falsa distro de biblioteca: `scripts/build-sqlite-distro.sh`
monta a distribuição `sqlite` 3.55.0 (entrada estática em
`bin/sqlite-entry`, fonte em `distros/sqlite/entry.c`, biblioteca
copiada do MyFriend por `scripts/build-sqlite.sh`), registra com
manifesto e hash, e ela executa verificada dentro da caixa:

```sh
scripts/build-sqlite-distro.sh
./build/grifo-sandbox run --user-namespace --distro build/distros/sqlite --
./build/grifo-sandbox run --user-namespace --distro build/distros/sqlite -- "SELECT 40+2"
```

## Falsas distros Rust, GCC e Python

Receitas na ordem pedida pelo Izera: Rust, depois GCC, depois
Python. Cada receita copia a ferramenta já instalada na máquina
com o fecho de bibliotecas, registra com manifesto e hash, e não
baixa nem instala nada no host:

```sh
scripts/build-rust-distro.sh    # rustc + cargo + sysroot
scripts/build-gcc-distro.sh     # gcc + cc1 + headers + CRT
scripts/build-python-distro.sh  # python3 + biblioteca padrão
./build/grifo-sandbox run --user-namespace --distro build/distros/gcc -- -o /work/prova /work/prova.c
./build/grifo-sandbox run --user-namespace --distro build/distros/python -- -c "print(40+2)"
```

Provado: GCC compilou dentro da caixa e o programa retornou 42;
Python imprimiu 42; Rust 1.100.1 compilou dentro da caixa
(`rustc work/prova.rs`, com cc/ld da receita e PATH=/usr/bin:/bin)
e o programa imprimiu 42.

## Debian, a falsa distro especial

`scripts/build-debian-distro.sh` baixa o rootfs oficial do Debian
bookworm (imagem LXC, SHA-256 conferido contra o SHA256SUMS da
origem), extrai para a pasta e registra como `kind=debian`, entrada
`bin/bash`. É a exceção consciente: ambiente Linux geral, com APT
funcionando só lá dentro — provado instalando o pacote `hello` de
dentro da caixa. Ajustes da receita: `APT::Sandbox::User "root"`
(user namespace mapeia um uid só, o `_apt` não existe lá dentro) e
`resolv.conf` real no lugar do symlink para o systemd. Rede: o Debian roda sempre com a rede da máquina por padrão
(`--network host`, que é o padrão de toda execução); só fica sem
rede se quem executa pedir `--network none` explicitamente. A
receita copia `resolv.conf` e `hosts` do host para o DNS funcionar
lá dentro.
