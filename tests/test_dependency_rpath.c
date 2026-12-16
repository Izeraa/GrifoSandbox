#define _POSIX_C_SOURCE 200809L

#include "grifo_sandbox/dependency.h"

#include <assert.h>
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static void assert_edge_state(sqlite3 *db, int64_t graph_id,
                              const char *name, const char *expected)
{
    sqlite3_stmt *stmt = NULL;
    assert(sqlite3_prepare_v2(db,
        "SELECT state FROM dependency_graph_edges "
        "WHERE graph_id=?1 AND dependency_name=?2 ORDER BY id LIMIT 1;",
        -1, &stmt, NULL) == SQLITE_OK);
    sqlite3_bind_int64(stmt, 1, graph_id);
    sqlite3_bind_text(stmt, 2, name, -1, SQLITE_TRANSIENT);
    assert(sqlite3_step(stmt) == SQLITE_ROW);
    assert(sqlite3_column_text(stmt, 0) != NULL);
    assert(sqlite3_stricmp((const char *)sqlite3_column_text(stmt, 0),
                           expected) == 0);
    sqlite3_finalize(stmt);
}

static void check_tree(const char *program, const char *leaf_state)
{
    char database_path[] = "/tmp/grifo-rpath-test-XXXXXX";
    int fd = mkstemp(database_path);
    gs_dependency_manager_t manager = {0};
    gs_dependency_tree_result_t tree;

    assert(fd >= 0);
    close(fd);
    assert(unlink(database_path) == 0);
    assert(gs_dependency_manager_open(&manager, database_path) == 0);
    assert(gs_dependency_build_tree(&manager, "PROGRAM", program,
                                    program, NULL, 0, &tree) == 0);
    assert(tree.graph_id > 0);
    assert(tree.status == GS_DEP_UNKNOWN);
    assert_edge_state((sqlite3 *)manager.database, tree.graph_id,
                      "libgrifo_rpath_a.so", "RESOLVED");
    assert_edge_state((sqlite3 *)manager.database, tree.graph_id,
                      "libgrifo_rpath_b.so", leaf_state);
    {
        sqlite3_stmt *stmt = NULL;
        sqlite3 *db = (sqlite3 *)manager.database;
        assert(sqlite3_prepare_v2(db,
            "SELECT COUNT(*) FROM dependency_graph_edges e "
            "JOIN dependency_graph_edge_contexts ec ON ec.edge_id=e.id "
            "WHERE e.graph_id=?1 AND e.dependency_name=?2;",
            -1, &stmt, NULL) == SQLITE_OK);
        sqlite3_bind_int64(stmt, 1, tree.graph_id);
        sqlite3_bind_text(stmt, 2, "libgrifo_rpath_a.so", -1, SQLITE_STATIC);
        assert(sqlite3_step(stmt) == SQLITE_ROW);
        assert(sqlite3_column_int64(stmt, 0) >= 1);
        sqlite3_finalize(stmt);
        stmt = NULL;
        assert(sqlite3_prepare_v2(db,
            "SELECT COUNT(*) FROM dependency_graph_resolution_contexts "
            "WHERE graph_id=?1;",
            -1, &stmt, NULL) == SQLITE_OK);
        sqlite3_bind_int64(stmt, 1, tree.graph_id);
        assert(sqlite3_step(stmt) == SQLITE_ROW);
        assert(sqlite3_column_int64(stmt, 0) >=
               (sqlite3_stricmp(leaf_state, "RESOLVED") == 0 ? 3 : 2));
        sqlite3_finalize(stmt);
        stmt = NULL;
        assert(sqlite3_prepare_v2(db, "PRAGMA user_version;", -1,
                                  &stmt, NULL) == SQLITE_OK);
        assert(sqlite3_step(stmt) == SQLITE_ROW);
        assert(sqlite3_column_int(stmt, 0) == 4);
        sqlite3_finalize(stmt);
    }
    gs_dependency_manager_close(&manager);
    assert(unlink(database_path) == 0);
}

int main(int argc, char **argv)
{
    assert(argc == 3);
    check_tree(argv[1], "RESOLVED");
    check_tree(argv[2], "UNKNOWN");
    puts("test_dependency_rpath: inherited RPATH and non-inherited RUNPATH passed");
    return 0;
}
