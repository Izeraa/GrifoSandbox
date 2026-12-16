#define _POSIX_C_SOURCE 200809L

#include "grifo_sandbox/dependency.h"

#include <assert.h>
#include <limits.h>
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    char database_path[] = "/tmp/grifo-absolute-needed-XXXXXX";
    char canonical_library[PATH_MAX];
    int fd;
    gs_dependency_manager_t manager = {0};
    gs_dependency_tree_result_t tree;
    sqlite3_stmt *stmt = NULL;
    sqlite3 *db;

    assert(argc == 3);
    assert(realpath(argv[2], canonical_library) != NULL);
    fd = mkstemp(database_path);
    assert(fd >= 0);
    close(fd);
    assert(unlink(database_path) == 0);

    assert(gs_dependency_manager_open(&manager, database_path) == 0);
    assert(gs_dependency_build_tree(&manager, "PROGRAM", "absolute-needed",
                                    argv[1], NULL, 0, &tree) == 0);
    assert(tree.graph_id > 0);
    assert(tree.status == GS_DEP_UNKNOWN);
    db = (sqlite3 *)manager.database;

    assert(sqlite3_prepare_v2(db,
        "SELECT e.state,n.path FROM dependency_graph_edges e "
        "LEFT JOIN dependency_graph_nodes n ON n.id=e.child_node_id "
        "WHERE e.graph_id=?1 AND e.dependency_name=?2 ORDER BY e.id LIMIT 1;",
        -1, &stmt, NULL) == SQLITE_OK);
    sqlite3_bind_int64(stmt, 1, tree.graph_id);
    sqlite3_bind_text(stmt, 2, argv[2], -1, SQLITE_TRANSIENT);
    assert(sqlite3_step(stmt) == SQLITE_ROW);
    assert(sqlite3_stricmp((const char *)sqlite3_column_text(stmt, 0),
                           "RESOLVED") == 0);
    assert(sqlite3_column_text(stmt, 1) != NULL);
    assert(strcmp((const char *)sqlite3_column_text(stmt, 1),
                  canonical_library) == 0);
    sqlite3_finalize(stmt);

    gs_dependency_manager_close(&manager);
    assert(unlink(database_path) == 0);
    puts("test_dependency_absolute_needed: absolute DT_NEEDED path resolved");
    return 0;
}
