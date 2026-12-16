#define _POSIX_C_SOURCE 200809L
#include "grifo_sandbox/dependency.h"
#include <assert.h>
#include <sqlite3.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    char database_path[] = "/tmp/grifo-ancestral-rpath-XXXXXX";
    int fd;
    gs_dependency_manager_t manager = {0};
    gs_dependency_tree_result_t tree;
    sqlite3_stmt *stmt = NULL;
    sqlite3 *db;

    assert(argc == 2);
    fd = mkstemp(database_path);
    assert(fd >= 0);
    close(fd);
    assert(unlink(database_path) == 0);
    assert(gs_dependency_manager_open(&manager, database_path) == 0);
    assert(gs_dependency_build_tree(&manager, "PROGRAM", "ancestral-rpath",
                                    argv[1], NULL, 0, &tree) == 0);
    assert(tree.graph_id > 0);
    assert(tree.status == GS_DEP_UNKNOWN);
    db = (sqlite3 *)manager.database;

    assert(sqlite3_prepare_v2(db,
        "SELECT e.state, n.path FROM dependency_graph_edges e "
        "JOIN dependency_graph_nodes n ON n.id=e.child_node_id "
        "WHERE e.graph_id=?1 AND e.dependency_name='libgrifo_ancestral_leaf.so' "
        "ORDER BY e.id LIMIT 1;", -1, &stmt, NULL) == SQLITE_OK);
    sqlite3_bind_int64(stmt, 1, tree.graph_id);
    assert(sqlite3_step(stmt) == SQLITE_ROW);
    assert(sqlite3_stricmp((const char *)sqlite3_column_text(stmt, 0),
                           "RESOLVED") == 0);
    assert(strstr((const char *)sqlite3_column_text(stmt, 1),
                  "/middle_candidate/libgrifo_ancestral_leaf.so") != NULL);
    sqlite3_finalize(stmt);

    gs_dependency_manager_close(&manager);
    assert(unlink(database_path) == 0);
    puts("test_dependency_ancestral_rpath: nearest inherited RPATH matches glibc");
    return 0;
}
