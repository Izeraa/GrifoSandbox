#ifndef GRIFO_SANDBOX_JOURNAL_H
#define GRIFO_SANDBOX_JOURNAL_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Registro de operações em pilha LIFO, persistido em arquivo
   append-only: cada linha é "id<TAB>estado<TAB>descricao".
   É a base do SQLite próprio da Etapa 4 sem depender de SQLite:
   schema e migração documentados em docs/JOURNAL.md. */
typedef enum gs_journal_status {
    GS_JOURNAL_OK = 0,
    GS_JOURNAL_ERROR_INVALID_ARGUMENT,
    GS_JOURNAL_ERROR_IO,
    GS_JOURNAL_ERROR_EMPTY
} gs_journal_status_t;
typedef struct gs_journal_entry {
    uint64_t id;
    char state[32];
    char description[256];
} gs_journal_entry_t;
/* Empilha operação; id é sequencial a partir do arquivo. */
gs_journal_status_t gs_journal_push(const char *path, const char *state,
                                    const char *description,
                                    uint64_t *out_id);
/* Desempilha a última operação (LIFO) marcando-a consumida. */
gs_journal_status_t gs_journal_pop(const char *path,
                                   gs_journal_entry_t *out_entry);
/* Lê a última operação sem consumir. */
gs_journal_status_t gs_journal_peek(const char *path,
                                    gs_journal_entry_t *out_entry);
#ifdef __cplusplus
}
#endif
#endif
