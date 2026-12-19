#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "grifo_sandbox/distribution.h"

static int listed_count;
static void count_listed(const char *directory,
                         const gs_distribution_info_t *info, void *context)
{
    (void)directory; (void)context;
    assert(strcmp(info->name, "python") == 0);
    listed_count++;
}

int main(void)
{
    char catalog[] = "/tmp/grifo-distribution-test-XXXXXX";
    char distro[512], bin_dir[600], entry[700], backup[600], restored[600];
    gs_distribution_info_t info;
    FILE *file;

    assert(mkdtemp(catalog) != NULL);
    snprintf(distro, sizeof(distro), "%s/python", catalog);
    snprintf(bin_dir, sizeof(bin_dir), "%s/bin", distro);
    snprintf(entry, sizeof(entry), "%s/python", bin_dir);
    snprintf(backup, sizeof(backup), "%s-backup", catalog);
    snprintf(restored, sizeof(restored), "%s-restored", catalog);
    assert(mkdir(distro, 0755) == 0);
    assert(mkdir(bin_dir, 0755) == 0);
    file = fopen(entry, "wb");
    assert(file != NULL);
    assert(fwrite("fake-python", 1, 11, file) == 11);
    assert(fclose(file) == 0);

    memset(&info, 0, sizeof(info));
    snprintf(info.name, sizeof(info.name), "python");
    snprintf(info.version, sizeof(info.version), "3.12.3");
    snprintf(info.platform, sizeof(info.platform), "linux");
    snprintf(info.architecture, sizeof(info.architecture), "x86_64");
    snprintf(info.entry, sizeof(info.entry), "bin/python");
    info.kind = GS_DISTRIBUTION_KIND_PROCESS;

    assert(gs_distribution_register(distro, &info) == GS_DISTRIBUTION_OK);
    assert(gs_distribution_verify(distro) == GS_DISTRIBUTION_OK);
    listed_count = 0;
    assert(gs_distribution_list(catalog, count_listed, NULL) ==
           GS_DISTRIBUTION_OK);
    assert(listed_count == 1);

    /* Backup verificado, adulteração detectada, restauração íntegra. */
    assert(gs_distribution_backup(distro, backup) == GS_DISTRIBUTION_OK);
    file = fopen(entry, "ab");
    assert(file != NULL);
    assert(fputc('x', file) == 'x');
    assert(fclose(file) == 0);
    assert(gs_distribution_verify(distro) == GS_DISTRIBUTION_ERROR_INTEGRITY);
    assert(gs_distribution_backup(distro, restored) ==
           GS_DISTRIBUTION_ERROR_INTEGRITY);
    assert(gs_distribution_restore(backup, restored) == GS_DISTRIBUTION_OK);
    assert(gs_distribution_verify(restored) == GS_DISTRIBUTION_OK);

    /* Entrada com traversal é recusada no registro. */
    snprintf(info.entry, sizeof(info.entry), "../fora");
    assert(gs_distribution_register(distro, &info) ==
           GS_DISTRIBUTION_ERROR_INVALID_ARGUMENT);

    printf("test_distribution: ok\n");
    return 0;
}
