# Grifo Sandbox — Fundação arquitetural

**Estado:** proposta arquitetural. Não implementado.

## 1. Objetivo

Fornecer ambientes isolados e reutilizáveis nos quais IAs e aplicações possam executar ferramentas, compiladores, testes e comandos sem exigir que todas essas ferramentas estejam instaladas no sistema hospedeiro.

O Sandbox abstrai a implementação interna do runtime. O cliente utiliza um contrato de API estável e não precisa saber se o runtime foi escrito em C, Rust ou outra linguagem.

## 2. Limite de responsabilidade

O Sandbox gerencia ambientes, processos, recursos, isolamento e resultados de execução. Ele não é um agente de IA, não escolhe como uma IA deve trabalhar e não pertence exclusivamente ao Grifo Agent.

O Grifo Sandbox é uma base independente e reutilizável, não um módulo exclusivo de um único produto. Seus consumidores previstos são:

- **Grifo Agent — integração direta e prioritária:** poderá solicitar ambientes, executar ferramentas e compilações, testar resultados e delegar workloads ao Sandbox por meio da API pública.
- **OpenHat — integração futura direta:** poderá reutilizar o runtime e os contratos do Sandbox quando sua arquitetura Linux móvel estiver pronta para essa integração. A compatibilidade com dispositivos móveis/ARM64 não é presumida pela primeira plataforma Linux x86_64 e exigirá trabalho próprio.
- **VulkanFox — benefício indireto:** poderá se beneficiar de ferramentas, compiladores, testes e processos executados pelo Sandbox, normalmente por intermédio de um cliente ou serviço integrador. Isso não torna o Sandbox responsável pelo renderer, pela interface gráfica, pelo Wayland ou pelo runtime gráfico do VulkanFox.
- **MuseCpp e aplicações externas — clientes possíveis:** poderão consumir a mesma API pública sem depender internamente do Grifo Agent.

Essas relações não criam dependência circular: os produtos consumidores dependem do contrato público do Sandbox; o Sandbox não deve depender da lógica interna, da interface ou do ciclo de vida desses produtos.

## 3. Runtime e interface

A linguagem preferencial do runtime principal é C. Essa é uma decisão de direção, não uma implementação existente.

A API deverá permitir, conforme os recursos implementados:
- criar, iniciar, consultar, encerrar e destruir ambientes;
- executar comandos com argumentos estruturados;
- definir diretório de trabalho, variáveis permitidas e limites;
- obter stdout, stderr, código de saída e estado;
- identificar o ambiente e a operação que produziram cada resultado.

O cliente não deve precisar de um terminal interativo. Um terminal poderá ser um cliente opcional da API, não o núcleo do produto.

## 3.1 Interfaces de acesso obrigatórias desde a fundação

O Sandbox deverá oferecer três formas de acesso ao mesmo núcleo e ao mesmo contrato público:

- **CLI/terminal:** comandos para consultar ambientes, preparar e restaurar distribuições, executar programas e inspecionar resultados.
- **Scripts `.sh`:** interface estável e automatizável para shell, CI e integração com outros programas. Os scripts devem chamar o CLI/API oficial, sem duplicar regras de negócio.
- **Executável nativo (`.bin`):** o mesmo ponto de entrada compilado como binário nativo. Não é uma segunda implementação nem um formato de ambiente; é outra forma de distribuir o CLI.

As três interfaces devem compartilhar parsing/validação de argumentos, códigos de saída, mensagens e contratos de operação. A API C11/runtime permanece a fonte de comportamento. O CLI e os scripts não podem contornar os controles de isolamento, autorização ou validação.

O contrato deve ser utilizável tanto por pessoas quanto por automação: saída legível para humanos e um modo estável de saída estruturada (por exemplo JSON) para scripts e clientes. Comandos que alterem ambientes ou executem workloads devem retornar códigos de saída previsíveis e propagar erros sem mascará-los.

O nome, a sintaxe final dos comandos e o formato de empacotamento do binário ainda serão definidos. O `.sh` não deve depender de caminhos absolutos específicos da máquina; deve localizar a instalação de forma previsível e permitir configuração explícita.

**Estado:** requisito arquitetural obrigatório; CLI, scripts e binário ainda não implementados.

## 4. Isolamento Linux

Avaliar e implementar de forma explícita os mecanismos adequados, incluindo namespaces, cgroups, montagem de filesystem, controle de capacidades e seccomp.

Contêineres compartilham o kernel do hospedeiro e não constituem, por si só, uma fronteira perfeita contra código hostil. O modelo de ameaça, os privilégios e os limites precisam ser documentados e testados. Para workloads de maior risco, avaliar uma camada de virtualização adicional.

## 5. Ambientes e persistência

Um ambiente poderá permanecer ativo entre várias chamadas da API durante uma sessão. Isso não significa persistência após reinicialização.

Avaliar tmpfs para filesystem temporário, com limites explícitos. tmpfs pode utilizar swap conforme a configuração do Linux; portanto, não prometer RAM física exclusiva.

Caches e dados que precisem sobreviver ao ciclo de vida do ambiente poderão usar armazenamento persistente configurável. O código do projeto, cache e dados temporários devem ter políticas distintas.

## 6. Compartilhamento entre IAs

Um mesmo ambiente de projeto poderá ser compartilhado por várias IAs. O controle de acesso deverá distinguir leitura, execução e escrita.

A implementação deverá considerar concorrência, operações simultâneas, conflitos de arquivos, identidade do cliente e trilha de auditoria. Compartilhar um ambiente não significa permitir acesso irrestrito ou escrita simultânea sem coordenação.

## 7. SQLite e pilha de execução

O Sandbox terá banco(s) SQLite próprios, com schema, migrações, integridade e documentação dentro desta pasta.

A pilha solicitada é uma estrutura LIFO de execução. Não presumir que ela seja uma fila de tarefas, um escalonador ou um sistema de distribuição. Definir precisamente o significado de push, pop, estados e recuperação antes de implementar.

Operações de aquisição e retirada devem ser transacionais para evitar que clientes concorrentes retirem a mesma entrada. O histórico de execução deve permitir rastrear cliente, ambiente, comando, horário e resultado sem confundir histórico com itens ainda presentes na pilha.

## 8. Autonomia do repositório

O repositório deve permanecer independente e autocontido. Grifo Agent, OpenHat, VulkanFox e outros consumidores integram-se por contratos públicos e adaptadores quando necessários; não devem importar módulos internos nem exigir que o Sandbox conheça seus detalhes de implementação.

A integração direta prioritária é com o Grifo Agent. OpenHat é um consumidor futuro cuja compatibilidade de plataforma deverá ser validada separadamente. VulkanFox é um consumidor indireto: o Sandbox oferece infraestrutura de execução e ferramentas, mas não assume responsabilidades de renderização, interface, gráficos ou sistema de janelas.

Dependências e ferramentas de build devem ser declaradas pelo próprio Sandbox. Nenhum consumidor pode enfraquecer controles de isolamento ou contornar validações por meio de uma integração.

## 9. Regra de mudança

Novos módulos podem ser propostos e desenvolvidos isoladamente. Alterações em módulos existentes, mudanças de contrato e integrações com Grifo Agent, MuseCpp ou Sentinela exigem autorização explícita do responsável pelo projeto. A autorização pode ser contínua dentro de um escopo definido, mas não permite expansão automática dos objetivos nem enfraquecimento de controles de segurança.

## 10. Estado verificável

Este documento registra intenções e decisões iniciais. Não comprova que qualquer funcionalidade foi implementada, compilada, testada ou auditada. A conclusão de funcionalidades segue os critérios de [QUALITY_GATES.md](QUALITY_GATES.md): compilar não basta e SKIP nunca equivale a PASS.
