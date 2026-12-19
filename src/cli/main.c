/*
 * Grifo Sandbox CLI: cliente oficial da API/runtime (Etapa 3 do roadmap).
 *
 * O CLI não duplica lógica do núcleo: ele traduz argumentos para a
 * API pública (gs_process_run) e traduz o resultado para códigos de
 * saída estruturados, para automação por scripts .sh e outros
 * clientes poderem confiar no contrato.
 *
 * Códigos de saída:
 *   0..125  código de saída do comando executado
 *   124     timeout (mesma convenção do coreutils timeout)
 *   126     comando encontrado mas não executável / erro do runtime
 *   127     comando não encontrado
 *   128+N   comando morto pelo sinal N
 *   2       uso errado do CLI
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "grifo_sandbox/core.h"
#include "grifo_sandbox/process.h"
#include <unistd.h>

static void print_usage(FILE *out)
{
    fprintf(out,
        "Grifo Sandbox %s\n"
        "Uso:\n"
        "  grifo-sandbox run [--timeout MS] [--max-output BYTES] [--cwd DIR]\n"
        "                    [--namespace mount,network,ipc,uts,pid] [--user-namespace]\n"
        "                    [--security minimal|no-new-privs,drop-capabilities,seccomp-denylist,seccomp-allowlist]\n"
        "                    [--json] [--inherit-env] [--inherit-stdin] [--env NOME=valor] -- comando [args...]\n"
        "\n"
        "Padrão seguro: ambiente filtrado (PATH, LANG, LC_ALL, TZ), stdin em\n"
        "/dev/null, no_new_privs e capabilities removidas. Herança só com\n"
        "--inherit-env/--inherit-stdin explícitos.\n"
        "  grifo-sandbox version\n"
        "  grifo-sandbox help\n"
        "\n"
        "run executa o comando direto (sem shell), captura stdout e stderr\n"
        "separados e devolve o código de saída do comando. Timeout devolve\n"
        "124; comando morto por sinal devolve 128+sinal.\n",
        gs_version_string());
}

static int parse_unsigned(const char *text, unsigned long *value)
{
    char *end = NULL;
    unsigned long parsed;
    if (text == NULL || *text == '\0')
        return -1;
    parsed = strtoul(text, &end, 10);
    if (end == text || *end != '\0')
        return -1;
    *value = parsed;
    return 0;
}


static int parse_namespaces(const char *text, uint32_t *flags)
{
    static const struct { const char *name; uint32_t flag; } known[] = {
        { "mount", GS_NAMESPACE_MOUNT },
        { "network", GS_NAMESPACE_NETWORK },
        { "ipc", GS_NAMESPACE_IPC },
        { "uts", GS_NAMESPACE_UTS },
        { "pid", GS_NAMESPACE_PID },
    };
    char buffer[128];
    char *save = NULL;
    char *token;
    if (strlen(text) >= sizeof(buffer))
        return -1;
    strcpy(buffer, text);
    for (token = strtok_r(buffer, ",", &save); token != NULL;
         token = strtok_r(NULL, ",", &save)) {
        size_t i;
        int found = 0;
        for (i = 0; i < sizeof(known) / sizeof(known[0]); i++) {
            if (strcmp(token, known[i].name) == 0) {
                *flags |= known[i].flag;
                found = 1;
            }
        }
        if (!found)
            return -1;
    }
    return 0;
}

static int parse_security(const char *text, gs_security_config_t *config)
{
    static const struct { const char *name; uint32_t flag; } known[] = {
        { "no-new-privs", GS_SECURITY_NO_NEW_PRIVS },
        { "drop-capabilities", GS_SECURITY_DROP_CAPABILITIES },
        { "seccomp-denylist", GS_SECURITY_RESTRICT_SYSCALLS },
        { "seccomp-allowlist", GS_SECURITY_SECCOMP_ALLOWLIST_MINIMAL },
    };
    char buffer[256];
    char *save = NULL;
    char *token;
    if (strcmp(text, "minimal") == 0)
        return gs_security_profile_resolve(GS_SECURITY_PROFILE_MINIMAL, NULL, config) == GS_SECURITY_OK ? 0 : -1;
    if (strlen(text) >= sizeof(buffer))
        return -1;
    strcpy(buffer, text);
    config->flags = 0;
    for (token = strtok_r(buffer, ",", &save); token != NULL;
         token = strtok_r(NULL, ",", &save)) {
        size_t i;
        int found = 0;
        for (i = 0; i < sizeof(known) / sizeof(known[0]); i++) {
            if (strcmp(token, known[i].name) == 0) {
                config->flags |= known[i].flag;
                found = 1;
            }
        }
        if (!found)
            return -1;
    }
    return gs_security_config_validate(config) == GS_SECURITY_OK ? 0 : -1;
}

static void print_json_string(const char *data, size_t size)
{
    size_t i;
    putchar('"');
    for (i = 0; i < size; i++) {
        unsigned char c = (unsigned char)data[i];
        if (c == '"' || c == '\\')
            printf("\\%c", c);
        else if (c == '\n') printf("\\n");
        else if (c == '\r') printf("\\r");
        else if (c == '\t') printf("\\t");
        else if (c < 0x20) printf("\\u%04x", c);
        else putchar(c);
    }
    putchar('"');
}

static int command_run(int argc, char **argv)
{
    unsigned long timeout_ms = 0;
    unsigned long max_output = 0;
    const char *cwd = NULL;
    gs_namespace_config_t namespaces = GS_NAMESPACE_CONFIG_INIT;
    gs_security_config_t security = GS_SECURITY_CONFIG_INIT;
    gs_user_namespace_config_t user_namespace = GS_USER_NAMESPACE_CONFIG_INIT;
    int use_user_namespace = 0;
    int json = 0;
    int inherit_env = 0;
    int inherit_stdin = 0;
    const char *extra_env[64];
    size_t extra_env_count = 0;
    int index = 0;
    gs_process_spec_t spec;
    gs_process_result_t result;
    gs_process_status_t status;
    int exit_code;

    while (index < argc) {
        if (strcmp(argv[index], "--") == 0) {
            index++;
            break;
        }
        if (strcmp(argv[index], "--timeout") == 0 && index + 1 < argc) {
            if (parse_unsigned(argv[index + 1], &timeout_ms) != 0) {
                fprintf(stderr, "grifo-sandbox: --timeout precisa de milissegundos\n");
                return 2;
            }
            index += 2;
        } else if (strcmp(argv[index], "--max-output") == 0 && index + 1 < argc) {
            if (parse_unsigned(argv[index + 1], &max_output) != 0) {
                fprintf(stderr, "grifo-sandbox: --max-output precisa de bytes\n");
                return 2;
            }
            index += 2;
        } else if (strcmp(argv[index], "--cwd") == 0 && index + 1 < argc) {
            cwd = argv[index + 1];
            index += 2;
        } else if (strcmp(argv[index], "--namespace") == 0 && index + 1 < argc) {
            if (parse_namespaces(argv[index + 1], &namespaces.flags) != 0) {
                fprintf(stderr, "grifo-sandbox: namespace inválido: %s\n", argv[index + 1]);
                return 2;
            }
            index += 2;
        } else if (strcmp(argv[index], "--user-namespace") == 0) {
            use_user_namespace = 1;
            index += 1;
        } else if (strcmp(argv[index], "--security") == 0 && index + 1 < argc) {
            if (parse_security(argv[index + 1], &security) != 0) {
                fprintf(stderr, "grifo-sandbox: segurança inválida: %s\n", argv[index + 1]);
                return 2;
            }
            index += 2;
        } else if (strcmp(argv[index], "--inherit-env") == 0) {
            inherit_env = 1;
            index += 1;
        } else if (strcmp(argv[index], "--inherit-stdin") == 0) {
            inherit_stdin = 1;
            index += 1;
        } else if (strcmp(argv[index], "--env") == 0 && index + 1 < argc) {
            if (strchr(argv[index + 1], '=') == NULL || extra_env_count >= 64) {
                fprintf(stderr, "grifo-sandbox: --env precisa de NOME=valor\n");
                return 2;
            }
            extra_env[extra_env_count++] = argv[index + 1];
            index += 2;
        } else if (strcmp(argv[index], "--json") == 0) {
            json = 1;
            index += 1;
        } else {
            fprintf(stderr, "grifo-sandbox: opção desconhecida: %s\n", argv[index]);
            print_usage(stderr);
            return 2;
        }
    }
    if (index >= argc) {
        fprintf(stderr, "grifo-sandbox: run precisa de um comando depois de --\n");
        print_usage(stderr);
        return 2;
    }

    memset(&spec, 0, sizeof(spec));
    spec.argv = (const char *const *)(argv + index);
    spec.working_directory = cwd;
    spec.timeout_ms = (unsigned int)timeout_ms;
    spec.max_output_bytes = (size_t)max_output;
    /* Padrão seguro explícito: sem herança silenciosa. O ambiente é
       filtrado para o mínimo de funcionamento; segredos do processo
       pai não vazam para o comando. Herança é opt-in nomeado. */
    {
        static char path_env[4096];
        static char lang_env[256];
        static char lc_env[256];
        static char tz_env[256];
        static const char *filtered[68];
        size_t count = 0;
        size_t i;
        const char *value;
        if ((value = getenv("PATH")) != NULL) {
            snprintf(path_env, sizeof(path_env), "PATH=%s", value);
            filtered[count++] = path_env;
        }
        if ((value = getenv("LANG")) != NULL) {
            snprintf(lang_env, sizeof(lang_env), "LANG=%s", value);
            filtered[count++] = lang_env;
        }
        if ((value = getenv("LC_ALL")) != NULL) {
            snprintf(lc_env, sizeof(lc_env), "LC_ALL=%s", value);
            filtered[count++] = lc_env;
        }
        if ((value = getenv("TZ")) != NULL) {
            snprintf(tz_env, sizeof(tz_env), "TZ=%s", value);
            filtered[count++] = tz_env;
        }
        for (i = 0; i < extra_env_count; i++)
            filtered[count++] = extra_env[i];
        filtered[count] = NULL;
        spec.envp = inherit_env ? NULL : filtered;
    }
    spec.stdin_mode = inherit_stdin ? GS_PROCESS_STDIN_INHERIT : GS_PROCESS_STDIN_DEV_NULL;
    spec.stdin_fd = -1;
    if (security.flags == 0)
        security.flags = GS_SECURITY_NO_NEW_PRIVS | GS_SECURITY_DROP_CAPABILITIES;

    memset(&result, 0, sizeof(result));
    { /* padrão seguro sempre passa pelo caminho com security */
        /* Isolamento pedido é obrigatório: se falhar, recusa.
           Nunca degrada para execução sem isolamento. */
        if (use_user_namespace) {
            user_namespace.uid_outside = (uint32_t)getuid();
            user_namespace.gid_outside = (uint32_t)getgid();
        }
        status = gs_process_run_with_security(
            &spec, NULL, &namespaces,
            use_user_namespace ? &user_namespace : NULL,
            &security, &result);
    }
    if (status != GS_PROCESS_OK) {
        fprintf(stderr, "grifo-sandbox: %s\n", gs_process_status_string(status));
        gs_process_result_free(&result);
        return 126;
    }

    if (json) {
        printf("{\"exit_code\":%d,\"term_signal\":%d,\"timed_out\":%s,"
               "\"output_truncated\":%s,\"stdout\":",
               result.exit_code, result.term_signal,
               result.timed_out ? "true" : "false",
               result.output_truncated ? "true" : "false");
        print_json_string(result.stdout_data, result.stdout_size);
        printf(",\"stderr\":");
        print_json_string(result.stderr_data, result.stderr_size);
        printf("}\n");
    } else {
        if (result.stdout_size > 0)
            fwrite(result.stdout_data, 1, result.stdout_size, stdout);
        if (result.stderr_size > 0)
            fwrite(result.stderr_data, 1, result.stderr_size, stderr);
    }
    if (result.output_truncated)
        fprintf(stderr, "grifo-sandbox: saída truncada no limite de %lu bytes\n", max_output);

    if (result.timed_out)
        exit_code = 124;
    else if (result.term_signal > 0)
        exit_code = 128 + result.term_signal;
    else
        exit_code = result.exit_code;

    gs_process_result_free(&result);
    return exit_code;
}

int main(int argc, char **argv)
{
    gs_runtime_t runtime = GS_RUNTIME_INITIALIZER;

    if (argc < 2 || strcmp(argv[1], "help") == 0 || strcmp(argv[1], "--help") == 0) {
        print_usage(stdout);
        return argc < 2 ? 2 : 0;
    }
    if (strcmp(argv[1], "version") == 0 || strcmp(argv[1], "--version") == 0) {
        printf("grifo-sandbox %s\n", gs_version_string());
        return 0;
    }
    if (strcmp(argv[1], "run") == 0) {
        int exit_code;
        if (gs_runtime_init(&runtime) != GS_OK) {
            fprintf(stderr, "grifo-sandbox: runtime não inicializou\n");
            return 126;
        }
        exit_code = command_run(argc - 2, argv + 2);
        (void)gs_runtime_shutdown(&runtime);
        return exit_code;
    }

    fprintf(stderr, "grifo-sandbox: comando desconhecido: %s\n", argv[1]);
    print_usage(stderr);
    return 2;
}
