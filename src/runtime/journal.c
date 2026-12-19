#define _POSIX_C_SOURCE 200809L
#include "grifo_sandbox/journal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/file.h>

/* Formato v1: linhas "id<TAB>estado<TAB>descricao"; consumo grava
   linha "id<TAB>consumed<TAB>-". A pilha é o conjunto de ids sem
   consumo, topo = maior id. Recuperação após crash: linha parcial
   no fim é ignorada na leitura. */

static int parse_line(char *line, gs_journal_entry_t *entry)
{
    char *tab1 = strchr(line, '\t');
    char *tab2;
    char *end = NULL;
    if (tab1 == NULL)
        return -1;
    tab2 = strchr(tab1 + 1, '\t');
    if (tab2 == NULL)
        return -1;
    entry->id = strtoull(line, &end, 10);
    if (end != tab1)
        return -1;
    *tab2 = '\0';
    snprintf(entry->state, sizeof(entry->state), "%s", tab1 + 1);
    tab2[strcspn(tab2 + 1, "\n") + 1] = '\0';
    snprintf(entry->description, sizeof(entry->description), "%s", tab2 + 1);
    return 0;
}

static gs_journal_status_t scan(const char *path, uint64_t *max_id,
                                gs_journal_entry_t *top, int *has_top)
{
    FILE *file = fopen(path, "r");
    char line[512];
    uint64_t consumed[4096];
    size_t consumed_count = 0;
    gs_journal_entry_t entries[4096];
    size_t count = 0;
    size_t i;
    *max_id = 0;
    *has_top = 0;
    if (file == NULL)
        return GS_JOURNAL_OK; /* arquivo novo: pilha vazia */
    while (fgets(line, sizeof(line), file) != NULL) {
        gs_journal_entry_t entry;
        if (strchr(line, '\n') == NULL)
            continue; /* sem fim de linha: parcial de crash ou longa */
        if (parse_line(line, &entry) != 0)
            continue; /* linha parcial de crash: ignora */
        if (entry.id > *max_id)
            *max_id = entry.id;
        if (strcmp(entry.state, "consumed") == 0) {
            if (consumed_count < 4096)
                consumed[consumed_count++] = entry.id;
        } else if (count < 4096) {
            entries[count++] = entry;
        }
    }
    fclose(file);
    for (i = count; i-- > 0;) {
        size_t j;
        int is_consumed = 0;
        for (j = 0; j < consumed_count; j++)
            if (consumed[j] == entries[i].id)
                is_consumed = 1;
        if (!is_consumed) {
            *top = entries[i];
            *has_top = 1;
            break;
        }
    }
    return GS_JOURNAL_OK;
}

static gs_journal_status_t append_line(const char *path, uint64_t id,
                                       const char *state,
                                       const char *description)
{
    FILE *file = fopen(path, "a+");
    if (file == NULL)
        return GS_JOURNAL_ERROR_IO;
    /* Recuperação: linha parcial de crash é truncada antes de
       anexar; fechá-la a tornaria uma operação válida falsa. */
    if (fseek(file, 0, SEEK_END) == 0 && ftell(file) > 0) {
        long size = ftell(file);
        long pos = size;
        while (pos > 0 && fseek(file, pos - 1, SEEK_SET) == 0 &&
               fgetc(file) != '\n')
            pos--;
        if (pos < size) {
            fflush(file);
            if (ftruncate(fileno(file), pos) != 0) {
                fclose(file);
                return GS_JOURNAL_ERROR_IO;
            }
        }
        fseek(file, 0, SEEK_END);
    }
    if (fprintf(file, "%llu\t%s\t%s\n", (unsigned long long)id, state,
                description) < 0 || fflush(file) != 0) {
        fclose(file);
        return GS_JOURNAL_ERROR_IO;
    }
    return fclose(file) == 0 ? GS_JOURNAL_OK : GS_JOURNAL_ERROR_IO;
}

/* Concorrência entre escritores: lock exclusivo no arquivo
   "<journal>.lock" durante ler+anexar, para dois processos não
   calcularem o mesmo id nem misturarem linhas. */
static int journal_lock(const char *path)
{
    char lock_path[1024];
    int fd;
    snprintf(lock_path, sizeof(lock_path), "%s.lock", path);
    fd = open(lock_path, O_CREAT | O_RDWR, 0600);
    if (fd < 0)
        return -1;
    if (flock(fd, LOCK_EX) != 0) {
        close(fd);
        return -1;
    }
    return fd;
}

gs_journal_status_t gs_journal_push(const char *path, const char *state,
                                    const char *description,
                                    uint64_t *out_id)
{
    uint64_t max_id;
    gs_journal_entry_t top;
    int has_top;
    gs_journal_status_t status;
    if (path == NULL || state == NULL || description == NULL ||
        strchr(state, '\t') != NULL || strchr(description, '\n') != NULL ||
        strcmp(state, "consumed") == 0)
        return GS_JOURNAL_ERROR_INVALID_ARGUMENT;
    {
        int lock_fd = journal_lock(path);
        if (lock_fd < 0)
            return GS_JOURNAL_ERROR_IO;
        status = scan(path, &max_id, &top, &has_top);
        if (status == GS_JOURNAL_OK)
            status = append_line(path, max_id + 1, state, description);
        close(lock_fd);
        if (status != GS_JOURNAL_OK)
            return status;
    }
    if (status == GS_JOURNAL_OK && out_id != NULL)
        *out_id = max_id + 1;
    return status;
}

gs_journal_status_t gs_journal_peek(const char *path,
                                    gs_journal_entry_t *out_entry)
{
    uint64_t max_id;
    int has_top;
    if (path == NULL || out_entry == NULL)
        return GS_JOURNAL_ERROR_INVALID_ARGUMENT;
    scan(path, &max_id, out_entry, &has_top);
    return has_top ? GS_JOURNAL_OK : GS_JOURNAL_ERROR_EMPTY;
}

gs_journal_status_t gs_journal_pop(const char *path,
                                   gs_journal_entry_t *out_entry)
{
    int lock_fd;
    gs_journal_status_t status;
    if (path == NULL || out_entry == NULL)
        return GS_JOURNAL_ERROR_INVALID_ARGUMENT;
    lock_fd = journal_lock(path);
    if (lock_fd < 0)
        return GS_JOURNAL_ERROR_IO;
    status = gs_journal_peek(path, out_entry);
    if (status == GS_JOURNAL_OK)
        status = append_line(path, out_entry->id, "consumed", "-");
    close(lock_fd);
    return status;
}
