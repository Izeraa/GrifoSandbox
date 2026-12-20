#ifndef GRIFO_SANDBOX_PID_MANAGER_H
#define GRIFO_SANDBOX_PID_MANAGER_H

#include <stddef.h>
#include <sys/types.h>
#include "grifo_sandbox/security.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum gs_pid_status {
    GS_PID_OK = 0,
    GS_PID_ERROR_INVALID_ARGUMENT,
    GS_PID_ERROR_SYSTEM
} gs_pid_status_t;

typedef struct gs_pid_config {
    unsigned int shutdown_grace_ms;
} gs_pid_config_t;

typedef struct gs_pid_result {
    pid_t workload_pid;
    int exit_code;
    int term_signal;
    int interrupted;
    int descendants_reaped;
} gs_pid_result_t;

#define GS_PID_CONFIG_INIT { 1000 }

/*
 * Run as the supervisor process (PID 1 inside a PID namespace).
 * Starts argv as a child, forwards termination signals, reaps adopted
 * descendants, and terminates remaining members of the workload process
 * group after the main command exits. This function does not create a
 * PID namespace; the launcher must arrange that before calling it.
 *
 * argv is NULL-terminated and is executed directly, without a shell.
 * A zero grace period selects the default of 1000 ms.
 */
gs_pid_status_t gs_pid_manager_supervise(
    const char *const argv[],
    const gs_pid_config_t *config,
    gs_pid_result_t *result);

/*
 * Variant that applies the requested security profile inside the workload
 * child, after the supervisor has completed its fork and setup operations.
 * This is required for restrictive seccomp allowlists with a PID-namespace
 * supervisor. A NULL security pointer preserves the ordinary behavior.
 */
gs_pid_status_t gs_pid_manager_supervise_with_security(
    const char *const argv[],
    const gs_pid_config_t *config,
    const gs_security_config_t *security,
    gs_pid_result_t *result);

/*
 * Como gs_pid_manager_supervise_with_security, mas o workload roda com o
 * ambiente envp (vetor terminado em NULL, passado a execvpe; vetor vazio =
 * ambiente vazio). envp == NULL herda o ambiente do supervisor. Necessario
 * para que gs_process_spec_t.envp valha tambem dentro de um PID namespace.
 */
gs_pid_status_t gs_pid_manager_supervise_with_environment(
    const char *const argv[],
    const gs_pid_config_t *config,
    const gs_security_config_t *security,
    const char *const envp[],
    gs_pid_result_t *result);

const char *gs_pid_status_string(gs_pid_status_t status);

#ifdef __cplusplus
}
#endif
#endif
