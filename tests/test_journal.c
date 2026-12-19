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
    puts("test_journal: ok");
    return 0;
}
