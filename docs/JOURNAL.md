# Journal de operações (Etapa 4)

Registro append-only em arquivo, pilha LIFO, sem depender de SQLite.
É a base transacional que o SQLite próprio vai substituir por dentro,
mantendo o contrato.

## Schema v1

Uma operação por linha: `id<TAB>estado<TAB>descricao`.
Consumo grava `id<TAB>consumed<TAB>-`. A pilha é o conjunto de ids
sem consumo; o topo é o maior id (último a entrar, primeiro a sair).

## Recuperação

Linha sem fim de linha é parcial de crash: ignorada na leitura e
truncada antes do próximo anexo — fechá-la a tornaria uma operação
válida falsa. Ids são sequenciais a partir do maior id do arquivo.

## Migração

Quando o SQLite próprio entrar, ele importa o journal v1 linha a
linha na mesma ordem; o formato de arquivo continua sendo a fonte
de recuperação. Concorrência entre escritores ainda não é tratada:
um escritor por journal nesta etapa.
