#define _POSIX_C_SOURCE 200809L
#include "grifo_sandbox/dependency.h"
#include <assert.h>
#include <limits.h>
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void assert_edge(sqlite3 *db, int64_t graph_id, const char *expected_state,
                        const char *expected_path)
{
    sqlite3_stmt *stmt = NULL;
    assert(sqlite3_prepare_v2(db,
        "SELECT e.state,n.path FROM dependency_graph_edges e "
        "LEFT JOIN dependency_graph_nodes n ON n.id=e.child_node_id "
        "WHERE e.graph_id=?1 AND e.dependency_name='lib/libgrifo_relative_needed.so' "
        "ORDER BY e.id LIMIT 1;", -1, &stmt, NULL) == SQLITE_OK);
    sqlite3_bind_int64(stmt, 1, graph_id);
    assert(sqlite3_step(stmt) == SQLITE_ROW);
    assert(sqlite3_stricmp((const char *)sqlite3_column_text(stmt, 0),
                           expected_state) == 0);
    if (expected_path != NULL) {
        assert(sqlite3_column_text(stmt, 1) != NULL);
        assert(strcmp((const char *)sqlite3_column_text(stmt, 1), expected_path) == 0);
    } else {
        assert(sqlite3_column_type(stmt, 1) == SQLITE_NULL);
    }
    sqlite3_finalize(stmt);
}

int main(int argc, char **argv)
{
    char database_path[] = "/tmp/grifo-relative-needed-XXXXXX";
    char root[PATH_MAX], cwd[PATH_MAX], library[PATH_MAX], canonical_library[PATH_MAX];
    int fd;
    gs_dependency_manager_t manager = {0};
    gs_dependency_tree_result_t with_context, without_context;
    sqlite3 *db;

    assert(argc == 4);
    assert(realpath(argv[1], root) != NULL);
    assert(realpath(argv[2], cwd) != NULL);
    assert(realpath(argv[3], canonical_library) != NULL);
    assert(snprintf(library, sizeof(library), "%s/lib/libgrifo_relative_needed.so", cwd) > 0);
    fd = mkstemp(database_path);
    assert(fd >= 0);
    close(fd);
    assert(unlink(database_path) == 0);
    assert(gs_dependency_manager_open(&manager, database_path) == 0);
    assert(gs_dependency_build_tree(&manager, "PROGRAM", "relative-without-cwd",
                                    root, NULL, 0, &without_context) == 0);
    assert(gs_dependency_build_tree_with_working_directory(
        &manager, "PROGRAM", "relative-with-cwd", root, cwd, NULL, 0,
        &with_context) == 0);
    db = (sqlite3 *)manager.database;
    assert_edge(db, without_context.graph_id, "UNKNOWN", NULL);
    assert_edge(db, with_context.graph_id, "RESOLVED", canonical_library);
    assert(with_context.status == GS_DEP_UNKNOWN);
    assert(without_context.status == GS_DEP_UNKNOWN);
    gs_dependency_manager_close(&manager);
    assert(unlink(database_path) == 0);
    puts("test_dependency_relative_needed: cwd resolves relative DT_NEEDED; legacy API stays UNKNOWN");
    return 0;
}
