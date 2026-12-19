#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "grifo_sandbox/dependency.h"

int main(void)
{
    char dir[] = "/tmp/grifo-gate-XXXXXX";
    char db[256];
    gs_dependency_manager_t manager = GS_DEPENDENCY_MANAGER_INIT;
    gs_dependency_tree_result_t result;
    const char *search[] = {"/usr/lib/x86_64-linux-gnu", "/lib/x86_64-linux-gnu"};

    assert(mkdtemp(dir) != NULL);
    snprintf(db, sizeof db, "%s/catalog.sqlite", dir);
    assert(gs_dependency_manager_open(&manager, db) == 0);

    /* /bin/true: dependências do sistema resolvem -> READY. */
    assert(gs_dependency_gate(&manager, "PROGRAM", "true", "/bin/true",
                              NULL, search, 2, &result) == 0);
    printf("gate /bin/true: %s nodes=%zu unresolved=%zu\n",
           gs_dependency_status_string(result.status),
           result.node_count, result.unresolved_count);
    assert(result.status == GS_DEP_READY);

    /* Programa inexistente: análise não completa -> UNKNOWN, nunca READY. */
    (void)gs_dependency_gate(&manager, "PROGRAM", "missing",
                             "/definitely/not/a/program",
                             NULL, search, 2, &result);
    printf("gate missing: %s\n", gs_dependency_status_string(result.status));
    assert(result.status != GS_DEP_READY);

    gs_dependency_manager_close(&manager);
    printf("test_dependency_gate: ok\n");
    return 0;
}
