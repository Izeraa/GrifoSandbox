#define _POSIX_C_SOURCE 200809L

#include "grifo_sandbox/dependency.h"

#include <assert.h>
#include <sqlite3.h>

int grifo_dependency_fixture_value(void);
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>


static int test_user_version(sqlite3 *db)
{
    sqlite3_stmt *stmt = NULL;
    int version = -1;
    assert(sqlite3_prepare_v2(db, "PRAGMA user_version;", -1, &stmt, NULL) == SQLITE_OK);
    assert(sqlite3_step(stmt) == SQLITE_ROW);
    version = sqlite3_column_int(stmt, 0);
    sqlite3_finalize(stmt);
    return version;
}

static void test_dependency_migrations(void)
{
    char path[64];
    int fd;
    sqlite3 *db = NULL;
    gs_dependency_manager_t manager = GS_DEPENDENCY_MANAGER_INIT;

    /* A new database advances through the baseline and context migrations. */
    strcpy(path, "/tmp/grifo-migration-test-XXXXXX");
    fd = mkstemp(path);
    assert(fd >= 0);
    close(fd);
    assert(gs_dependency_manager_open(&manager, path) == 0);
    assert(test_user_version((sqlite3 *)manager.database) == 4);
    gs_dependency_manager_close(&manager);
    assert(unlink(path) == 0);

    /* Version 3 receives only the context migration on a valid base schema. */
    strcpy(path, "/tmp/grifo-migration-test-XXXXXX");
    fd = mkstemp(path);
    assert(fd >= 0);
    close(fd);
    assert(gs_dependency_manager_open(&manager, path) == 0);
    gs_dependency_manager_close(&manager);
    assert(sqlite3_open(path, &db) == SQLITE_OK);
    assert(sqlite3_exec(db,
        "DROP TABLE dependency_graph_edge_contexts;"
        "DROP TABLE dependency_graph_resolution_contexts;"
        "PRAGMA user_version=3;", NULL, NULL, NULL) == SQLITE_OK);
    sqlite3_close(db);
    db = NULL;
    assert(gs_dependency_manager_open(&manager, path) == 0);
    assert(test_user_version((sqlite3 *)manager.database) == 4);
    gs_dependency_manager_close(&manager);
    assert(unlink(path) == 0);

    /* Current databases remain open without changing their version. */
    strcpy(path, "/tmp/grifo-migration-test-XXXXXX");
    fd = mkstemp(path);
    assert(fd >= 0);
    close(fd);
    assert(gs_dependency_manager_open(&manager, path) == 0);
    assert(test_user_version((sqlite3 *)manager.database) == 4);
    gs_dependency_manager_close(&manager);
    assert(gs_dependency_manager_open(&manager, path) == 0);
    assert(test_user_version((sqlite3 *)manager.database) == 4);
    gs_dependency_manager_close(&manager);
    assert(unlink(path) == 0);

    /* A database stamped as current is rejected if required tables are absent. */
    strcpy(path, "/tmp/grifo-migration-test-XXXXXX");
    fd = mkstemp(path);
    assert(fd >= 0);
    close(fd);
    assert(gs_dependency_manager_open(&manager, path) == 0);
    gs_dependency_manager_close(&manager);
    assert(sqlite3_open(path, &db) == SQLITE_OK);
    assert(sqlite3_exec(db, "DROP TABLE dependency_graph_search_paths;",
                        NULL, NULL, NULL) == SQLITE_OK);
    sqlite3_close(db);
    db = NULL;
    assert(gs_dependency_manager_open(&manager, path) != 0);
    assert(manager.database == NULL);
    assert(sqlite3_open(path, &db) == SQLITE_OK);
    assert(test_user_version(db) == 4);
    sqlite3_close(db);
    db = NULL;
    assert(unlink(path) == 0);

    /* A version-zero database with an unrelated/partial schema is rejected. */
    strcpy(path, "/tmp/grifo-migration-test-XXXXXX");
    fd = mkstemp(path);
    assert(fd >= 0);
    close(fd);
    assert(sqlite3_open(path, &db) == SQLITE_OK);
    assert(sqlite3_exec(db, "CREATE TABLE unexpected_schema(id INTEGER PRIMARY KEY);",
                        NULL, NULL, NULL) == SQLITE_OK);
    sqlite3_close(db);
    db = NULL;
    assert(gs_dependency_manager_open(&manager, path) != 0);
    assert(manager.database == NULL);
    assert(sqlite3_open(path, &db) == SQLITE_OK);
    assert(test_user_version(db) == 0);
    sqlite3_close(db);
    db = NULL;
    assert(unlink(path) == 0);

    /* Unknown legacy layouts and databases from a newer version are rejected. */
    strcpy(path, "/tmp/grifo-migration-test-XXXXXX");
    fd = mkstemp(path);
    assert(fd >= 0);
    close(fd);
    assert(sqlite3_open(path, &db) == SQLITE_OK);
    assert(sqlite3_exec(db, "PRAGMA user_version=2;", NULL, NULL, NULL) == SQLITE_OK);
    sqlite3_close(db);
    db = NULL;
    assert(gs_dependency_manager_open(&manager, path) != 0);
    assert(manager.database == NULL);
    assert(unlink(path) == 0);

    strcpy(path, "/tmp/grifo-migration-test-XXXXXX");
    fd = mkstemp(path);
    assert(fd >= 0);
    close(fd);
    assert(sqlite3_open(path, &db) == SQLITE_OK);
    assert(sqlite3_exec(db, "PRAGMA user_version=1;", NULL, NULL, NULL) == SQLITE_OK);
    sqlite3_close(db);
    db = NULL;
    assert(gs_dependency_manager_open(&manager, path) != 0);
    assert(manager.database == NULL);
    assert(unlink(path) == 0);

    strcpy(path, "/tmp/grifo-migration-test-XXXXXX");
    fd = mkstemp(path);
    assert(fd >= 0);
    close(fd);
    assert(sqlite3_open(path, &db) == SQLITE_OK);
    assert(sqlite3_exec(db, "PRAGMA user_version=5;", NULL, NULL, NULL) == SQLITE_OK);
    sqlite3_close(db);
    db = NULL;
    assert(gs_dependency_manager_open(&manager, path) != 0);
    assert(manager.database == NULL);
    assert(unlink(path) == 0);

    /* Version 3 must contain the complete baseline schema before migration. */
    strcpy(path, "/tmp/grifo-migration-test-XXXXXX");
    fd = mkstemp(path);
    assert(fd >= 0);
    close(fd);
    assert(gs_dependency_manager_open(&manager, path) == 0);
    gs_dependency_manager_close(&manager);
    assert(sqlite3_open(path, &db) == SQLITE_OK);
    assert(sqlite3_exec(db,
        "DROP TABLE dependency_graph_edge_contexts;"
        "DROP TABLE dependency_graph_resolution_contexts;"
        "DROP TABLE dependency_graph_search_paths;"
        "PRAGMA user_version=3;", NULL, NULL, NULL) == SQLITE_OK);
    sqlite3_close(db);
    db = NULL;
    assert(gs_dependency_manager_open(&manager, path) != 0);
    assert(manager.database == NULL);
    assert(sqlite3_open(path, &db) == SQLITE_OK);
    assert(test_user_version(db) == 3);
    sqlite3_close(db);
    db = NULL;
    assert(unlink(path) == 0);

    /* A failed version-3 migration must roll back its version update. */
    strcpy(path, "/tmp/grifo-migration-test-XXXXXX");
    fd = mkstemp(path);
    assert(fd >= 0);
    close(fd);
    assert(gs_dependency_manager_open(&manager, path) == 0);
    gs_dependency_manager_close(&manager);
    assert(sqlite3_open(path, &db) == SQLITE_OK);
    assert(sqlite3_exec(db,
        "DROP TABLE dependency_graph_edge_contexts;"
        "DROP TABLE dependency_graph_resolution_contexts;"
        "CREATE TABLE dependency_graph_resolution_contexts(id INTEGER PRIMARY KEY);"
        "PRAGMA user_version=3;",
        NULL, NULL, NULL) == SQLITE_OK);
    sqlite3_close(db);
    db = NULL;
    assert(gs_dependency_manager_open(&manager, path) != 0);
    assert(manager.database == NULL);
    assert(sqlite3_open(path, &db) == SQLITE_OK);
    assert(test_user_version(db) == 3);
    assert(sqlite3_exec(db, "DROP TABLE dependency_graph_resolution_contexts;",
                        NULL, NULL, NULL) == SQLITE_OK);
    sqlite3_close(db);
    db = NULL;
    assert(gs_dependency_manager_open(&manager, path) == 0);
    assert(test_user_version((sqlite3 *)manager.database) == 4);
    gs_dependency_manager_close(&manager);
    assert(unlink(path) == 0);

}

int main(int argc, char **argv)
{
    char database_path[] = "/tmp/grifo-dependency-test-XXXXXX";
    int temporary_fd;
    gs_dependency_manager_t manager = {0};
    gs_dependency_scan_result_t scan;
    int64_t evidence_count = 0;

    assert(argc == 1);
    test_dependency_migrations();
    assert(grifo_dependency_fixture_value() == 42);
    temporary_fd = mkstemp(database_path);
    assert(temporary_fd >= 0);
    close(temporary_fd);
    assert(unlink(database_path) == 0);

    assert(gs_dependency_manager_open(&manager, database_path) == 0);
    assert(gs_dependency_manager_open(&manager, database_path) != 0);
    assert(manager.database != NULL);
    assert(gs_dependency_add_requirement(&manager, "PROGRAM", "test-program",
                                         "libexample.so.1", ">=1", "HOST", 1) == 0);
    assert(gs_dependency_add_requirement(&manager, "PROGRAM", "test-program",
                                         "optional-plugin.so", NULL,
                                         "OPTIONAL", 0) == 0);

    assert(gs_dependency_scan_elf(&manager, argv[0], "PROGRAM",
                                  "test-binary", &scan) == 0);
    assert(scan.status == GS_DEP_UNKNOWN);
    assert(scan.discovered_count > 0);
    {
        gs_dependency_compatibility_result_t compatibility;
        assert(gs_dependency_add_requirement(&manager, "PROGRAM", "test-binary",
                                             "libgrifo-definitely-missing.so.999",
                                             NULL, "HOST", 1) == 0);
        assert(gs_dependency_check_host(&manager, "PROGRAM", "test-binary",
                                        argv[0], &compatibility) == 0);
        assert(compatibility.status == GS_DEP_UNKNOWN);
        assert(compatibility.checked_count >= scan.discovered_count);
        assert(compatibility.present_count > 0);
        assert(compatibility.missing_count == 0);
        assert(compatibility.unresolved_count >= 1);
        assert(gs_dependency_add_requirement(&manager, "PROGRAM", "missing-loader",
                                             "/grifo-test/missing/ld-linux-x86-64.so.2",
                                             NULL, "HOST", 1) == 0);
        assert(gs_dependency_check_host(&manager, "PROGRAM", "missing-loader",
                                        "/tmp/missing-loader", &compatibility) == 0);
        assert(compatibility.status == GS_DEP_MISSING);
        assert(compatibility.missing_count == 1);
    }
    {
        const char *extra_paths[] = {
            "/lib/x86_64-linux-gnu",
            "/usr/lib/x86_64-linux-gnu"
        };
        gs_dependency_library_resolution_result_t resolution;
        assert(gs_dependency_add_requirement(&manager, "PROGRAM", "resolver-test",
                                             "libc.so.6", NULL, "HOST", 1) == 0);
        assert(gs_dependency_add_requirement(&manager, "PROGRAM", "resolver-test",
                                             "libgrifo-no-such-library.so.999",
                                             NULL, "HOST", 1) == 0);
        assert(gs_dependency_resolve_libraries(&manager, "PROGRAM",
                                               "resolver-test", argv[0],
                                               extra_paths, 2,
                                               &resolution) == 0);
        assert(resolution.status == GS_DEP_UNKNOWN);
        assert(resolution.checked_count == 2);
        assert(resolution.resolved_count >= 1);
        assert(resolution.unresolved_count >= 1);
        assert(resolution.incompatible_count == 0);
    }
    {
        const char *tree_paths[] = {
            "/lib/x86_64-linux-gnu",
            "/usr/lib/x86_64-linux-gnu",
            "/lib64",
            "/usr/lib64"
        };
        gs_dependency_tree_result_t tree;
        int64_t persisted_nodes = 0;
        int64_t persisted_edges = 0;
        assert(gs_dependency_build_tree(&manager, "PROGRAM", "tree-test",
                                        argv[0], tree_paths, 4, &tree) == 0);
        assert(tree.graph_id > 0);
        assert(tree.status == GS_DEP_UNKNOWN);
        assert(tree.node_count >= 2);
        assert(tree.edge_count >= 1);
        assert(gs_dependency_tree_get_counts(&manager, tree.graph_id,
                                             &persisted_nodes,
                                             &persisted_edges) == 0);
        assert(persisted_nodes == (int64_t)tree.node_count);
        assert(persisted_edges == (int64_t)tree.edge_count);
        {
            sqlite3_stmt *stmt = NULL;
            sqlite3 *db = (sqlite3 *)manager.database;
            assert(sqlite3_prepare_v2(db,
                "SELECT COUNT(*) FROM dependency_graph_search_paths "
                "WHERE graph_id=?1 AND tag='DT_RUNPATH' AND raw_path='$ORIGIN' "
                "AND expanded_path IS NOT NULL AND state='PROBE_PATH';",
                -1, &stmt, NULL) == SQLITE_OK);
            sqlite3_bind_int64(stmt, 1, tree.graph_id);
            assert(sqlite3_step(stmt) == SQLITE_ROW);
            assert(sqlite3_column_int64(stmt, 0) >= 1);
            sqlite3_finalize(stmt);
            stmt = NULL;
            assert(sqlite3_prepare_v2(db,
                "SELECT COUNT(*) FROM dependency_graph_edges "
                "WHERE graph_id=?1 AND dependency_name='libgrifo_dependency_fixture.so' "
                "AND state='RESOLVED';",
                -1, &stmt, NULL) == SQLITE_OK);
            sqlite3_bind_int64(stmt, 1, tree.graph_id);
            assert(sqlite3_step(stmt) == SQLITE_ROW);
            assert(sqlite3_column_int64(stmt, 0) == 1);
            sqlite3_finalize(stmt);
        }
    }
    assert(gs_dependency_evidence_count(&manager, &evidence_count) == 0);
    assert(evidence_count >= (int64_t)scan.discovered_count + 2);

    assert(gs_dependency_scan_elf(&manager, "/etc/passwd", "PROGRAM",
                                  "not-elf", &scan) != 0);
    assert(gs_dependency_manager_open(NULL, database_path) != 0);
    assert(gs_dependency_status_string(GS_DEP_UNKNOWN)[0] == 'U');

    gs_dependency_manager_close(&manager);
    assert(manager.database == NULL);
    assert(unlink(database_path) == 0);

    puts("test_dependency: all tests passed");
    return 0;
}
