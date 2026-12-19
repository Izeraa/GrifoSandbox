/*
 * Adaptador de referência para o Grifo Agent.
 *
 * Mostra o contrato de consumo: o agente pede execução controlada
 * pela API pública, com perfil seguro e limites, e recebe resultado
 * estruturado. Nenhuma lógica do agente entra no runtime; a
 * dependência é sempre consumidor -> contrato do Sandbox.
 *
 * Compilar: cc -Iinclude examples/grifo_agent_adapter.c \
 *   build/runtime.o build/process.o build/resource.o \
 *   build/namespace.o build/user_namespace.o build/filesystem.o \
 *   build/fd_manager.o build/security.o build/pid_manager.o \
 *   build/distribution.o -o /tmp/grifo-agent-adapter
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "grifo_sandbox/namespace.h"
#include "grifo_sandbox/process.h"
#include "grifo_sandbox/security.h"
#include "grifo_sandbox/user_namespace.h"

int main(int argc, char **argv)
{
    static const char *const fallback[] = {"/bin/echo", "ola-do-agente", NULL};
    const char *const *command =
        argc > 1 ? (const char *const *)(argv + 1) : fallback;
    gs_process_spec_t spec;
    gs_process_result_t result;
    gs_namespace_config_t namespaces = GS_NAMESPACE_CONFIG_INIT;
    gs_user_namespace_config_t user_namespace = GS_USER_NAMESPACE_CONFIG_INIT;
    gs_security_config_t security = GS_SECURITY_CONFIG_INIT;

    memset(&spec, 0, sizeof(spec));
    spec.argv = command;
    spec.timeout_ms = 5000;
    spec.max_output_bytes = 65536;
    spec.stdin_mode = GS_PROCESS_STDIN_DEV_NULL;
    spec.stdin_fd = -1;

    namespaces.flags = GS_NAMESPACE_NETWORK | GS_NAMESPACE_UTS;
    user_namespace.uid_outside = (uint32_t)getuid();
    user_namespace.gid_outside = (uint32_t)getgid();

    /* O agente não desliga controle obrigatório: perfil shell com
       limites de CPU e arquivo por cima. */
    if (gs_security_profile_resolve(GS_SECURITY_PROFILE_SHELL, NULL,
                                    &security) != GS_SECURITY_OK)
        return 126;
    security.limit_cpu_seconds = 5;
    security.limit_file_bytes = 16u * 1024u * 1024u;
    security.limit_open_files = 256;

    memset(&result, 0, sizeof(result));
    if (gs_process_run_with_security(&spec, NULL, &namespaces,
                                     &user_namespace, &security,
                                     &result) != GS_PROCESS_OK) {
        fprintf(stderr, "adaptador: execucao recusada\n");
        return 126;
    }
    printf("exit=%d timed_out=%d stdout=%s", result.exit_code,
           result.timed_out, result.stdout_data ? result.stdout_data : "");
    {
        int exit_code = result.exit_code;
        gs_process_result_free(&result);
        return exit_code;
    }
}
