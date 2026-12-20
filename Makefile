CC ?= cc
AR ?= ar
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -Werror -O2
CPPFLAGS ?= -Iinclude -Ithird_party/sqlite
BUILD_DIR := build
# Dependencias de header geradas pelo compilador (build/*.d): editar um .h
# recompila quem o inclui, sem depender de lista manual.
DEPFLAGS := -MMD -MP
LIB := $(BUILD_DIR)/libgrifosandbox.a
CLI := $(BUILD_DIR)/grifo-sandbox
TEST_CORE := $(BUILD_DIR)/test_core
TEST_PROCESS := $(BUILD_DIR)/test_process
TEST_PROCFS_HELPER := $(BUILD_DIR)/test_procfs_helper
TEST_RESOURCE := $(BUILD_DIR)/test_resource
TEST_NAMESPACE := $(BUILD_DIR)/test_namespace
TEST_USER_NAMESPACE := $(BUILD_DIR)/test_user_namespace
TEST_USER_NAMESPACE_INTEGRATION := $(BUILD_DIR)/test_user_namespace_integration
TEST_FILESYSTEM := $(BUILD_DIR)/test_filesystem
TEST_PID_MANAGER := $(BUILD_DIR)/test_pid_manager
TEST_DISTRIBUTION := $(BUILD_DIR)/test_distribution
TEST_DEPENDENCY := $(BUILD_DIR)/test_dependency
TEST_DEPENDENCY_GATE := $(BUILD_DIR)/test_dependency_gate
TEST_JOURNAL := $(BUILD_DIR)/test_journal
TEST_SECURITY_DENYLIST := $(BUILD_DIR)/test_security_denylist
TEST_DEPENDENCY_FIXTURE := $(BUILD_DIR)/libgrifo_dependency_fixture.so
RPATH_FIXTURE_DIR := $(BUILD_DIR)/rpath_fixture
RPATH_FIXTURE_B := $(RPATH_FIXTURE_DIR)/libB/libgrifo_rpath_b.so
RPATH_FIXTURE_A := $(RPATH_FIXTURE_DIR)/libA/libgrifo_rpath_a.so
RPATH_FIXTURE_ROOT := $(RPATH_FIXTURE_DIR)/bin/test_rpath_tree
RUNPATH_FIXTURE_ROOT := $(RPATH_FIXTURE_DIR)/bin/test_runpath_tree
TEST_DEPENDENCY_RPATH := $(BUILD_DIR)/test_dependency_rpath
CONTEXT_FIXTURE_DIR := $(BUILD_DIR)/context_fixture
CONTEXT_LEAF_A := $(CONTEXT_FIXTURE_DIR)/branchA/libgrifo_context_leaf.so
CONTEXT_LEAF_C := $(CONTEXT_FIXTURE_DIR)/branchC/libgrifo_context_leaf.so
CONTEXT_SHARED := $(CONTEXT_FIXTURE_DIR)/common/libgrifo_context_shared.so
CONTEXT_LIB_A := $(CONTEXT_FIXTURE_DIR)/libA/libgrifo_context_a.so
CONTEXT_LIB_C := $(CONTEXT_FIXTURE_DIR)/libC/libgrifo_context_c.so
CONTEXT_FIXTURE_ROOT := $(CONTEXT_FIXTURE_DIR)/bin/test_context_tree
TEST_DEPENDENCY_CONTEXT := $(BUILD_DIR)/test_dependency_context
EDGE_FIXTURE_DIR := $(BUILD_DIR)/edge_fixture
CONFLICT_FIXTURE_ROOT := $(EDGE_FIXTURE_DIR)/bin/test_conflict_tree
CYCLE_FIXTURE_ROOT := $(EDGE_FIXTURE_DIR)/bin/test_cycle_tree
CYCLE_FIXTURE_STAMP := $(EDGE_FIXTURE_DIR)/cycle_fixture.stamp
TEST_DEPENDENCY_GRAPH_EDGES := $(BUILD_DIR)/test_dependency_graph_edges
RPATH_PRECEDENCE_DIR := $(BUILD_DIR)/rpath_precedence
RPATH_PRECEDENCE_LOCAL := $(RPATH_PRECEDENCE_DIR)/local/libgrifo_precedence_leaf.so
RPATH_PRECEDENCE_INHERITED := $(RPATH_PRECEDENCE_DIR)/inherited/libgrifo_precedence_leaf.so
RPATH_PRECEDENCE_MIDDLE := $(RPATH_PRECEDENCE_DIR)/middle/libgrifo_precedence_middle.so
RPATH_PRECEDENCE_ROOT := $(RPATH_PRECEDENCE_DIR)/bin/test_rpath_precedence
TEST_DEPENDENCY_PRECEDENCE := $(BUILD_DIR)/test_dependency_precedence
ANCESTRAL_RPATH_DIR := $(BUILD_DIR)/ancestral_rpath
ANCESTRAL_RPATH_ROOT := $(ANCESTRAL_RPATH_DIR)/bin/test_ancestral_rpath
ANCESTRAL_RPATH_MIDDLE := $(ANCESTRAL_RPATH_DIR)/middle/libgrifo_ancestral_middle.so
ANCESTRAL_RPATH_CONSUMER := $(ANCESTRAL_RPATH_DIR)/consumer/libgrifo_ancestral_consumer.so
ANCESTRAL_RPATH_MIDDLE_LEAF := $(ANCESTRAL_RPATH_DIR)/middle_candidate/libgrifo_ancestral_leaf.so
ANCESTRAL_RPATH_ROOT_LEAF := $(ANCESTRAL_RPATH_DIR)/root_candidate/libgrifo_ancestral_leaf.so
TEST_DEPENDENCY_ANCESTRAL_RPATH := $(BUILD_DIR)/test_dependency_ancestral_rpath
ABSOLUTE_NEEDED_DIR := $(BUILD_DIR)/absolute_needed
ABSOLUTE_NEEDED_LIB := $(ABSOLUTE_NEEDED_DIR)/lib/libgrifo_absolute_needed.so
ABSOLUTE_NEEDED_ROOT := $(ABSOLUTE_NEEDED_DIR)/bin/test_absolute_needed
TEST_DEPENDENCY_ABSOLUTE_NEEDED := $(BUILD_DIR)/test_dependency_absolute_needed
RELATIVE_NEEDED_DIR := $(BUILD_DIR)/relative_needed
RELATIVE_NEEDED_LIB := $(RELATIVE_NEEDED_DIR)/lib/libgrifo_relative_needed.so
RELATIVE_NEEDED_ROOT := $(RELATIVE_NEEDED_DIR)/bin/test_relative_needed
TEST_DEPENDENCY_RELATIVE_NEEDED := $(BUILD_DIR)/test_dependency_relative_needed
CONTEXT_CYCLE_DIR := $(EDGE_FIXTURE_DIR)/context_cycle
CONTEXT_CYCLE_ROOT := $(CONTEXT_CYCLE_DIR)/bin/test_context_cycle_tree
SOURCES := src/core/runtime.c src/runtime/process.c src/runtime/resource.c src/runtime/namespace.c src/runtime/user_namespace.c src/runtime/filesystem.c src/runtime/fd_manager.c src/runtime/security.c src/runtime/pid_manager.c src/runtime/dependency.c src/runtime/distribution.c src/runtime/journal.c
OBJECTS := $(BUILD_DIR)/runtime.o $(BUILD_DIR)/process.o $(BUILD_DIR)/resource.o $(BUILD_DIR)/namespace.o $(BUILD_DIR)/user_namespace.o $(BUILD_DIR)/filesystem.o $(BUILD_DIR)/fd_manager.o $(BUILD_DIR)/security.o $(BUILD_DIR)/pid_manager.o $(BUILD_DIR)/dependency.o $(BUILD_DIR)/distribution.o $(BUILD_DIR)/journal.o

.PHONY: all clean test sanitize

all: $(LIB) $(CLI)

$(BUILD_DIR):
	mkdir -p $@

$(BUILD_DIR)/runtime.o: src/core/runtime.c include/grifo_sandbox/core.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(DEPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/process.o: src/runtime/process.c src/runtime/fd_manager.c include/grifo_sandbox/fd_manager.h include/grifo_sandbox/process.h include/grifo_sandbox/resource.h include/grifo_sandbox/namespace.h include/grifo_sandbox/user_namespace.h include/grifo_sandbox/security.h include/grifo_sandbox/pid_manager.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(DEPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/fd_manager.o: src/runtime/fd_manager.c include/grifo_sandbox/fd_manager.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(DEPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/security.o: src/runtime/security.c include/grifo_sandbox/security.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(DEPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/resource.o: src/runtime/resource.c include/grifo_sandbox/resource.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(DEPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/namespace.o: src/runtime/namespace.c include/grifo_sandbox/namespace.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(DEPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/user_namespace.o: src/runtime/user_namespace.c include/grifo_sandbox/user_namespace.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(DEPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/filesystem.o: src/runtime/filesystem.c include/grifo_sandbox/filesystem.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(DEPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/pid_manager.o: src/runtime/pid_manager.c include/grifo_sandbox/pid_manager.h include/grifo_sandbox/security.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(DEPFLAGS) $(CFLAGS) -c $< -o $@

# SQLite próprio (third_party/sqlite, gerado por scripts/build-sqlite.sh
# a partir do MyFriend): o Dependency Manager não depende do sqlite3
# instalado na máquina.
SQLITE_DIR := third_party/sqlite
SQLITE_OBJ := $(BUILD_DIR)/sqlite3.o
$(SQLITE_DIR)/sqlite3.c:
	sh scripts/build-sqlite.sh
$(SQLITE_OBJ): $(SQLITE_DIR)/sqlite3.c $(SQLITE_DIR)/sqlite3.h | $(BUILD_DIR)
	$(CC) -O2 -DSQLITE_THREADSAFE=1 -DSQLITE_OMIT_LOAD_EXTENSION -c $< -o $@
SQLITE_LIBS := -lpthread -ldl -lm

$(BUILD_DIR)/dependency.o: src/runtime/dependency.c include/grifo_sandbox/dependency.h $(SQLITE_DIR)/sqlite3.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) -I$(SQLITE_DIR) $(DEPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/distribution.o: src/runtime/distribution.c include/grifo_sandbox/distribution.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(DEPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/journal.o: src/runtime/journal.c include/grifo_sandbox/journal.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(DEPFLAGS) $(CFLAGS) -c $< -o $@

$(LIB): $(OBJECTS)
	$(AR) rcs $@ $^

# CLI oficial (Etapa 3): cliente da API pública, sem lógica duplicada.
CLI_OBJECTS := $(OBJECTS)
$(CLI): src/cli/main.c $(CLI_OBJECTS) $(SQLITE_OBJ) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(CLI_OBJECTS) $(SQLITE_OBJ) $(SQLITE_LIBS) -o $@

# Executável nativo .bin: mesmo ponto de entrada do CLI, ligação
# estática para rodar dentro de rootfs/distribuição sem loader do host.
CLI_BIN := $(BUILD_DIR)/grifo-sandbox.bin
$(CLI_BIN): src/cli/main.c $(CLI_OBJECTS) $(SQLITE_OBJ) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -static $< $(CLI_OBJECTS) $(SQLITE_OBJ) $(SQLITE_LIBS) -o $@

$(TEST_CORE): tests/test_core.c $(LIB) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) -o $@

$(TEST_PROCESS): tests/test_process.c $(LIB) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) -o $@

$(TEST_PROCFS_HELPER): tests/test_procfs_helper.c | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -static $< -o $@

$(TEST_RESOURCE): tests/test_resource.c $(LIB) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) -o $@

$(TEST_NAMESPACE): tests/test_namespace.c $(LIB) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) -o $@

$(TEST_USER_NAMESPACE): tests/test_user_namespace.c $(LIB) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) -o $@

$(TEST_USER_NAMESPACE_INTEGRATION): tests/test_user_namespace_integration.c $(LIB) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) -o $@

$(TEST_FILESYSTEM): tests/test_filesystem.c $(LIB) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) -o $@

$(TEST_PID_MANAGER): tests/test_pid_manager.c include/grifo_sandbox/pid_manager.h include/grifo_sandbox/security.h $(LIB) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) -o $@

# Sem SQLite: liga só o objeto da distribuição, não a biblioteca toda.
$(TEST_DISTRIBUTION): tests/test_distribution.c $(BUILD_DIR)/distribution.o | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(BUILD_DIR)/distribution.o -o $@

$(TEST_DEPENDENCY_FIXTURE): tests/dependency_fixture.c $(SQLITE_OBJ) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared $< -Wl,-soname,libgrifo_dependency_fixture.so -o $@

$(RPATH_FIXTURE_B): tests/dependency_rpath_b.c | $(BUILD_DIR)
	mkdir -p $(RPATH_FIXTURE_DIR)/libB $(RPATH_FIXTURE_DIR)/libA $(RPATH_FIXTURE_DIR)/bin
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared $< -Wl,-soname,libgrifo_rpath_b.so -o $@

$(RPATH_FIXTURE_A): tests/dependency_rpath_a.c $(RPATH_FIXTURE_B)
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared $< -L$(RPATH_FIXTURE_DIR)/libB -lgrifo_rpath_b -Wl,-soname,libgrifo_rpath_a.so -o $@

$(RPATH_FIXTURE_ROOT): tests/dependency_rpath_root.c $(RPATH_FIXTURE_A) $(RPATH_FIXTURE_B)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< -L$(RPATH_FIXTURE_DIR)/libA -lgrifo_rpath_a -Wl,-rpath-link,$(RPATH_FIXTURE_DIR)/libB -Wl,--disable-new-dtags -Wl,-rpath,'$$ORIGIN/../libA:$$ORIGIN/../libB' -o $@

$(RUNPATH_FIXTURE_ROOT): tests/dependency_rpath_root.c $(RPATH_FIXTURE_A) $(RPATH_FIXTURE_B)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< -L$(RPATH_FIXTURE_DIR)/libA -lgrifo_rpath_a -Wl,-rpath-link,$(RPATH_FIXTURE_DIR)/libB -Wl,--enable-new-dtags -Wl,-rpath,'$$ORIGIN/../libA:$$ORIGIN/../libB' -o $@

$(TEST_DEPENDENCY_RPATH): tests/test_dependency_rpath.c $(LIB) $(RPATH_FIXTURE_ROOT) $(RUNPATH_FIXTURE_ROOT) $(SQLITE_OBJ) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) $(SQLITE_OBJ) $(SQLITE_LIBS) -o $@

$(CONTEXT_LEAF_A): tests/dependency_context_leaf.c | $(BUILD_DIR)
	mkdir -p $(CONTEXT_FIXTURE_DIR)/branchA $(CONTEXT_FIXTURE_DIR)/branchC $(CONTEXT_FIXTURE_DIR)/common $(CONTEXT_FIXTURE_DIR)/libA $(CONTEXT_FIXTURE_DIR)/libC $(CONTEXT_FIXTURE_DIR)/bin
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared $< -Wl,-soname,libgrifo_context_leaf.so -o $@

$(CONTEXT_LEAF_C): tests/dependency_context_leaf.c | $(BUILD_DIR)
	mkdir -p $(CONTEXT_FIXTURE_DIR)/branchA $(CONTEXT_FIXTURE_DIR)/branchC $(CONTEXT_FIXTURE_DIR)/common $(CONTEXT_FIXTURE_DIR)/libA $(CONTEXT_FIXTURE_DIR)/libC $(CONTEXT_FIXTURE_DIR)/bin
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared $< -Wl,-soname,libgrifo_context_leaf.so -o $@

$(CONTEXT_SHARED): tests/dependency_context_shared.c $(CONTEXT_LEAF_A)
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared $< -L$(CONTEXT_FIXTURE_DIR)/branchA -lgrifo_context_leaf -Wl,-soname,libgrifo_context_shared.so -o $@

$(CONTEXT_LIB_A): tests/dependency_context_a.c $(CONTEXT_SHARED) $(CONTEXT_LEAF_A)
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared $< -L$(CONTEXT_FIXTURE_DIR)/common -lgrifo_context_shared -Wl,-rpath-link,$(CONTEXT_FIXTURE_DIR)/branchA -Wl,--disable-new-dtags -Wl,-rpath,'$$ORIGIN/../common:$$ORIGIN/../branchA' -Wl,-soname,libgrifo_context_a.so -o $@

$(CONTEXT_LIB_C): tests/dependency_context_c.c $(CONTEXT_SHARED) $(CONTEXT_LEAF_C)
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared $< -L$(CONTEXT_FIXTURE_DIR)/common -lgrifo_context_shared -Wl,-rpath-link,$(CONTEXT_FIXTURE_DIR)/branchC -Wl,--disable-new-dtags -Wl,-rpath,'$$ORIGIN/../common:$$ORIGIN/../branchC' -Wl,-soname,libgrifo_context_c.so -o $@

$(CONTEXT_FIXTURE_ROOT): tests/dependency_context_root.c $(CONTEXT_LIB_A) $(CONTEXT_LIB_C) $(CONTEXT_LEAF_C)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< -L$(CONTEXT_FIXTURE_DIR)/libA -lgrifo_context_a -L$(CONTEXT_FIXTURE_DIR)/libC -lgrifo_context_c -Wl,-rpath-link,$(CONTEXT_FIXTURE_DIR)/common -Wl,-rpath-link,$(CONTEXT_FIXTURE_DIR)/branchA -Wl,-rpath-link,$(CONTEXT_FIXTURE_DIR)/branchC -Wl,--enable-new-dtags -Wl,-rpath,'$$ORIGIN/../libA:$$ORIGIN/../libC' -o $@

$(TEST_DEPENDENCY_CONTEXT): tests/test_dependency_context.c $(LIB) $(CONTEXT_FIXTURE_ROOT) $(SQLITE_OBJ) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) $(SQLITE_OBJ) $(SQLITE_LIBS) -o $@

$(CONFLICT_FIXTURE_ROOT): tests/dependency_conflict_one.c tests/dependency_conflict_two.c tests/dependency_conflict_root.c | $(BUILD_DIR)
	mkdir -p $(EDGE_FIXTURE_DIR)/conflictA $(EDGE_FIXTURE_DIR)/conflictB $(EDGE_FIXTURE_DIR)/bin
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared tests/dependency_conflict_one.c -Wl,-soname,libgrifo_conflict.so -o $(EDGE_FIXTURE_DIR)/conflictA/libgrifo_conflict.so
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared tests/dependency_conflict_two.c -Wl,-soname,libgrifo_conflict.so -o $(EDGE_FIXTURE_DIR)/conflictB/libgrifo_conflict.so
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/dependency_conflict_root.c -L$(EDGE_FIXTURE_DIR)/conflictA -lgrifo_conflict -Wl,--disable-new-dtags -Wl,-rpath,'$$ORIGIN/../conflictA:$$ORIGIN/../conflictB' -o $@

$(CYCLE_FIXTURE_STAMP): tests/dependency_cycle_a.c tests/dependency_cycle_b.c | $(BUILD_DIR)
	mkdir -p $(EDGE_FIXTURE_DIR)/cycle $(EDGE_FIXTURE_DIR)/bin
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared tests/dependency_cycle_a.c -Wl,-soname,libgrifo_cycle_a.so -o $(EDGE_FIXTURE_DIR)/cycle/libgrifo_cycle_a.so
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared tests/dependency_cycle_b.c -L$(EDGE_FIXTURE_DIR)/cycle -lgrifo_cycle_a -Wl,-soname,libgrifo_cycle_b.so -o $(EDGE_FIXTURE_DIR)/cycle/libgrifo_cycle_b.so
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared tests/dependency_cycle_a.c -L$(EDGE_FIXTURE_DIR)/cycle -lgrifo_cycle_b -Wl,-soname,libgrifo_cycle_a.so -o $(EDGE_FIXTURE_DIR)/cycle/libgrifo_cycle_a.so
	touch $@

$(CYCLE_FIXTURE_ROOT): tests/dependency_cycle_root.c $(CYCLE_FIXTURE_STAMP)
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/dependency_cycle_root.c -L$(EDGE_FIXTURE_DIR)/cycle -lgrifo_cycle_a -Wl,-rpath-link,$(EDGE_FIXTURE_DIR)/cycle -Wl,--disable-new-dtags -Wl,-rpath,'$$ORIGIN/../cycle' -o $@


$(CONTEXT_CYCLE_ROOT): tests/dependency_cycle_branch_a.c tests/dependency_cycle_branch_c.c tests/dependency_cycle_context_root.c $(CYCLE_FIXTURE_STAMP)
	mkdir -p $(CONTEXT_CYCLE_DIR)/branchA $(CONTEXT_CYCLE_DIR)/branchC $(CONTEXT_CYCLE_DIR)/commonA $(CONTEXT_CYCLE_DIR)/commonC $(CONTEXT_CYCLE_DIR)/bin
	ln -sf ../../cycle/libgrifo_cycle_a.so $(CONTEXT_CYCLE_DIR)/commonA/libgrifo_cycle_a.so
	ln -sf ../../cycle/libgrifo_cycle_b.so $(CONTEXT_CYCLE_DIR)/commonA/libgrifo_cycle_b.so
	ln -sf ../../cycle/libgrifo_cycle_a.so $(CONTEXT_CYCLE_DIR)/commonC/libgrifo_cycle_a.so
	ln -sf ../../cycle/libgrifo_cycle_b.so $(CONTEXT_CYCLE_DIR)/commonC/libgrifo_cycle_b.so
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared tests/dependency_cycle_branch_a.c -L$(CONTEXT_CYCLE_DIR)/commonA -lgrifo_cycle_a -Wl,--disable-new-dtags -Wl,-rpath,'$$ORIGIN/../commonA' -Wl,-soname,libgrifo_cycle_branch_a.so -o $(CONTEXT_CYCLE_DIR)/branchA/libgrifo_cycle_branch_a.so
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared tests/dependency_cycle_branch_c.c -L$(CONTEXT_CYCLE_DIR)/commonC -lgrifo_cycle_a -Wl,--disable-new-dtags -Wl,-rpath,'$$ORIGIN/../commonC' -Wl,-soname,libgrifo_cycle_branch_c.so -o $(CONTEXT_CYCLE_DIR)/branchC/libgrifo_cycle_branch_c.so
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/dependency_cycle_context_root.c -L$(CONTEXT_CYCLE_DIR)/branchA -lgrifo_cycle_branch_a -L$(CONTEXT_CYCLE_DIR)/branchC -lgrifo_cycle_branch_c -Wl,-rpath-link,$(CONTEXT_CYCLE_DIR)/commonA -Wl,-rpath-link,$(CONTEXT_CYCLE_DIR)/commonC -Wl,--enable-new-dtags -Wl,-rpath,'$$ORIGIN/../branchA:$$ORIGIN/../branchC' -o $@


$(RPATH_PRECEDENCE_LOCAL): tests/dependency_precedence_leaf_local.c | $(BUILD_DIR)
	mkdir -p $(RPATH_PRECEDENCE_DIR)/local $(RPATH_PRECEDENCE_DIR)/inherited $(RPATH_PRECEDENCE_DIR)/middle $(RPATH_PRECEDENCE_DIR)/bin
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared $< -Wl,-soname,libgrifo_precedence_leaf.so -o $@

$(RPATH_PRECEDENCE_INHERITED): tests/dependency_precedence_leaf_inherited.c | $(BUILD_DIR)
	mkdir -p $(RPATH_PRECEDENCE_DIR)/local $(RPATH_PRECEDENCE_DIR)/inherited $(RPATH_PRECEDENCE_DIR)/middle $(RPATH_PRECEDENCE_DIR)/bin
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared $< -Wl,-soname,libgrifo_precedence_leaf.so -o $@

$(RPATH_PRECEDENCE_MIDDLE): tests/dependency_precedence_middle.c $(RPATH_PRECEDENCE_LOCAL)
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared $< -L$(RPATH_PRECEDENCE_DIR)/local -lgrifo_precedence_leaf -Wl,--disable-new-dtags -Wl,-rpath,'$$ORIGIN/../local' -Wl,-soname,libgrifo_precedence_middle.so -o $@

$(RPATH_PRECEDENCE_ROOT): tests/dependency_precedence_root.c $(RPATH_PRECEDENCE_MIDDLE) $(RPATH_PRECEDENCE_INHERITED)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< -L$(RPATH_PRECEDENCE_DIR)/middle -lgrifo_precedence_middle -Wl,-rpath-link,$(RPATH_PRECEDENCE_DIR)/local -Wl,--disable-new-dtags -Wl,-rpath,'$$ORIGIN/../middle:$$ORIGIN/../inherited' -o $@

$(TEST_DEPENDENCY_PRECEDENCE): tests/test_dependency_precedence.c $(LIB) $(RPATH_PRECEDENCE_ROOT) $(SQLITE_OBJ) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) $(SQLITE_OBJ) $(SQLITE_LIBS) -o $@

$(ANCESTRAL_RPATH_MIDDLE_LEAF): tests/dependency_ancestral_leaf_middle.c | $(BUILD_DIR)
	mkdir -p $(ANCESTRAL_RPATH_DIR)/middle_candidate $(ANCESTRAL_RPATH_DIR)/root_candidate $(ANCESTRAL_RPATH_DIR)/middle $(ANCESTRAL_RPATH_DIR)/consumer $(ANCESTRAL_RPATH_DIR)/bin
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared $< -Wl,-soname,libgrifo_ancestral_leaf.so -o $@

$(ANCESTRAL_RPATH_ROOT_LEAF): tests/dependency_ancestral_leaf_root.c | $(BUILD_DIR)
	mkdir -p $(ANCESTRAL_RPATH_DIR)/middle_candidate $(ANCESTRAL_RPATH_DIR)/root_candidate $(ANCESTRAL_RPATH_DIR)/middle $(ANCESTRAL_RPATH_DIR)/consumer $(ANCESTRAL_RPATH_DIR)/bin
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared $< -Wl,-soname,libgrifo_ancestral_leaf.so -o $@

$(ANCESTRAL_RPATH_CONSUMER): tests/dependency_ancestral_consumer.c $(ANCESTRAL_RPATH_MIDDLE_LEAF)
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared $< -L$(ANCESTRAL_RPATH_DIR)/middle_candidate -lgrifo_ancestral_leaf -Wl,-rpath-link,$(ANCESTRAL_RPATH_DIR)/middle_candidate -Wl,-soname,libgrifo_ancestral_consumer.so -o $@

$(ANCESTRAL_RPATH_MIDDLE): tests/dependency_ancestral_middle.c $(ANCESTRAL_RPATH_CONSUMER)
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared $< -L$(ANCESTRAL_RPATH_DIR)/consumer -lgrifo_ancestral_consumer -Wl,--disable-new-dtags -Wl,-rpath,'$$ORIGIN/../middle_candidate' -Wl,-soname,libgrifo_ancestral_middle.so -o $@

$(ANCESTRAL_RPATH_ROOT): tests/dependency_ancestral_root.c $(ANCESTRAL_RPATH_MIDDLE) $(ANCESTRAL_RPATH_ROOT_LEAF)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< -L$(ANCESTRAL_RPATH_DIR)/middle -lgrifo_ancestral_middle -Wl,-rpath-link,$(ANCESTRAL_RPATH_DIR)/consumer -Wl,-rpath-link,$(ANCESTRAL_RPATH_DIR)/middle_candidate -Wl,--disable-new-dtags -Wl,-rpath,'$$ORIGIN/../middle:$$ORIGIN/../consumer:$$ORIGIN/../root_candidate' -o $@

$(TEST_DEPENDENCY_ANCESTRAL_RPATH): tests/test_dependency_ancestral_rpath.c $(LIB) $(ANCESTRAL_RPATH_ROOT) $(SQLITE_OBJ) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) $(SQLITE_OBJ) $(SQLITE_LIBS) -o $@

$(ABSOLUTE_NEEDED_LIB): tests/dependency_absolute_needed.c | $(BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared $< -Wl,-soname,$(abspath $(ABSOLUTE_NEEDED_LIB)) -o $@

$(ABSOLUTE_NEEDED_ROOT): tests/dependency_absolute_root.c $(ABSOLUTE_NEEDED_LIB)
	mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< -L$(ABSOLUTE_NEEDED_DIR)/lib -lgrifo_absolute_needed -o $@

$(TEST_DEPENDENCY_ABSOLUTE_NEEDED): tests/test_dependency_absolute_needed.c $(LIB) $(ABSOLUTE_NEEDED_ROOT) $(SQLITE_OBJ) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) $(SQLITE_OBJ) $(SQLITE_LIBS) -o $@

$(RELATIVE_NEEDED_LIB): tests/dependency_relative_needed.c | $(BUILD_DIR)
	mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -shared $< -Wl,-soname,lib/libgrifo_relative_needed.so -o $@

$(RELATIVE_NEEDED_ROOT): tests/dependency_relative_root.c $(RELATIVE_NEEDED_LIB)
	mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< -L$(RELATIVE_NEEDED_DIR)/lib -lgrifo_relative_needed -o $@

$(TEST_DEPENDENCY_RELATIVE_NEEDED): tests/test_dependency_relative_needed.c $(LIB) $(RELATIVE_NEEDED_ROOT) $(SQLITE_OBJ) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) $(SQLITE_OBJ) $(SQLITE_LIBS) -o $@


$(TEST_DEPENDENCY_GRAPH_EDGES): tests/test_dependency_graph_edges.c $(LIB) $(CONFLICT_FIXTURE_ROOT) $(CYCLE_FIXTURE_ROOT) $(SQLITE_OBJ) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) $(SQLITE_OBJ) $(SQLITE_LIBS) -o $@

$(TEST_DEPENDENCY): tests/test_dependency.c $(LIB) $(TEST_DEPENDENCY_FIXTURE) $(SQLITE_OBJ) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(TEST_DEPENDENCY_FIXTURE) $(LIB) $(SQLITE_OBJ) -Wl,-rpath,'$$ORIGIN' $(SQLITE_LIBS) -o $@

$(TEST_JOURNAL): tests/test_journal.c $(LIB) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) -o $@

$(TEST_SECURITY_DENYLIST): tests/test_security_denylist.c $(LIB) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) -o $@

test: build/grifo-sandbox build/grifo-sandbox.bin $(TEST_JOURNAL) $(TEST_SECURITY_DENYLIST) $(TEST_DEPENDENCY_GATE) $(TEST_DISTRIBUTION) $(TEST_CORE) $(TEST_PROCESS) $(TEST_PROCFS_HELPER) $(TEST_RESOURCE) $(TEST_NAMESPACE) $(TEST_USER_NAMESPACE) $(TEST_USER_NAMESPACE_INTEGRATION) $(TEST_FILESYSTEM) $(TEST_PID_MANAGER) $(TEST_DEPENDENCY) $(TEST_DEPENDENCY_RPATH) $(TEST_DEPENDENCY_CONTEXT) $(TEST_DEPENDENCY_GRAPH_EDGES) $(CONTEXT_CYCLE_ROOT) $(TEST_DEPENDENCY_PRECEDENCE) $(TEST_DEPENDENCY_ANCESTRAL_RPATH) $(TEST_DEPENDENCY_ABSOLUTE_NEEDED) $(TEST_DEPENDENCY_RELATIVE_NEEDED)
	./$(TEST_DEPENDENCY_GATE)
	./$(TEST_JOURNAL)
	./$(TEST_SECURITY_DENYLIST)
	./$(TEST_DISTRIBUTION)
	./$(TEST_CORE)
	./$(TEST_PROCESS) ./$(TEST_PROCFS_HELPER)
	./$(TEST_RESOURCE)
	./$(TEST_NAMESPACE)
	./$(TEST_USER_NAMESPACE)
	./$(TEST_USER_NAMESPACE_INTEGRATION)
	./$(TEST_FILESYSTEM)
	./$(TEST_PID_MANAGER)
	./$(TEST_DEPENDENCY)
	$(RPATH_FIXTURE_ROOT)
	! $(RUNPATH_FIXTURE_ROOT)
	./$(TEST_DEPENDENCY_RPATH) $(RPATH_FIXTURE_ROOT) $(RUNPATH_FIXTURE_ROOT)
	./$(TEST_DEPENDENCY_CONTEXT) $(CONTEXT_FIXTURE_ROOT)
	./$(TEST_DEPENDENCY_GRAPH_EDGES) $(CONFLICT_FIXTURE_ROOT) $(CYCLE_FIXTURE_ROOT) $(CONTEXT_CYCLE_ROOT)
	$(RPATH_PRECEDENCE_ROOT)
	./$(TEST_DEPENDENCY_PRECEDENCE) $(RPATH_PRECEDENCE_ROOT)
	$(ANCESTRAL_RPATH_ROOT)
	./$(TEST_DEPENDENCY_ANCESTRAL_RPATH) $(ANCESTRAL_RPATH_ROOT)
	./$(TEST_DEPENDENCY_ABSOLUTE_NEEDED) $(ABSOLUTE_NEEDED_ROOT) $(abspath $(ABSOLUTE_NEEDED_LIB))
	./$(TEST_DEPENDENCY_RELATIVE_NEEDED) $(RELATIVE_NEEDED_ROOT) $(RELATIVE_NEEDED_DIR) $(RELATIVE_NEEDED_LIB)
	sh tests/test_dependency_negative.sh ./build/grifo-sandbox
	sh tests/test_distros.sh ./build/grifo-sandbox
	sh tests/test_contract.sh
	sh tests/test_capabilities.sh
	sh tests/test_negative_isolation.sh
	sh tests/test_profile_matrix.sh
	sh tests/test_sh_equivalence.sh
	sh tests/test_cli_hardening.sh

clean:
	rm -rf $(BUILD_DIR) build-san

$(TEST_DEPENDENCY_GATE): tests/test_dependency_gate.c $(LIB) $(SQLITE_OBJ) | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LIB) $(SQLITE_OBJ) $(SQLITE_LIBS) -o $@

# Testes unitarios sob AddressSanitizer + UBSan (build separado em build-san).
# Leak check so nos que nao fazem fork/seccomp (o LSan nao convive com eles).
SAN_DIR := build-san
SAN_CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -Werror -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
SAN_LEAK_TESTS := test_core test_distribution test_journal test_filesystem test_namespace test_user_namespace test_resource test_dependency test_dependency_gate
SAN_FORK_TESTS := test_process test_pid_manager test_security_denylist
sanitize:
	$(MAKE) BUILD_DIR=$(SAN_DIR) CFLAGS="$(SAN_CFLAGS)" CC="$(CC) -fsanitize=address,undefined" \
		$(addprefix $(SAN_DIR)/,$(SAN_LEAK_TESTS) $(SAN_FORK_TESTS))
	$(CC) -std=c11 -static tests/test_procfs_helper.c -o $(SAN_DIR)/test_procfs_helper
	set -e; for t in $(SAN_LEAK_TESTS); do ASAN_OPTIONS=detect_leaks=1 ./$(SAN_DIR)/$$t; done
	set -e; ASAN_OPTIONS=detect_leaks=0 ./$(SAN_DIR)/test_process ./$(SAN_DIR)/test_procfs_helper
	set -e; ASAN_OPTIONS=detect_leaks=0 ./$(SAN_DIR)/test_pid_manager
	set -e; ASAN_OPTIONS=detect_leaks=0 ./$(SAN_DIR)/test_security_denylist

-include $(wildcard $(BUILD_DIR)/*.d)
