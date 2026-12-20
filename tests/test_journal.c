#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "grifo_sandbox/journal.h"
int main(void)
{
    char path[] = "/tmp/grifo-journal-test-XXXXXX";
    int fd = mkstemp(path);
    uint64_t id;
    gs_journal_entry_t entry;
    FILE *file;
    assert(fd >= 0);
    close(fd);
    unlink(path);
    assert(gs_journal_peek(path, &entry) == GS_JOURNAL_ERROR_EMPTY);
    assert(gs_journal_push(path, "started", "run echo", &id) == GS_JOURNAL_OK && id == 1);
    assert(gs_journal_push(path, "started", "run sleep", &id) == GS_JOURNAL_OK && id == 2);
    /* LIFO: último a entrar é o primeiro a sair. */
    assert(gs_journal_pop(path, &entry) == GS_JOURNAL_OK);
    assert(entry.id == 2 && strcmp(entry.description, "run sleep") == 0);
    assert(gs_journal_peek(path, &entry) == GS_JOURNAL_OK && entry.id == 1);
    /* Linha parcial de crash no fim é ignorada na recuperação. */
    file = fopen(path, "a");
    fputs("3\tstarted\tsem-fim", file);
    fclose(file);
    assert(gs_journal_pop(path, &entry) == GS_JOURNAL_OK && entry.id == 1);
    assert(gs_journal_pop(path, &entry) == GS_JOURNAL_ERROR_EMPTY);
    unlink(path);

    /* Campos invalidos sao recusados em vez de gravar linha irrecuperavel. */
    {
        char big[GS_JOURNAL_DESCRIPTION_MAX + 8];
        char state_big[GS_JOURNAL_STATE_MAX + 8];
        memset(big, 'd', sizeof(big) - 1); big[sizeof(big) - 1] = '\0';
        memset(state_big, 's', sizeof(state_big) - 1);
        state_big[sizeof(state_big) - 1] = '\0';
        assert(gs_journal_push(path, "ok", big, &id) ==
               GS_JOURNAL_ERROR_INVALID_ARGUMENT);
        assert(gs_journal_push(path, state_big, "x", &id) ==
               GS_JOURNAL_ERROR_INVALID_ARGUMENT);
        assert(gs_journal_push(path, "a\nb", "x", &id) ==
               GS_JOURNAL_ERROR_INVALID_ARGUMENT);
        assert(gs_journal_push(path, "a\tb", "x", &id) ==
               GS_JOURNAL_ERROR_INVALID_ARGUMENT);
        assert(gs_journal_push(path, "", "x", &id) ==
               GS_JOURNAL_ERROR_INVALID_ARGUMENT);
        assert(gs_journal_push(path, "consumed", "x", &id) ==
               GS_JOURNAL_ERROR_INVALID_ARGUMENT);
        assert(gs_journal_peek(path, &entry) == GS_JOURNAL_ERROR_EMPTY);
    }

    /* Antes, so as primeiras 4096 operacoes eram lembradas: a pilha ficava
       errada em silencio. 6000 empilhadas, desempilhadas em ordem LIFO. */
    {
        int i;
        char text[32];
        for (i = 1; i <= 6000; i++) {
            snprintf(text, sizeof(text), "op-%d", i);
            assert(gs_journal_push(path, "started", text, &id) == GS_JOURNAL_OK);
            assert(id == (uint64_t)i);
        }
        assert(gs_journal_peek(path, &entry) == GS_JOURNAL_OK && entry.id == 6000);
        for (i = 6000; i >= 1; i--) {
            snprintf(text, sizeof(text), "op-%d", i);
            assert(gs_journal_pop(path, &entry) == GS_JOURNAL_OK);
            assert(entry.id == (uint64_t)i && strcmp(entry.description, text) == 0);
        }
        assert(gs_journal_pop(path, &entry) == GS_JOURNAL_ERROR_EMPTY);
    }
    unlink(path);

    /* Linha antiga longa demais (arquivo de versao anterior): ignorada, mas
       o id dela nao pode ser reaproveitado, e o resto dela nao vira linha. */
    {
        int i;
        file = fopen(path, "w");
        assert(file != NULL);
        fprintf(file, "7\tstarted\t");
        for (i = 0; i < 700; i++) fputc('x', file);
        fputs("\n8\tstarted\tvalida\n", file);
        fclose(file);
        assert(gs_journal_peek(path, &entry) == GS_JOURNAL_OK && entry.id == 8);
        assert(gs_journal_push(path, "started", "nova", &id) == GS_JOURNAL_OK);
        assert(id == 9);
    }
    unlink(path);
    puts("test_journal: ok");
    return 0;
}
