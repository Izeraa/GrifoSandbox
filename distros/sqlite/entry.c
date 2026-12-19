/* Entrada da falsa distro SQLite: biblioteca como distribuição de
   processo. Sem argumento responde a versão; com um SQL, executa
   em banco em memória e imprime a primeira coluna de cada linha. */
#include <stdio.h>
#include "sqlite3.h"

static int print_row(void *unused, int columns, char **values, char **names)
{
    (void)unused; (void)names;
    if (columns > 0 && values[0] != NULL)
        puts(values[0]);
    return 0;
}

int main(int argc, char **argv)
{
    sqlite3 *db;
    char *error = NULL;
    if (argc < 2) {
        printf("sqlite %s\n", sqlite3_libversion());
        return 0;
    }
    if (sqlite3_open(":memory:", &db) != SQLITE_OK)
        return 1;
    if (sqlite3_exec(db, argv[1], print_row, NULL, &error) != SQLITE_OK) {
        fprintf(stderr, "sqlite: %s\n", error ? error : "erro");
        return 1;
    }
    sqlite3_close(db);
    return 0;
}
