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

static gs_dependency_tree_result_t build(const char *path, const char *id,
                                         gs_dependency_manager_t *manager)
{
    gs_dependency_tree_result_t tree;
    assert(gs_dependency_build_tree(manager, "PROGRAM", id, path,
                                    NULL, 0, &tree) == 0);
    assert(tree.status == GS_DEP_UNKNOWN);
    return tree;
}

int main(int argc, char **argv)
{
    char database_path[] = "/tmp/grifo-graph-edges-XXXXXX";
    int fd;
    gs_dependency_manager_t manager = {0};
    gs_dependency_tree_result_t conflict, cycle, context_cycle;
    sqlite3 *db;

    assert(argc == 4);
    fd = mkstemp(database_path);
    assert(fd >= 0);
    close(fd);
    assert(unlink(database_path) == 0);
    assert(gs_dependency_manager_open(&manager, database_path) == 0);
    db = (sqlite3 *)manager.database;

    conflict = build(argv[1], "conflict-fixture", &manager);
    assert(scalar(db,
        "SELECT COUNT(*) FROM dependency_graph_edges WHERE graph_id=?1 "
        "AND dependency_name='libgrifo_conflict.so' AND state='UNKNOWN' "
        "AND child_node_id IS NULL;", conflict.graph_id) == 1);
    assert(scalar(db,
        "SELECT COUNT(*) FROM dependency_graph_edges WHERE graph_id=?1 "
        "AND dependency_name='libgrifo_conflict.so' AND state='RESOLVED';",
        conflict.graph_id) == 0);
    assert(scalar(db,
        "SELECT COUNT(*) FROM dependency_graph_nodes WHERE graph_id=?1 "
        "AND soname='libgrifo_conflict.so';", conflict.graph_id) == 0);

    cycle = build(argv[2], "cycle-fixture", &manager);
    assert(cycle.cycle_count == 1);
    assert(scalar(db,
        "SELECT COUNT(*) FROM dependency_graph_edges WHERE graph_id=?1 "
        "AND state='CYCLE';", cycle.graph_id) == 1);
    assert(scalar(db,
        "SELECT COUNT(*) FROM dependency_graph_nodes WHERE graph_id=?1 "
        "AND path LIKE '%/libgrifo_cycle_a.so';", cycle.graph_id) == 1);
    assert(scalar(db,
        "SELECT COUNT(*) FROM dependency_graph_nodes WHERE graph_id=?1 "
        "AND path LIKE '%/libgrifo_cycle_b.so';", cycle.graph_id) == 1);


    context_cycle = build(argv[3], "context-cycle-fixture", &manager);
    assert(context_cycle.cycle_count == 2);
    assert(scalar(db,
        "SELECT COUNT(*) FROM dependency_graph_edges WHERE graph_id=?1 "
        "AND state='CYCLE';", context_cycle.graph_id) == 2);
    assert(scalar(db,
        "SELECT COUNT(*) FROM dependency_graph_nodes WHERE graph_id=?1 "
        "AND path LIKE '%/cycle/libgrifo_cycle_a.so';",
        context_cycle.graph_id) == 1);
    assert(scalar(db,
        "SELECT COUNT(*) FROM dependency_graph_nodes WHERE graph_id=?1 "
        "AND path LIKE '%/cycle/libgrifo_cycle_b.so';",
        context_cycle.graph_id) == 1);
    assert(scalar(db,
        "SELECT COUNT(*) FROM dependency_graph_resolution_contexts c "
        "JOIN dependency_graph_nodes n ON n.id=c.node_id "
        "WHERE c.graph_id=?1 AND n.path LIKE '%/cycle/libgrifo_cycle_a.so';",
        context_cycle.graph_id) == 2);
    assert(scalar(db,
        "SELECT COUNT(*) FROM dependency_graph_resolution_contexts c "
        "JOIN dependency_graph_nodes n ON n.id=c.node_id "
        "WHERE c.graph_id=?1 AND n.path LIKE '%/cycle/libgrifo_cycle_b.so';",
        context_cycle.graph_id) == 2);
    assert(scalar(db,
        "SELECT COUNT(DISTINCT ec.context_id) "
        "FROM dependency_graph_edges e "
        "JOIN dependency_graph_nodes p ON p.id=e.parent_node_id "
        "JOIN dependency_graph_edge_contexts ec ON ec.edge_id=e.id "
        "WHERE e.graph_id=?1 AND e.state='CYCLE' "
        "AND p.path LIKE '%/cycle/libgrifo_cycle_b.so';",
        context_cycle.graph_id) == 2);
    assert(scalar(db,
        "SELECT COUNT(*) FROM dependency_graph_edges e "
        "JOIN dependency_graph_edge_contexts ec ON ec.edge_id=e.id "
        "WHERE e.graph_id=?1 AND e.state='CYCLE';",
        context_cycle.graph_id) == 2);

    gs_dependency_manager_close(&manager);
    assert(unlink(database_path) == 0);
    puts("test_dependency_graph_edges: SONAME ambiguity, physical cycles, and context-specific cycles verified");
    return 0;
}
