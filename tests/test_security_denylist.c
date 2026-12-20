#define _GNU_SOURCE
/* Denylist de seccomp: unshare/setns eram negados, mas clone() com
 * CLONE_NEW* criava os mesmos namespaces. Cada caso roda num filho
 * descartavel; o resultado volta pelo codigo de saida. */
#include <assert.h>
#include <errno.h>
#include <sched.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

#include "grifo_sandbox/security.h"

enum { CASE_CLONE_NEWUSER, CASE_CLONE_NEWNET, CASE_CLONE3, CASE_FORK,
       CASE_THREAD_FLAGS };

/* Executa o caso no filho com ou sem o filtro; codigo: 0 = syscall passou,
 * 1 = negada com EPERM, 2 = ENOSYS, 3 = outro erro. */
static int run_case(int which, int apply_filter)
{
    pid_t pid = fork();
    int status;
    assert(pid >= 0);
    if (pid == 0) {
        long rc;
        if (apply_filter) {
            gs_security_config_t config = GS_SECURITY_CONFIG_INIT;
            config.flags = GS_SECURITY_NO_NEW_PRIVS | GS_SECURITY_RESTRICT_SYSCALLS;
            if (gs_security_apply(&config) != GS_SECURITY_OK)
                _exit(99);
        }
        switch (which) {
        case CASE_CLONE_NEWUSER:
            rc = syscall(SYS_clone, CLONE_NEWUSER | SIGCHLD, 0, 0, 0, 0);
            break;
        case CASE_CLONE_NEWNET:
            rc = syscall(SYS_clone, CLONE_NEWNET | SIGCHLD, 0, 0, 0, 0);
            break;
        case CASE_CLONE3: {
            struct { unsigned long long flags, pidfd, child_tid, parent_tid,
                     exit_signal, stack, stack_size, tls; } args = { 0 };
            args.exit_signal = SIGCHLD;
#ifdef SYS_clone3
            rc = syscall(SYS_clone3, &args, sizeof(args));
#else
            errno = ENOSYS; rc = -1;
#endif
            break;
        }
        case CASE_THREAD_FLAGS:
            /* clone() sem CLONE_NEW* (equivalente a fork) continua permitido */
            rc = syscall(SYS_clone, SIGCHLD, 0, 0, 0, 0);
            if (rc == 0) _exit(0);
            break;
        default: /* CASE_FORK */
            rc = fork();
            if (rc == 0) _exit(0);
            break;
        }
        if (rc == 0) _exit(0);           /* o proprio filho do clone */
        if (rc > 0) { waitpid((pid_t)rc, NULL, 0); _exit(0); }
        _exit(errno == EPERM ? 1 : errno == ENOSYS ? 2 : 3);
    }
    assert(waitpid(pid, &status, 0) == pid);
    assert(WIFEXITED(status));
    return WEXITSTATUS(status);
}

int main(void)
{
    /* Controle: sem filtro o host precisa permitir criar userns, senao o
       teste nao prova nada sobre o filtro. */
    int baseline_user = run_case(CASE_CLONE_NEWUSER, 0);
    assert(run_case(CASE_FORK, 1) == 0);
    assert(run_case(CASE_THREAD_FLAGS, 1) == 0);
    if (baseline_user == 0) {
        assert(run_case(CASE_CLONE_NEWUSER, 1) == 1);
        assert(run_case(CASE_CLONE_NEWNET, 1) == 1);
    } else {
        puts("test_security_denylist: SKIP clone(CLONE_NEWUSER) (host nega userns)");
    }
    /* clone3 -> ENOSYS para a libc cair em clone(); se o kernel nem o tem,
       o resultado sem filtro ja e ENOSYS. */
    assert(run_case(CASE_CLONE3, 1) == 2);
    puts("test_security_denylist: ok");
    return 0;
}
