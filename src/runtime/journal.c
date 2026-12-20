#define _POSIX_C_SOURCE 200809L
#include "grifo_sandbox/journal.h"

#include <errno.h>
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

/* Referencia a uma operacao ainda empilhada: so o id e onde a linha
   comeca no arquivo (16 bytes), nao a entrada inteira. A pilha pode ter
   milhoes de linhas sem estourar a memoria nem a pilha de chamadas. */
typedef struct open_ref {
    uint64_t id;
    long offset;
} open_ref_t;

static void note_max_id(const char *line, uint64_t *max_id)
{
    char *end = NULL;
    uint64_t id = strtoull(line, &end, 10);
    if (end != line && *end == '\t' && id > *max_id)
        *max_id = id;
}

static gs_journal_status_t scan(const char *path, uint64_t *max_id,
                                gs_journal_entry_t *top, int *has_top)
{
    FILE *file = fopen(path, "r");
    char line[512];
    open_ref_t *open_refs = NULL;
    size_t open_count = 0, open_capacity = 0;
    int skipping = 0;
    gs_journal_status_t status = GS_JOURNAL_OK;
    *max_id = 0;
    *has_top = 0;
    if (file == NULL)
        /* arquivo novo: pilha vazia; qualquer outro erro e de E/S */
        return errno == ENOENT ? GS_JOURNAL_OK : GS_JOURNAL_ERROR_IO;
    for (;;) {
        long offset = ftell(file);
        size_t length;
        int complete;
        gs_journal_entry_t entry;
        if (fgets(line, sizeof(line), file) == NULL)
            break;
        length = strlen(line);
        complete = length > 0 && line[length - 1] == '\n';
        if (skipping) {
            /* resto de uma linha longa demais: descarta ate o fim dela */
            if (complete)
                skipping = 0;
            continue;
        }
        if (!complete) {
            if (feof(file))
                break; /* linha parcial de crash no fim do arquivo: ignora */
            /* linha maior que o buffer: nao e valida, mas o id dela nao pode
               ser reaproveitado por uma operacao nova */
            note_max_id(line, max_id);
            skipping = 1;
            continue;
        }
        if (parse_line(line, &entry) != 0)
            continue; /* linha corrompida: ignora */
        if (entry.id > *max_id)
            *max_id = entry.id;
        if (strcmp(entry.state, "consumed") == 0) {
            size_t i = open_count;
            while (i-- > 0) {
                if (open_refs[i].id == entry.id) {
                    memmove(&open_refs[i], &open_refs[i + 1],
                            (open_count - i - 1) * sizeof(open_refs[0]));
                    open_count--;
                    break;
                }
            }
        } else {
            if (open_count == open_capacity) {
                size_t capacity = open_capacity == 0 ? 64 : open_capacity * 2;
                open_ref_t *grown = realloc(open_refs,
                                            capacity * sizeof(open_refs[0]));
                if (grown == NULL) {
                    status = GS_JOURNAL_ERROR_IO;
                    break;
                }
                open_refs = grown;
                open_capacity = capacity;
            }
            open_refs[open_count].id = entry.id;
            open_refs[open_count].offset = offset;
            open_count++;
        }
    }
    if (status == GS_JOURNAL_OK && open_count > 0) {
        /* O topo e a ultima referencia aberta: relê so essa linha. */
        if (fseek(file, open_refs[open_count - 1].offset, SEEK_SET) == 0 &&
            fgets(line, sizeof(line), file) != NULL &&
            parse_line(line, top) == 0)
            *has_top = 1;
        else
            status = GS_JOURNAL_ERROR_IO;
    }
    free(open_refs);
    fclose(file);
    return status;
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
    /* fsync: sem ele a "recuperacao apos crash" so vale para queda do
       processo, nao para queda de energia/kernel. */
    if (fprintf(file, "%llu\t%s\t%s\n", (unsigned long long)id, state,
                description) < 0 || fflush(file) != 0 ||
        fsync(fileno(file)) != 0) {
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
        state[0] == '\0' || strlen(state) >= GS_JOURNAL_STATE_MAX ||
        strpbrk(state, "\t\n\r") != NULL ||
        strlen(description) >= GS_JOURNAL_DESCRIPTION_MAX ||
        strchr(description, '\n') != NULL ||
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
    {
        gs_journal_status_t status = scan(path, &max_id, out_entry, &has_top);
        if (status != GS_JOURNAL_OK)
            return status;
    }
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
