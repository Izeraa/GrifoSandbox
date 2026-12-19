# SQLite vendorizado

`sqlite3.c` e `sqlite3.h` são a amalgamation do SQLite 3.55.0,
gerada em 2026-12-19 a partir de `sqlite-src-3550000.zip`, copiado
da raiz do repositório MyFriend do Izera
(sha256 do zip: 253298b330bb5c78035db3334610b7aad3f03f92f6079a667ab22d58e3c91a8f).
SQLite é domínio público.

Nem o zip (15 MB, binário) nem o `sqlite3.c` gerado (9,8 MB) cabem
no caminho de envio do repositório. A cópia é feita por script com
hash conferido, e os arquivos gerados ficam fora do Git:

```sh
scripts/build-sqlite.sh
# baixa o zip do MyFriend, confere o sha256, gera a amalgamation
# em third_party/sqlite/sqlite3.c + sqlite3.h
```

Uso: Etapa 4 (SQLite próprio do Core/LIFO) e Dependency Manager,
sem depender do `sqlite3.h` instalado na máquina — importante no
PC modesto. Provado compilando e consultando: `sqlite 3.55.0`.
