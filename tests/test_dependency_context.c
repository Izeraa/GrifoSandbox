#define _POSIX_C_SOURCE 200809L

#include "grifo_sandbox/dependency.h"

#include <assert.h>
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int64_t scalar(sqlite3 *db, const char *sql, int64_t graph_id)
{
    sqlite3_stmt *stmt = NULL;
    int64_t value;
    assert(sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) == SQLITE_OK);
    sqlite3_bind_int64(stmt, 1, graph_id);
    assert(sqlite3_step(stmt) == SQLITE_ROW);
    value = sqlite3_column_int64(stmt, 0);
    sqlite3_finalize(stmt);
    return value;
}

int main(int argc, char **argv)
{
    char database_path[] = "/tmp/grifo-context-test-XXXXXX";
    int fd;
    gs_dependency_manager_t manager = {0};
    gs_dependency_tree_result_t tree;
    sqlite3 *db;

    assert(argc == 2);
    fd = mkstemp(database_path);
    assert(fd >= 0);
    close(fd);
    assert(unlink(database_path) == 0);
    assert(gs_dependency_manager_open(&manager, database_path) == 0);
    assert(gs_dependency_build_tree(&manager, "PROGRAM", "context-fixture",
                                    argv[1], NULL, 0, &tree) == 0);
    assert(tree.graph_id > 0);
    assert(tree.status == GS_DEP_UNKNOWN);
    db = (sqlite3 *)manager.database;

    {
        sqlite3_stmt *debug_stmt = NULL;
        assert(sqlite3_prepare_v2(db,
            "SELECT path,state FROM dependency_graph_nodes WHERE graph_id=?1 ORDER BY id;",
            -1, &debug_stmt, NULL) == SQLITE_OK);
        sqlite3_bind_int64(debug_stmt, 1, tree.graph_id);
        while (sqlite3_step(debug_stmt) == SQLITE_ROW) {
            fprintf(stderr, "DEBUG NODE: %s [%s]\\n",
                sqlite3_column_text(debug_stmt, 0),
                sqlite3_column_text(debug_stmt, 1));
        }
        sqlite3_finalize(debug_stmt);
        assert(sqlite3_prepare_v2(db,
            "SELECT dependency_name,state,detail FROM dependency_graph_edges WHERE graph_id=?1 ORDER BY id;",
            -1, &debug_stmt, NULL) == SQLITE_OK);
        sqlite3_bind_int64(debug_stmt, 1, tree.graph_id);
        while (sqlite3_step(debug_stmt) == SQLITE_ROW) {
            fprintf(stderr, "DEBUG EDGE: %s [%s] %s\\n",
                sqlite3_column_text(debug_stmt, 0),
                sqlite3_column_text(debug_stmt, 1),
                sqlite3_column_text(debug_stmt, 2));
        }
        sqlite3_finalize(debug_stmt);
    }

    /* One physical shared object must retain two independent RPATH contexts. */
    assert(scalar(db,
        "SELECT COUNT(*) FROM dependency_graph_nodes "
        "WHERE graph_id=?1 AND path LIKE '%/common/libgrifo_context_shared.so';",
        tree.graph_id) == 1);
    assert(scalar(db,
        "SELECT COUNT(*) FROM dependency_graph_resolution_contexts c "
        "JOIN dependency_graph_nodes n ON n.id=c.node_id "
        "WHERE c.graph_id=?1 AND n.path LIKE '%/common/libgrifo_context_shared.so';",
        tree.graph_id) == 2);

    /* The shared object's DT_NEEDED edge is evaluated once per context. */
    assert(scalar(db,
        "SELECT COUNT(*) FROM dependency_graph_edges e "
        "JOIN dependency_graph_nodes p ON p.id=e.parent_node_id "
        "JOIN dependency_graph_edge_contexts ec ON ec.edge_id=e.id "
        "WHERE e.graph_id=?1 "
        "AND p.path LIKE '%/common/libgrifo_context_shared.so' "
        "AND e.dependency_name='libgrifo_context_leaf.so';",
        tree.graph_id) == 2);
    assert(scalar(db,
        "SELECT COUNT(DISTINCT n.path) FROM dependency_graph_edges e "
        "JOIN dependency_graph_nodes p ON p.id=e.parent_node_id "
        "JOIN dependency_graph_nodes n ON n.id=e.child_node_id "
        "WHERE e.graph_id=?1 "
        "AND p.path LIKE '%/common/libgrifo_context_shared.so' "
        "AND e.dependency_name='libgrifo_context_leaf.so' "
        "AND e.child_node_id IS NOT NULL;",
        tree.graph_id) == 2);
    assert(scalar(db,
        "SELECT COUNT(DISTINCT ec.context_id) FROM dependency_graph_edges e "
        "JOIN dependency_graph_nodes p ON p.id=e.parent_node_id "
        "JOIN dependency_graph_edge_contexts ec ON ec.edge_id=e.id "
        "WHERE e.graph_id=?1 "
        "AND p.path LIKE '%/common/libgrifo_context_shared.so' "
        "AND e.dependency_name='libgrifo_context_leaf.so';",
        tree.graph_id) == 2);

    gs_dependency_manager_close(&manager);
    assert(unlink(database_path) == 0);
    puts("test_dependency_context: shared physical node kept distinct RPATH contexts");
    return 0;
}
