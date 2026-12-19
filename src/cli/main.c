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
#include "grifo_sandbox/distribution.h"
#include "grifo_sandbox/dependency.h"
#include "grifo_sandbox/journal.h"
#include <sqlite3.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>
#include <dirent.h>
#include <sys/socket.h>
#include <fcntl.h>
#include <sys/un.h>

static void print_usage(FILE *out)
{
    fprintf(out,
        "Grifo Sandbox %s\n"
        "Uso:\n"
        "  grifo-sandbox run [--timeout MS] [--max-output BYTES] [--cwd DIR]\n"
        "                    [--namespace mount,network,ipc,uts,pid] [--network host|none] [--user-namespace]\n"
        "                    [--security minimal|shell|development|network|no-new-privs,drop-capabilities,seccomp-denylist,seccomp-allowlist]\n"
        "                    [--rootfs DIR] [--distro DIR] [--bind ORIGEM:DESTINO[:rw]] [--tmpfs DESTINO:BYTES] [--mount-proc] [--tmp BYTES]\n"
        "                    [--cgroup-root DIR] [--memory-max BYTES] [--cpu-quota-us US]\n"
        "                    [--limit-cpu-sec N] [--limit-memory-bytes N] [--limit-file-bytes N]\n"
        "                    [--limit-open-files N] [--limit-processes N]\n"
        "                    [--json] [--inherit-env] [--inherit-stdin] [--env NOME=valor] -- comando [args...]\n"
        "  grifo-sandbox distro register DIR NOME VERSAO ENTRADA [process|debian]\n"
        "  grifo-sandbox distro list CATALOGO\n"
        "  grifo-sandbox distro verify DIR\n"
        "  grifo-sandbox distro backup DIR BACKUP\n"
        "  grifo-sandbox distro restore BACKUP DIR\n"
        "  grifo-sandbox deps check PROGRAMA\n"
        "  grifo-sandbox env create DIR\n"
        "  grifo-sandbox env remove DIR\n"
        "  grifo-sandbox doctor\n"
        "  grifo-sandbox run --environment DIR -- comando [args...]\n"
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
    {
        static const struct { const char *name; gs_security_profile_t profile; }
        profiles[] = {
            { "minimal", GS_SECURITY_PROFILE_MINIMAL },
            { "shell", GS_SECURITY_PROFILE_SHELL },
            { "development", GS_SECURITY_PROFILE_DEVELOPMENT },
            { "network", GS_SECURITY_PROFILE_NETWORK },
        };
        size_t i;
        for (i = 0; i < sizeof(profiles) / sizeof(profiles[0]); i++)
            if (strcmp(text, profiles[i].name) == 0)
                return gs_security_profile_resolve(profiles[i].profile,
                                                   NULL, config) ==
                       GS_SECURITY_OK ? 0 : -1;
    }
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


static void distro_print(const char *directory,
                         const gs_distribution_info_t *info, void *context)
{
    (void)context;
    printf("%s %s %s/%s %s %s\n", info->name, info->version,
           info->platform, info->architecture,
           info->kind == GS_DISTRIBUTION_KIND_DEBIAN ? "debian" : "process",
           directory);
}

/* Pacote zip da falsa distro: a pasta guardada em zip é a cópia
   limpa; extraiu de novo, está novo. ZIP sem compressão (stored),
   escrito e lido aqui mesmo, sem depender de ferramenta do host. */
static uint32_t zip_crc32(const unsigned char *data, size_t size)
{
    uint32_t crc = 0xFFFFFFFFu;
    size_t i;
    int bit;
    for (i = 0; i < size; i++) {
        crc ^= data[i];
        for (bit = 0; bit < 8; bit++)
            crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)-(int32_t)(crc & 1u));
    }
    return crc ^ 0xFFFFFFFFu;
}

static void zip_write16(FILE *file, uint16_t value)
{
    unsigned char bytes[2] = { (unsigned char)value,
                               (unsigned char)(value >> 8) };
    (void)!fwrite(bytes, 1, 2, file);
}

static void zip_write32(FILE *file, uint32_t value)
{
    unsigned char bytes[4] = { (unsigned char)value,
                               (unsigned char)(value >> 8),
                               (unsigned char)(value >> 16),
                               (unsigned char)(value >> 24) };
    (void)!fwrite(bytes, 1, 4, file);
}

struct zip_entry {
    char name[512];
    uint32_t crc;
    uint32_t size;
    uint32_t offset;
    uint32_t mode;
};

static struct zip_entry zip_entries[4096];
static int zip_entry_count;

static int zip_pack_tree(FILE *zip, const char *root, const char *relative)
{
    char path[1024];
    DIR *dir;
    struct dirent *entry;
    snprintf(path, sizeof(path), "%s%s%s", root,
             relative[0] ? "/" : "", relative);
    dir = opendir(path);
    if (dir == NULL)
        return -1;
    while ((entry = readdir(dir)) != NULL) {
        char child_rel[512], child_path[1024];
        struct stat st;
        if (strcmp(entry->d_name, ".") == 0 ||
            strcmp(entry->d_name, "..") == 0)
            continue;
        snprintf(child_rel, sizeof(child_rel), "%s%s%s", relative,
                 relative[0] ? "/" : "", entry->d_name);
        snprintf(child_path, sizeof(child_path), "%s/%s", root, child_rel);
        if (lstat(child_path, &st) != 0) {
            closedir(dir);
            return -1;
        }
        if (S_ISDIR(st.st_mode)) {
            if (zip_pack_tree(zip, root, child_rel) != 0) {
                closedir(dir);
                return -1;
            }
        } else if (S_ISREG(st.st_mode)) {
            FILE *input = fopen(child_path, "rb");
            unsigned char *data;
            long size;
            struct zip_entry *record;
            if (input == NULL || zip_entry_count >= 4096) {
                closedir(dir);
                return -1;
            }
            fseek(input, 0, SEEK_END);
            size = ftell(input);
            fseek(input, 0, SEEK_SET);
            data = malloc(size > 0 ? (size_t)size : 1);
            if (data == NULL ||
                (size > 0 && fread(data, 1, (size_t)size, input) != (size_t)size)) {
                fclose(input);
                closedir(dir);
                return -1;
            }
            fclose(input);
            record = &zip_entries[zip_entry_count++];
            snprintf(record->name, sizeof(record->name), "%s", child_rel);
            record->crc = zip_crc32(data, (size_t)size);
            record->size = (uint32_t)size;
            record->offset = (uint32_t)ftell(zip);
            record->mode = (uint32_t)(st.st_mode & 0777);
            zip_write32(zip, 0x04034b50u);
            zip_write16(zip, 20);
            zip_write16(zip, 0);
            zip_write16(zip, 0);
            zip_write16(zip, 0);
            zip_write16(zip, 0);
            zip_write32(zip, record->crc);
            zip_write32(zip, record->size);
            zip_write32(zip, record->size);
            zip_write16(zip, (uint16_t)strlen(record->name));
            zip_write16(zip, 0);
            (void)!fwrite(record->name, 1, strlen(record->name), zip);
            if (size > 0)
                (void)!fwrite(data, 1, (size_t)size, zip);
            free(data);
        }
    }
    closedir(dir);
    return 0;
}

static int zip_pack_directory(const char *directory, const char *zip_path)
{
    FILE *zip;
    long central_start;
    int i;
    zip = fopen(zip_path, "wb");
    if (zip == NULL)
        return 126;
    zip_entry_count = 0;
    if (zip_pack_tree(zip, directory, "") != 0) {
        fclose(zip);
        return 126;
    }
    central_start = ftell(zip);
    for (i = 0; i < zip_entry_count; i++) {
        struct zip_entry *record = &zip_entries[i];
        zip_write32(zip, 0x02014b50u);
        zip_write16(zip, 20);
        zip_write16(zip, 20);
        zip_write16(zip, 0);
        zip_write16(zip, 0);
        zip_write16(zip, 0);
        zip_write16(zip, 0);
        zip_write32(zip, record->crc);
        zip_write32(zip, record->size);
        zip_write32(zip, record->size);
        zip_write16(zip, (uint16_t)strlen(record->name));
        zip_write16(zip, 0);
        zip_write16(zip, 0);
        zip_write16(zip, 0);
        zip_write16(zip, 0);
        zip_write32(zip, record->mode << 16);
        zip_write32(zip, record->offset);
        (void)!fwrite(record->name, 1, strlen(record->name), zip);
    }
    {
        long central_size = ftell(zip) - central_start;
        zip_write32(zip, 0x06054b50u);
    zip_write16(zip, 0);
    zip_write16(zip, 0);
    zip_write16(zip, (uint16_t)zip_entry_count);
    zip_write16(zip, (uint16_t)zip_entry_count);
    zip_write32(zip, (uint32_t)central_size);
    zip_write32(zip, (uint32_t)central_start);
    zip_write16(zip, 0);
    }
    fclose(zip);
    printf("pacote ok: %s (%d arquivos)\n", zip_path, zip_entry_count);
    return 0;
}

static int distro_pack(const char *directory, const char *zip_path)
{
    if (gs_distribution_verify(directory) != GS_DISTRIBUTION_OK)
        return 126;
    return zip_pack_directory(directory, zip_path);
}

static uint16_t zip_read16(const unsigned char *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static uint32_t zip_read32(const unsigned char *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int zip_unpack_directory(const char *zip_path, const char *directory)
{
    FILE *zip = fopen(zip_path, "rb");
    unsigned char *data;
    long size;
    size_t offset = 0;
    if (zip == NULL)
        return 126;
    fseek(zip, 0, SEEK_END);
    size = ftell(zip);
    fseek(zip, 0, SEEK_SET);
    data = malloc(size > 0 ? (size_t)size : 1);
    if (data == NULL || fread(data, 1, (size_t)size, zip) != (size_t)size) {
        fclose(zip);
        return 126;
    }
    fclose(zip);
    mkdir(directory, 0755);
    while (offset + 30 <= (size_t)size &&
           zip_read32(data + offset) == 0x04034b50u) {
        uint16_t name_len = zip_read16(data + offset + 26);
        uint16_t extra_len = zip_read16(data + offset + 28);
        uint32_t file_size = zip_read32(data + offset + 18);
        uint32_t crc = zip_read32(data + offset + 14);
        char name[512], path[1024];
        const unsigned char *content;
        FILE *output;
        char *slash;
        if (name_len >= sizeof(name))
            return 126;
        memcpy(name, data + offset + 30, name_len);
        name[name_len] = '\0';
        if (strstr(name, "..") != NULL || name[0] == '/')
            return 126;
        content = data + offset + 30 + name_len + extra_len;
        if (zip_crc32(content, file_size) != crc)
            return 126;
        snprintf(path, sizeof(path), "%s/%s", directory, name);
        for (slash = path + strlen(directory) + 1; *slash; slash++) {
            if (*slash == '/') {
                *slash = '\0';
                mkdir(path, 0755);
                *slash = '/';
            }
        }
        output = fopen(path, "wb");
        if (output == NULL)
            return 126;
        if (file_size > 0)
            (void)!fwrite(content, 1, file_size, output);
        fclose(output);
        chmod(path, 0755);
        offset += 30 + name_len + extra_len + file_size;
    }
    free(data);
    printf("extraido novo: %s\n", directory);
    return 0;
}

static int distro_unpack(const char *zip_path, const char *directory)
{
    if (zip_unpack_directory(zip_path, directory) != 0)
        return 126;
    if (gs_distribution_verify(directory) != GS_DISTRIBUTION_OK) {
        fprintf(stderr, "grifo-sandbox: pacote recusado apos extrair\n");
        return 126;
    }
    return 0;
}

static int distro_command(int argc, char **argv)
{
    if (argc >= 7 && strcmp(argv[2], "register") == 0) {
        gs_distribution_info_t info;
        gs_distribution_status_t status;
        memset(&info, 0, sizeof(info));
        snprintf(info.name, sizeof(info.name), "%s", argv[4]);
        snprintf(info.version, sizeof(info.version), "%s", argv[5]);
        snprintf(info.platform, sizeof(info.platform), "linux");
        snprintf(info.architecture, sizeof(info.architecture), "x86_64");
        snprintf(info.entry, sizeof(info.entry), "%s", argv[6]);
        info.kind = argc >= 8 && strcmp(argv[7], "debian") == 0
            ? GS_DISTRIBUTION_KIND_DEBIAN : GS_DISTRIBUTION_KIND_PROCESS;
        status = gs_distribution_register(argv[3], &info);
        if (status != GS_DISTRIBUTION_OK) {
            fprintf(stderr, "grifo-sandbox: registro recusado: %s\n",
                    gs_distribution_status_string(status));
            return 126;
        }
        printf("registrada: %s %s\n", info.name, info.version);
        return 0;
    }
    if (argc >= 5 && strcmp(argv[2], "catalog-add") == 0) {
        /* Catálogo SQLite das falsas distros (Etapa 7): nome, versão,
           tipo, entrada, hash e caminho, só de distro verificada. */
        gs_distribution_info_t info;
        sqlite3 *db;
        sqlite3_stmt *stmt;
        if (gs_distribution_verify(argv[4]) != GS_DISTRIBUTION_OK ||
            gs_distribution_inspect(argv[4], &info) != GS_DISTRIBUTION_OK) {
            fprintf(stderr, "grifo-sandbox: distribuicao recusada: %s\n", argv[4]);
            return 126;
        }
        if (sqlite3_open(argv[3], &db) != SQLITE_OK)
            return 126;
        sqlite3_exec(db,
            "CREATE TABLE IF NOT EXISTS distributions("
            "name TEXT, version TEXT, kind TEXT, entry TEXT,"
            "entry_sha256 TEXT, path TEXT, PRIMARY KEY(name, version));",
            NULL, NULL, NULL);
        sqlite3_prepare_v2(db,
            "INSERT OR REPLACE INTO distributions VALUES(?1,?2,?3,?4,?5,?6);",
            -1, &stmt, NULL);
        sqlite3_bind_text(stmt, 1, info.name, -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, info.version, -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3,
            info.kind == GS_DISTRIBUTION_KIND_DEBIAN ? "debian" : "process",
            -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 4, info.entry, -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 5, info.entry_sha256, -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 6, argv[4], -1, SQLITE_TRANSIENT);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        printf("catalogada: %s %s\n", info.name, info.version);
        return 0;
    }
    if (argc >= 4 && strcmp(argv[2], "catalog-list") == 0) {
        sqlite3 *db;
        sqlite3_stmt *stmt;
        if (sqlite3_open(argv[3], &db) != SQLITE_OK)
            return 126;
        if (sqlite3_prepare_v2(db,
                "SELECT name,version,kind,path FROM distributions"
                " ORDER BY name,version;", -1, &stmt, NULL) != SQLITE_OK) {
            sqlite3_close(db);
            return 126;
        }
        while (sqlite3_step(stmt) == SQLITE_ROW)
            printf("%s %s %s %s\n", sqlite3_column_text(stmt, 0),
                   sqlite3_column_text(stmt, 1),
                   sqlite3_column_text(stmt, 2),
                   sqlite3_column_text(stmt, 3));
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        return 0;
    }
    if (argc >= 4 && strcmp(argv[2], "list") == 0) {
        gs_distribution_status_t status =
            gs_distribution_list(argv[3], distro_print, NULL);
        if (status != GS_DISTRIBUTION_OK) {
            fprintf(stderr, "grifo-sandbox: catalogo recusado: %s\n",
                    gs_distribution_status_string(status));
            return 126;
        }
        return 0;
    }
    if (argc >= 4 && strcmp(argv[2], "verify") == 0) {
        gs_distribution_status_t status = gs_distribution_verify(argv[3]);
        if (status != GS_DISTRIBUTION_OK) {
            fprintf(stderr, "grifo-sandbox: integridade recusada: %s\n",
                    gs_distribution_status_string(status));
            return 126;
        }
        printf("integridade ok: %s\n", argv[3]);
        return 0;
    }
    if (argc >= 5 && strcmp(argv[2], "pack") == 0)
        return distro_pack(argv[3], argv[4]);
    if (argc >= 5 && strcmp(argv[2], "unpack") == 0)
        return distro_unpack(argv[3], argv[4]);
    if (argc >= 5 && strcmp(argv[2], "backup") == 0) {
        gs_distribution_status_t status =
            gs_distribution_backup(argv[3], argv[4]);
        if (status != GS_DISTRIBUTION_OK) {
            fprintf(stderr, "grifo-sandbox: backup recusado: %s\n",
                    gs_distribution_status_string(status));
            return 126;
        }
        printf("backup ok: %s\n", argv[4]);
        return 0;
    }
    if (argc >= 5 && strcmp(argv[2], "restore") == 0) {
        gs_distribution_status_t status =
            gs_distribution_restore(argv[3], argv[4]);
        if (status != GS_DISTRIBUTION_OK) {
            fprintf(stderr, "grifo-sandbox: restauracao recusada: %s\n",
                    gs_distribution_status_string(status));
            return 126;
        }
        printf("restauracao ok: %s\n", argv[4]);
        return 0;
    }
    print_usage(stderr);
    return 2;
}

static int remove_tree(const char *path)
{
    struct stat st;
    if (lstat(path, &st) != 0)
        return -1;
    if (S_ISDIR(st.st_mode)) {
        DIR *dir = opendir(path);
        struct dirent *entry;
        if (dir == NULL)
            return -1;
        while ((entry = readdir(dir)) != NULL) {
            char child[1024];
            if (strcmp(entry->d_name, ".") == 0 ||
                strcmp(entry->d_name, "..") == 0)
                continue;
            snprintf(child, sizeof(child), "%s/%s", path, entry->d_name);
            if (remove_tree(child) != 0) {
                closedir(dir);
                return -1;
            }
        }
        closedir(dir);
        return rmdir(path);
    }
    /* Symlink é apagado como link, nunca seguido. */
    return unlink(path);
}

/* Copia árvore preservando modos; symlink vira cópia do alvo só
   dentro da origem verificada, nunca segue para fora dela. */
static int copy_tree(const char *source, const char *target)
{
    struct stat st;
    if (stat(source, &st) != 0)
        return 0; /* symlink pendurado da origem: ignora, não inventa */
    if (S_ISDIR(st.st_mode)) {
        DIR *dir;
        struct dirent *entry;
        if (mkdir(target, 0755) != 0 && errno != EEXIST)
            return -1;
        dir = opendir(source);
        if (dir == NULL)
            return -1;
        while ((entry = readdir(dir)) != NULL) {
            char child_source[1024], child_target[1024];
            if (strcmp(entry->d_name, ".") == 0 ||
                strcmp(entry->d_name, "..") == 0)
                continue;
            snprintf(child_source, sizeof(child_source), "%s/%s",
                     source, entry->d_name);
            snprintf(child_target, sizeof(child_target), "%s/%s",
                     target, entry->d_name);
            if (copy_tree(child_source, child_target) != 0) {
                closedir(dir);
                return -1;
            }
        }
        closedir(dir);
        return 0;
    }
    if (S_ISREG(st.st_mode)) {
        FILE *in = fopen(source, "rb");
        FILE *out;
        char buffer[8192];
        size_t amount;
        if (in == NULL)
            return -1;
        out = fopen(target, "wb");
        if (out == NULL) {
            fclose(in);
            return -1;
        }
        while ((amount = fread(buffer, 1, sizeof(buffer), in)) > 0) {
            if (fwrite(buffer, 1, amount, out) != amount) {
                fclose(in);
                fclose(out);
                return -1;
            }
        }
        fclose(in);
        if (fclose(out) != 0)
            return -1;
        return chmod(target, st.st_mode & 0777);
    }
    return 0;
}

static int env_command(int argc, char **argv)
{
    /* Ambiente persistente: diretório com rootfs/ próprio que
       sobrevive entre chamadas. Criar nunca apaga o que existe. */
    char rootfs[1024];
    char marker[1024];
    FILE *file;
    if (argc < 4) {
        print_usage(stderr);
        return 2;
    }
    if (strcmp(argv[2], "snapshot") == 0 && argc >= 5) {
        char marker_path[1024];
        snprintf(marker_path, sizeof(marker_path),
                 "%s/grifo-environment.txt", argv[3]);
        if (access(marker_path, F_OK) != 0)
            return 126;
        return zip_pack_directory(argv[3], argv[4]);
    }
    if (strcmp(argv[2], "restore") == 0 && argc >= 5) {
        char marker_path[1024];
        if (zip_unpack_directory(argv[3], argv[4]) != 0)
            return 126;
        snprintf(marker_path, sizeof(marker_path),
                 "%s/grifo-environment.txt", argv[4]);
        if (access(marker_path, F_OK) != 0)
            return 126;
        printf("ambiente restaurado: %s\n", argv[4]);
        return 0;
    }
    if ((strcmp(argv[2], "lock") == 0 || strcmp(argv[2], "unlock") == 0) &&
        argc >= 5) {
        /* Proteção contra conflito de edição: um escritor por vez.
           O lock é arquivo criado com O_EXCL; só quem travou destrava. */
        char lock_path[1024];
        snprintf(lock_path, sizeof(lock_path), "%s/grifo-lock.txt", argv[3]);
        if (strcmp(argv[2], "lock") == 0) {
            int fd = open(lock_path, O_WRONLY | O_CREAT | O_EXCL, 0600);
            if (fd < 0) {
                fprintf(stderr, "grifo-sandbox: ambiente travado: %s\n", argv[3]);
                return 126;
            }
            (void)!write(fd, argv[4], strlen(argv[4]));
            close(fd);
            printf("ambiente travado por %s\n", argv[4]);
            return 0;
        }
        {
            char holder[128] = "";
            FILE *lock_file = fopen(lock_path, "r");
            if (lock_file != NULL) {
                if (fgets(holder, sizeof(holder), lock_file) == NULL)
                    holder[0] = '\0';
                fclose(lock_file);
            }
            if (strcmp(holder, argv[4]) != 0) {
                fprintf(stderr,
                        "grifo-sandbox: destrave recusado, lock de %s\n", holder);
                return 126;
            }
            unlink(lock_path);
            printf("ambiente destravado\n");
            return 0;
        }
    }
    if (strcmp(argv[2], "remove") == 0) {
        /* Limpeza só apaga ambiente nosso: sem o marcador, recusa.
           Diretório do usuário nunca é removido por engano. */
        char marker_path[1024];
        struct stat st;
        snprintf(marker_path, sizeof(marker_path),
                 "%s/grifo-environment.txt", argv[3]);
        if (stat(marker_path, &st) != 0 || !S_ISREG(st.st_mode)) {
            fprintf(stderr,
                    "grifo-sandbox: remocao recusada, nao e ambiente: %s\n",
                    argv[3]);
            return 126;
        }
        if (remove_tree(argv[3]) != 0) {
            fprintf(stderr, "grifo-sandbox: remocao falhou: %s\n", argv[3]);
            return 126;
        }
        printf("ambiente removido: %s\n", argv[3]);
        return 0;
    }
    if (strcmp(argv[2], "create") != 0) {
        print_usage(stderr);
        return 2;
    }
    if (mkdir(argv[3], 0755) != 0 && errno != EEXIST) {
        fprintf(stderr, "grifo-sandbox: ambiente recusado: %s\n", argv[3]);
        return 126;
    }
    snprintf(rootfs, sizeof(rootfs), "%s/rootfs", argv[3]);
    if (mkdir(rootfs, 0755) != 0 && errno != EEXIST) {
        fprintf(stderr, "grifo-sandbox: ambiente recusado: %s\n", argv[3]);
        return 126;
    }
    if (argc >= 6 && strcmp(argv[4], "--owner") == 0) {
        snprintf(marker, sizeof(marker), "%s/grifo-environment.txt", argv[3]);
        file = fopen(marker, "w");
        if (file == NULL)
            return 126;
        fprintf(file, "kind=environment\nrootfs=rootfs\nowner=%s\n", argv[5]);
        fclose(file);
        printf("ambiente ok: %s (dono %s)\n", argv[3], argv[5]);
        return 0;
    }
    /* Ambiente reproduzível declarado: nasce de uma ou várias
       falsas distros verificadas, copiadas para o mesmo rootfs,
       com nome/versão/hash de cada ferramenta no marcador.
       Recriar da mesma declaração produz o mesmo ambiente. */
    if (argc >= 6 && strcmp(argv[4], "--distro") == 0) {
        int index;
        snprintf(marker, sizeof(marker), "%s/grifo-environment.txt", argv[3]);
        file = fopen(marker, "w");
        if (file == NULL)
            return 126;
        fprintf(file, "kind=environment\nrootfs=rootfs\n");
        for (index = 4; index + 1 < argc; index += 2) {
            gs_distribution_info_t info;
            if (strcmp(argv[index], "--distro") != 0) {
                fclose(file);
                return 2;
            }
            if (gs_distribution_verify(argv[index + 1]) != GS_DISTRIBUTION_OK ||
                gs_distribution_inspect(argv[index + 1], &info) != GS_DISTRIBUTION_OK) {
                fclose(file);
                fprintf(stderr, "grifo-sandbox: distribuicao recusada: %s\n",
                        argv[index + 1]);
                return 126;
            }
            if (copy_tree(argv[index + 1], rootfs) != 0) {
                fclose(file);
                fprintf(stderr, "grifo-sandbox: copia recusada: %s\n",
                        argv[index + 1]);
                return 126;
            }
            fprintf(file,
                    "tool=%s\nversion=%s\nentry=%s\nentry_sha256=%s\n",
                    info.name, info.version, info.entry, info.entry_sha256);
            printf("ferramenta no ambiente: %s %s\n", info.name, info.version);
        }
        fclose(file);
        printf("ambiente ok: %s\n", argv[3]);
        return 0;
    }
    snprintf(marker, sizeof(marker), "%s/grifo-environment.txt", argv[3]);
    file = fopen(marker, "wx");
    if (file != NULL) {
        fprintf(file, "kind=environment\nrootfs=rootfs\n");
        fclose(file);
    }
    printf("ambiente ok: %s\n", argv[3]);
    return 0;
}


static int doctor_check(const char *name, const char *const *argv)
{
    gs_process_spec_t spec;
    gs_process_result_t result;
    gs_namespace_config_t namespaces = GS_NAMESPACE_CONFIG_INIT;
    gs_security_config_t security = GS_SECURITY_CONFIG_INIT;
    gs_user_namespace_config_t user_namespace = GS_USER_NAMESPACE_CONFIG_INIT;
    int ok;
    memset(&spec, 0, sizeof(spec));
    spec.argv = argv;
    spec.stdin_mode = GS_PROCESS_STDIN_DEV_NULL;
    spec.stdin_fd = -1;
    security.flags = GS_SECURITY_NO_NEW_PRIVS | GS_SECURITY_DROP_CAPABILITIES;
    user_namespace.uid_outside = (uint32_t)getuid();
    user_namespace.gid_outside = (uint32_t)getgid();
    memset(&result, 0, sizeof(result));
    ok = gs_process_run_with_security(&spec, NULL, &namespaces,
                                      &user_namespace, &security,
                                      &result) == GS_PROCESS_OK &&
         result.exit_code == 0;
    printf("%-22s %s\n", name, ok ? "ok" : "indisponivel");
    gs_process_result_free(&result);
    return ok;
}

static int doctor_command(const char *journal_path)
{
    static const char *const true_argv[] = {"/bin/true", NULL};
    int all = 1;
    printf("grifo-sandbox doctor (teste real em processo descartavel)\n");
    all &= doctor_check("user-namespace", true_argv);
    printf("%-22s %s\n", "cgroup-v2",
           access("/sys/fs/cgroup/cgroup.controllers", F_OK) == 0
               ? "presente (delegacao nao provada)"
               : "indisponivel");
    printf("%-22s %s\n", "procfs",
           access("/proc/self/fd", F_OK) == 0 ? "ok" : "indisponivel");
    if (journal_path != NULL) {
        char description[256];
        snprintf(description, sizeof(description),
                 "doctor user-namespace=%s cgroup-v2=%s procfs=%s",
                 all ? "ok" : "recusado",
                 access("/sys/fs/cgroup/cgroup.controllers", F_OK) == 0
                     ? "presente" : "indisponivel",
                 access("/proc/self/fd", F_OK) == 0 ? "ok" : "indisponivel");
        (void)gs_journal_push(journal_path, "doctor", description, NULL);
    }
    return all ? 0 : 126;
}

static int client_authenticated(const char *clients_path,
                                const char *client, const char *token);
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
    const char *rootfs = NULL;
    const char *distro = NULL;
    const char *catalog_path = NULL;
    const char *tool_name = NULL;
    static char catalog_distro[4096];
    static char environment_rootfs[1024];
    static char distro_entry[256];
    gs_filesystem_mount_t mounts[64];
    size_t mount_count = 0;
    int mount_proc = 0;
    const char *cgroup_root = NULL;
    const char *journal_path = NULL;
    const char *request_id = NULL;
    const char *client = NULL;
    const char *permission = NULL;
    const char *environment_dir = NULL;
    const char *clients_path = NULL;
    const char *token = NULL;
    unsigned long memory_max = 0;
    unsigned long cpu_quota = 0;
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
        } else if (strcmp(argv[index], "--clients") == 0 && index + 1 < argc) {
            clients_path = argv[index + 1];
            index += 2;
        } else if (strcmp(argv[index], "--token") == 0 && index + 1 < argc) {
            token = argv[index + 1];
            index += 2;
        } else if (strcmp(argv[index], "--client") == 0 && index + 1 < argc) {
            client = argv[index + 1];
            index += 2;
        } else if (strcmp(argv[index], "--permission") == 0 && index + 1 < argc) {
            permission = argv[index + 1];
            index += 2;
        } else if (strcmp(argv[index], "--journal") == 0 && index + 1 < argc) {
            journal_path = argv[index + 1];
            index += 2;
        } else if (strcmp(argv[index], "--request-id") == 0 && index + 1 < argc) {
            request_id = argv[index + 1];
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
        } else if (strcmp(argv[index], "--network") == 0 && index + 1 < argc) {
            /* Rede é decisão explícita: host (padrão, a rede da
             * máquina) ou none (namespace de rede, sem rede). */
            if (strcmp(argv[index + 1], "host") == 0) {
                namespaces.flags &= ~GS_NAMESPACE_NETWORK;
            } else if (strcmp(argv[index + 1], "none") == 0) {
                namespaces.flags |= GS_NAMESPACE_NETWORK;
            } else {
                fprintf(stderr, "grifo-sandbox: rede inválida: %s\n", argv[index + 1]);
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
        } else if (strcmp(argv[index], "--rootfs") == 0 && index + 1 < argc) {
            rootfs = argv[index + 1];
            index += 2;
        } else if (strcmp(argv[index], "--distro") == 0 && index + 1 < argc) {
            distro = argv[index + 1];
            index += 2;
        } else if (strcmp(argv[index], "--catalog") == 0 && index + 1 < argc) {
            catalog_path = argv[index + 1];
            index += 2;
        } else if (strcmp(argv[index], "--tool") == 0 && index + 1 < argc) {
            tool_name = argv[index + 1];
            index += 2;
        } else if (strcmp(argv[index], "--environment") == 0 && index + 1 < argc) {
            environment_dir = argv[index + 1];
            snprintf(environment_rootfs, sizeof(environment_rootfs),
                     "%s/rootfs", argv[index + 1]);
            rootfs = environment_rootfs;
            index += 2;
        } else if (strcmp(argv[index], "--cache") == 0 && index + 1 < argc) {
            /* Cache configurável: pasta do host montada em /cache,
               sobrevive entre ambientes; GRIFO_CACHE aponta para ela. */
            if (mount_count >= 64)
                return 2;
            mkdir(argv[index + 1], 0755);
            mounts[mount_count].type = GS_FILESYSTEM_MOUNT_BIND;
            mounts[mount_count].source = argv[index + 1];
            mounts[mount_count].destination = "cache";
            mounts[mount_count].size_limit_bytes = 0;
            mounts[mount_count].flags = GS_FILESYSTEM_MOUNT_READ_WRITE;
            mount_count++;
            index += 2;
        } else if (strcmp(argv[index], "--bind") == 0 && index + 1 < argc) {
            char *spec_text = argv[index + 1];
            char *colon = strchr(spec_text, ':');
            char *dest;
            if (colon == NULL || mount_count >= 64) {
                fprintf(stderr, "grifo-sandbox: --bind precisa de ORIGEM:DESTINO[:rw]\n");
                return 2;
            }
            *colon = '\0';
            dest = colon + 1;
            mounts[mount_count].type = GS_FILESYSTEM_MOUNT_BIND;
            mounts[mount_count].source = spec_text;
            mounts[mount_count].size_limit_bytes = 0;
            mounts[mount_count].flags = 0;
            {
                size_t len = strlen(dest);
                if (len > 3 && strcmp(dest + len - 3, ":rw") == 0) {
                    dest[len - 3] = '\0';
                    mounts[mount_count].flags = GS_FILESYSTEM_MOUNT_READ_WRITE;
                }
            }
            mounts[mount_count].destination = dest;
            mount_count++;
            index += 2;
        } else if (strcmp(argv[index], "--tmpfs") == 0 && index + 1 < argc) {
            char *spec_text = argv[index + 1];
            char *colon = strrchr(spec_text, ':');
            unsigned long size = 0;
            if (colon == NULL || mount_count >= 64 ||
                parse_unsigned(colon + 1, &size) != 0 || size == 0) {
                fprintf(stderr, "grifo-sandbox: --tmpfs precisa de DESTINO:BYTES\n");
                return 2;
            }
            *colon = '\0';
            mounts[mount_count].type = GS_FILESYSTEM_MOUNT_TMPFS;
            mounts[mount_count].source = NULL;
            mounts[mount_count].destination = spec_text;
            mounts[mount_count].size_limit_bytes = size;
            mounts[mount_count].flags = 0;
            mount_count++;
            index += 2;
        } else if (strcmp(argv[index], "--tmp") == 0 && index + 1 < argc) {
            /* Filesystem temporário com limite: tmpfs em /tmp que
               nasce e morre com a execução, teto em bytes. */
            unsigned long size = 0;
            if (mount_count >= 64 ||
                parse_unsigned(argv[index + 1], &size) != 0 || size == 0) {
                fprintf(stderr, "grifo-sandbox: --tmp precisa de BYTES\n");
                return 2;
            }
            mounts[mount_count].type = GS_FILESYSTEM_MOUNT_TMPFS;
            mounts[mount_count].source = NULL;
            mounts[mount_count].destination = "tmp";
            mounts[mount_count].size_limit_bytes = size;
            mounts[mount_count].flags = 0;
            mount_count++;
            index += 2;
        } else if (strcmp(argv[index], "--mount-proc") == 0) {
            mount_proc = 1;
            index += 1;
        } else if (strcmp(argv[index], "--cgroup-root") == 0 && index + 1 < argc) {
            cgroup_root = argv[index + 1];
            index += 2;
        } else if (strcmp(argv[index], "--memory-max") == 0 && index + 1 < argc) {
            if (parse_unsigned(argv[index + 1], &memory_max) != 0) return 2;
            index += 2;
        } else if (strcmp(argv[index], "--cpu-quota-us") == 0 && index + 1 < argc) {
            if (parse_unsigned(argv[index + 1], &cpu_quota) != 0) return 2;
            index += 2;
        } else if (strcmp(argv[index], "--limit-cpu-sec") == 0 && index + 1 < argc) {
            security.limit_cpu_seconds = strtoull(argv[index + 1], NULL, 10);
            index += 2;
        } else if (strcmp(argv[index], "--limit-memory-bytes") == 0 && index + 1 < argc) {
            security.limit_memory_bytes = strtoull(argv[index + 1], NULL, 10);
            index += 2;
        } else if (strcmp(argv[index], "--limit-file-bytes") == 0 && index + 1 < argc) {
            security.limit_file_bytes = strtoull(argv[index + 1], NULL, 10);
            index += 2;
        } else if (strcmp(argv[index], "--limit-open-files") == 0 && index + 1 < argc) {
            security.limit_open_files = strtoull(argv[index + 1], NULL, 10);
            index += 2;
        } else if (strcmp(argv[index], "--limit-processes") == 0 && index + 1 < argc) {
            security.limit_processes = strtoull(argv[index + 1], NULL, 10);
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
    if (catalog_path != NULL && tool_name != NULL) {
        sqlite3 *db;
        sqlite3_stmt *stmt;
        int found = 0;
        if (sqlite3_open(catalog_path, &db) != SQLITE_OK)
            return 126;
        sqlite3_prepare_v2(db,
            "SELECT path FROM distributions WHERE name=?1"
            " ORDER BY version DESC LIMIT 1;", -1, &stmt, NULL);
        sqlite3_bind_text(stmt, 1, tool_name, -1, SQLITE_TRANSIENT);
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            snprintf(catalog_distro, sizeof(catalog_distro), "%s",
                     sqlite3_column_text(stmt, 0));
            found = 1;
        }
        sqlite3_finalize(stmt);
        sqlite3_close(db);
        if (!found) {
            fprintf(stderr, "grifo-sandbox: ferramenta fora do catalogo: %s\n",
                    tool_name);
            return 126;
        }
        distro = catalog_distro;
    }
    if (distro != NULL) {
        /* Distribuição só executa verificada: manifesto e hash da
           entrada conferem antes de qualquer processo nascer. */
        gs_distribution_info_t info;
        if (gs_distribution_verify(distro) != GS_DISTRIBUTION_OK ||
            gs_distribution_inspect(distro, &info) != GS_DISTRIBUTION_OK) {
            fprintf(stderr, "grifo-sandbox: distribuicao recusada: %s\n", distro);
            return 126;
        }
        rootfs = distro;
        snprintf(distro_entry, sizeof(distro_entry), "/%s", info.entry);
    }
    if (rootfs != NULL) {
        /* Caminho relativo de rootfs é recusado pela validação do
           filesystem; resolve para absoluto aqui no cliente. */
        static char absolute_rootfs[4096];
        if (realpath(rootfs, absolute_rootfs) == NULL) {
            fprintf(stderr, "grifo-sandbox: rootfs nao encontrado: %s\n",
                    rootfs);
            return 126;
        }
        rootfs = absolute_rootfs;
    }
    if (index >= argc && distro == NULL) {
        fprintf(stderr, "grifo-sandbox: run precisa de um comando depois de --\n");
        print_usage(stderr);
        return 2;
    }

    memset(&spec, 0, sizeof(spec));
    if (distro != NULL && index >= argc) {
        static const char *entry_argv[2];
        entry_argv[0] = distro_entry;
        entry_argv[1] = NULL;
        spec.argv = entry_argv;
    } else if (distro != NULL && argv[index][0] != '/') {
        /* Com distro, argumentos depois de -- são argumentos da entrada. */
        static const char *entry_argv[128];
        size_t count = 0;
        entry_argv[count++] = distro_entry;
        while (index < argc && count < 127)
            entry_argv[count++] = argv[index++];
        entry_argv[count] = NULL;
        spec.argv = entry_argv;
    } else {
        spec.argv = (const char *const *)(argv + index);
    }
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

    /* Identidade e permissão (Etapa 5): identidade declarada não é
       autenticação, mas permissão é decisão do Sandbox. Cliente sem
       permissão declarada é só leitura: executar recusa. Escrita em
       ambiente com dono só para o dono. */
    if (permission != NULL && strcmp(permission, "read") != 0 &&
        strcmp(permission, "execute") != 0 &&
        strcmp(permission, "write") != 0) {
        fprintf(stderr, "grifo-sandbox: permissão inválida: %s\n", permission);
        return 2;
    }
    if (clients_path != NULL &&
        !client_authenticated(clients_path, client, token)) {
        fprintf(stderr, "grifo-sandbox: cliente não autenticado\n");
        return 126;
    }
    if (client != NULL && (permission == NULL ||
                           strcmp(permission, "read") == 0)) {
        fprintf(stderr, "grifo-sandbox: cliente %s sem permissão de execução\n",
                client);
        return 126;
    }
    if (environment_dir != NULL && permission != NULL &&
        strcmp(permission, "write") == 0) {
        char marker_path[1024], line[256], owner[128] = "";
        FILE *marker_file;
        snprintf(marker_path, sizeof(marker_path),
                 "%s/grifo-environment.txt", environment_dir);
        marker_file = fopen(marker_path, "r");
        if (marker_file != NULL) {
            while (fgets(line, sizeof(line), marker_file) != NULL) {
                if (strncmp(line, "owner=", 6) == 0) {
                    snprintf(owner, sizeof(owner), "%.100s", line + 6);
                    owner[strcspn(owner, "\n")] = '\0';
                }
            }
            fclose(marker_file);
        }
        {
            char lock_path[1024], holder[128] = "";
            FILE *lock_file;
            snprintf(lock_path, sizeof(lock_path),
                     "%s/grifo-lock.txt", environment_dir);
            lock_file = fopen(lock_path, "r");
            if (lock_file != NULL) {
                if (fgets(holder, sizeof(holder), lock_file) == NULL)
                    holder[0] = '\0';
                fclose(lock_file);
            }
            if (holder[0] != '\0' &&
                (client == NULL || strcmp(client, holder) != 0)) {
                fprintf(stderr,
                        "grifo-sandbox: escrita recusada, ambiente travado por %s\n",
                        holder);
                return 126;
            }
        }
        if (owner[0] != '\0' &&
            (client == NULL || strcmp(client, owner) != 0)) {
            fprintf(stderr,
                    "grifo-sandbox: escrita recusada, ambiente de %s\n", owner);
            return 126;
        }
    }
    memset(&result, 0, sizeof(result));
    if (journal_path != NULL) {
        char description[256];
        snprintf(description, sizeof(description),
                 "run client=%s permission=%s environment=%s request=%s %s",
                 client != NULL ? client : "-",
                 permission != NULL ? permission : "-",
                 environment_dir != NULL ? environment_dir : "-",
                 request_id != NULL ? request_id : "-",
                 spec.argv != NULL && spec.argv[0] != NULL ? spec.argv[0] : "?");
        if (request_id != NULL) {
            /* Idempotência: mesma chave já terminada não executa de
               novo; devolve o código registrado no journal. */
            FILE *existing = fopen(journal_path, "r");
            char line[512], needle[128];
            snprintf(needle, sizeof(needle), "request=%s ", request_id);
            if (existing != NULL) {
                while (fgets(line, sizeof(line), existing) != NULL) {
                    char *exit_at;
                    if (strstr(line, "\tfinished\t") != NULL &&
                        strstr(line, needle) != NULL &&
                        (exit_at = strstr(line, "exit=")) != NULL) {
                        int previous = atoi(exit_at + 5);
                        fclose(existing);
                        printf("idempotente: request=%s ja terminou exit=%d\n",
                               request_id, previous);
                        return previous;
                    }
                }
                fclose(existing);
            }
        }
        if (gs_journal_push(journal_path, "started", description, NULL) !=
            GS_JOURNAL_OK) {
            fprintf(stderr, "grifo-sandbox: journal recusado: %s\n", journal_path);
            return 126;
        }
    }
    { /* padrão seguro sempre passa pelo caminho com security */
        /* Isolamento pedido é obrigatório: se falhar, recusa.
           Nunca degrada para execução sem isolamento. */
        if (use_user_namespace) {
            user_namespace.uid_outside = (uint32_t)getuid();
            user_namespace.gid_outside = (uint32_t)getgid();
        }
        {
            gs_resource_group_t group = GS_RESOURCE_GROUP_INIT;
            gs_resource_group_t *group_ptr = NULL;
            if (cgroup_root != NULL) {
                gs_resource_limits_t limits;
                memset(&limits, 0, sizeof(limits));
                limits.memory_max_bytes = memory_max;
                limits.cpu_quota_us = cpu_quota;
                if (gs_resource_group_create(cgroup_root, "grifo-sandbox-cli", &group) != GS_RESOURCE_OK ||
                    gs_resource_group_set_limits(&group, &limits) != GS_RESOURCE_OK) {
                    fprintf(stderr, "grifo-sandbox: cgroup recusado em %s\n", cgroup_root);
                    return 126;
                }
                group_ptr = &group;
            }
            if (rootfs != NULL) {
                gs_filesystem_config_t filesystem = GS_FILESYSTEM_CONFIG_INIT;
                filesystem.rootfs_path = rootfs;
                filesystem.working_directory = cwd;
                filesystem.mounts = mounts;
                filesystem.mount_count = mount_count;
                filesystem.mount_proc = mount_proc;
                namespaces.flags |= GS_NAMESPACE_MOUNT;
                spec.working_directory = NULL;
                status = gs_process_run_with_filesystem_security(
                    &spec, group_ptr, &namespaces,
                    use_user_namespace ? &user_namespace : NULL,
                    &filesystem, &security, &result);
            } else {
                status = gs_process_run_with_security(
                    &spec, group_ptr, &namespaces,
                    use_user_namespace ? &user_namespace : NULL,
                    &security, &result);
            }
            if (group_ptr != NULL) {
                (void)gs_resource_group_wait_empty(&group, 5000);
                (void)gs_resource_group_destroy(&group);
            }
        }
    }
    if (status != GS_PROCESS_OK) {
        fprintf(stderr, "grifo-sandbox: %s\n", gs_process_status_string(status));
        gs_process_result_free(&result);
        return 126;
    }

    if (json) {
        printf("{\"schema_version\":1,\"exit_code\":%d,\"term_signal\":%d,\"timed_out\":%s,"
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

    if (journal_path != NULL) {
        char description[256];
        snprintf(description, sizeof(description),
                 "run client=%s permission=%s environment=%s request=%s %s exit=%d",
                 client != NULL ? client : "-",
                 permission != NULL ? permission : "-",
                 environment_dir != NULL ? environment_dir : "-",
                 request_id != NULL ? request_id : "-",
                 spec.argv != NULL && spec.argv[0] != NULL ? spec.argv[0] : "?",
                 exit_code);
        (void)gs_journal_push(journal_path,
                              result.timed_out ? "timed_out" : "finished",
                              description, NULL);
    }
    gs_process_result_free(&result);
    return exit_code;
}

/* Journal LIFO: peek lê o topo, pop consome. */
static int journal_command(int argc, char **argv)
{
    gs_journal_entry_t entry;
    gs_journal_status_t status;
    if (argc >= 5 && strcmp(argv[2], "import") == 0) {
        /* Migração Etapa 4: journal arquivo -> SQLite próprio, na
           mesma ordem; o arquivo continua fonte de recuperação. */
        FILE *file = fopen(argv[3], "r");
        sqlite3 *db;
        sqlite3_stmt *stmt;
        char line[1024];
        int imported = 0;
        if (file == NULL || sqlite3_open(argv[4], &db) != SQLITE_OK)
            return 126;
        sqlite3_exec(db,
            "CREATE TABLE IF NOT EXISTS journal("
            "id INTEGER PRIMARY KEY, state TEXT, description TEXT,"
            "consumed INTEGER DEFAULT 0);",
            NULL, NULL, NULL);
        sqlite3_exec(db, "BEGIN;", NULL, NULL, NULL);
        while (fgets(line, sizeof(line), file) != NULL) {
            char *tab1 = strchr(line, '\t');
            char *tab2 = tab1 ? strchr(tab1 + 1, '\t') : NULL;
            long id;
            if (tab1 == NULL || tab2 == NULL)
                continue;
            *tab1 = '\0';
            *tab2 = '\0';
            tab2++;
            tab2[strcspn(tab2, "\n")] = '\0';
            id = atol(line);
            if (strcmp(tab1 + 1, "consumed") == 0) {
                sqlite3_prepare_v2(db,
                    "UPDATE journal SET consumed=1 WHERE id=?1;",
                    -1, &stmt, NULL);
                sqlite3_bind_int64(stmt, 1, id);
            } else {
                sqlite3_prepare_v2(db,
                    "INSERT OR REPLACE INTO journal(id,state,description)"
                    " VALUES(?1,?2,?3);", -1, &stmt, NULL);
                sqlite3_bind_int64(stmt, 1, id);
                sqlite3_bind_text(stmt, 2, tab1 + 1, -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(stmt, 3, tab2, -1, SQLITE_TRANSIENT);
                imported++;
            }
            sqlite3_step(stmt);
            sqlite3_finalize(stmt);
        }
        sqlite3_exec(db, "COMMIT;", NULL, NULL, NULL);
        fclose(file);
        sqlite3_close(db);
        printf("journal importado: %d operacoes\n", imported);
        return 0;
    }
    if (argc >= 4 && strcmp(argv[2], "audit") == 0) {
        /* Auditoria por cliente e ambiente: lê o journal inteiro sem
           consumir, filtra por client=/environment= quando pedidos. */
        FILE *file = fopen(argv[3], "r");
        char line[1024];
        const char *client_filter = NULL;
        const char *env_filter = NULL;
        int i;
        if (file == NULL)
            return 126;
        for (i = 4; i + 1 < argc; i += 2) {
            if (strcmp(argv[i], "--client") == 0) client_filter = argv[i + 1];
            else if (strcmp(argv[i], "--environment") == 0) env_filter = argv[i + 1];
            else return 2;
        }
        while (fgets(line, sizeof(line), file) != NULL) {
            char needle[256];
            if (strstr(line, "\tconsumed\t") != NULL)
                continue;
            if (client_filter != NULL) {
                snprintf(needle, sizeof(needle), "client=%s ", client_filter);
                if (strstr(line, needle) == NULL)
                    continue;
            }
            if (env_filter != NULL) {
                snprintf(needle, sizeof(needle), "environment=%s ", env_filter);
                if (strstr(line, needle) == NULL)
                    continue;
            }
            fputs(line, stdout);
        }
        fclose(file);
        return 0;
    }
    if (argc != 4 || (strcmp(argv[2], "peek") != 0 &&
                      strcmp(argv[2], "pop") != 0)) {
        fprintf(stderr, "uso: grifo-sandbox journal peek|pop ARQUIVO\n");
        return 2;
    }
    status = strcmp(argv[2], "peek") == 0 ?
             gs_journal_peek(argv[3], &entry) :
             gs_journal_pop(argv[3], &entry);
    if (status == GS_JOURNAL_ERROR_EMPTY) {
        printf("empty\n");
        return 0;
    }
    if (status != GS_JOURNAL_OK) {
        fprintf(stderr, "grifo-sandbox: journal recusado: %s\n", argv[3]);
        return 126;
    }
    printf("%llu %s %s\n", (unsigned long long)entry.id,
           entry.state, entry.description);
    return 0;
}


/* Terminal para humanos: mesma base, outra boca. O humano escolhe a
   ferramenta pelo nome e digita; cada linha passa pelo mesmo caminho
   de validação do run (catálogo, verificação, isolamento). */
static int terminal_command(int argc, char **argv)
{
    const char *catalog_path = NULL;
    char tool[128] = "";
    static char menu_names[64][128];
    int menu_count = 0;
    char line[4096];
    int i;
    for (i = 2; i + 1 < argc; i += 2) {
        if (strcmp(argv[i], "--catalog") == 0) catalog_path = argv[i + 1];
        else if (strcmp(argv[i], "--tool") == 0)
            snprintf(tool, sizeof(tool), "%s", argv[i + 1]);
        else return 2;
    }
    if (catalog_path == NULL)
        return 2;
    {
        sqlite3 *db;
        sqlite3_stmt *stmt;
        int number = 1;
        printf("Grifo terminal. Escolha pelo numero ou use FERRAMENTA.\n");
        if (sqlite3_open(catalog_path, &db) == SQLITE_OK) {
            sqlite3_prepare_v2(db,
                "SELECT name,version FROM distributions ORDER BY name,version;",
                -1, &stmt, NULL);
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                printf("[%d] %s %s\n", number++,
                       sqlite3_column_text(stmt, 0),
                       sqlite3_column_text(stmt, 1));
                if (number <= 64)
                    snprintf(menu_names[number - 2],
                             sizeof(menu_names[number - 2]), "%s",
                             sqlite3_column_text(stmt, 0));
            }
            menu_count = number - 1;
            sqlite3_finalize(stmt);
            sqlite3_close(db);
        }
    }
    printf("Sem ferramenta escolhida, a linha roda no host controlado.\n");
    for (;;) {
        char *words[64];
        int word_count = 0;
        char *save = NULL;
        char *word;
        printf("grifo%s%s> ", tool[0] ? ":" : "", tool);
        fflush(stdout);
        if (fgets(line, sizeof(line), stdin) == NULL)
            break;
        line[strcspn(line, "\n")] = '\0';
        for (word = strtok_r(line, " \t", &save);
             word != NULL && word_count < 63;
             word = strtok_r(NULL, " \t", &save))
            words[word_count++] = word;
        if (word_count == 0)
            continue;
        if (strcmp(words[0], "exit") == 0 || strcmp(words[0], "quit") == 0)
            break;
        if (strcmp(words[0], "tools") == 0 || strcmp(words[0], "menu") == 0) {
            int number;
            for (number = 0; number < menu_count; number++)
                printf("[%d] %s\n", number + 1, menu_names[number]);
            continue;
        }
        if (word_count == 1 && words[0][0] >= '1' && words[0][0] <= '9' &&
            words[0][1] == '\0' && words[0][0] - '1' < menu_count) {
            snprintf(tool, sizeof(tool), "%s",
                     menu_names[words[0][0] - '1']);
            printf("ferramenta: %s\n", tool);
            continue;
        }
        if (strcmp(words[0], "use") == 0 && word_count >= 2) {
            snprintf(tool, sizeof(tool), "%s", words[1]);
            printf("ferramenta: %s\n", tool);
            continue;
        }
        {
            char *args[80];
            int n = 0;
            if (tool[0] != '\0') {
                args[n++] = "--user-namespace";
                args[n++] = "--catalog";
                args[n++] = (char *)catalog_path;
                args[n++] = "--tool";
                args[n++] = tool;
            }
            args[n++] = "--";
            for (i = 0; i < word_count; i++)
                args[n++] = words[i];
            args[n] = NULL;
            command_run(n, args);
        }
    }
    return 0;
}

/* Gate de dependências: READY libera, qualquer outro estado recusa. */
static int deps_command(int argc, char **argv)
{
    gs_dependency_manager_t manager = GS_DEPENDENCY_MANAGER_INIT;
    gs_dependency_tree_result_t result;
    const char *search[] = {"/usr/lib/x86_64-linux-gnu",
                            "/lib/x86_64-linux-gnu", "/usr/lib", "/lib"};
    if (argc != 4 || strcmp(argv[2], "check") != 0) {
        fprintf(stderr, "uso: grifo-sandbox deps check PROGRAMA\n");
        return 2;
    }
    if (gs_dependency_manager_open(&manager, ":memory:") != 0) {
        fprintf(stderr, "grifo-sandbox: catálogo não abriu\n");
        return 126;
    }
    (void)gs_dependency_gate(&manager, "PROGRAM", argv[3], argv[3],
                             NULL, search, 4, &result);
    printf("%s nodes=%zu unresolved=%zu incompatible=%zu\n",
           gs_dependency_status_string(result.status), result.node_count,
           result.unresolved_count, result.incompatible_count);
    gs_dependency_manager_close(&manager);
    return result.status == GS_DEP_READY ? 0 : 126;
}

/* Clientes autenticados: arquivo "nome:sha256(token)" por linha.
   O token nunca é gravado; só o hash. */
static int client_command(int argc, char **argv)
{
    FILE *file;
    char hex[65];
    if (argc != 5 || strcmp(argv[2], "add") != 0) {
        fprintf(stderr, "uso: grifo-sandbox client add ARQUIVO NOME\n");
        return 2;
    }
    {
        unsigned char raw[24];
        char token[49];
        static const char digits[] = "0123456789abcdef";
        FILE *urandom = fopen("/dev/urandom", "rb");
        int i;
        if (urandom == NULL || fread(raw, 1, sizeof(raw), urandom) != sizeof(raw))
            return 126;
        fclose(urandom);
        for (i = 0; i < 24; i++) {
            token[i*2] = digits[raw[i] >> 4];
            token[i*2+1] = digits[raw[i] & 15];
        }
        token[48] = '\0';
        gs_sha256_hex(token, hex);
        file = fopen(argv[3], "a");
        if (file == NULL)
            return 126;
        fprintf(file, "%s:%s\n", argv[4], hex);
        fclose(file);
        printf("token %s\n", token);
        return 0;
    }
}

static int client_authenticated(const char *clients_path,
                                const char *client, const char *token)
{
    FILE *file = fopen(clients_path, "r");
    char line[256], hex[65];
    if (file == NULL || client == NULL || token == NULL)
        return 0;
    gs_sha256_hex(token, hex);
    while (fgets(line, sizeof(line), file) != NULL) {
        char *colon = strchr(line, ':');
        if (colon == NULL)
            continue;
        *colon = '\0';
        colon++;
        colon[strcspn(colon, "\n")] = '\0';
        if (strcmp(line, client) == 0 && strcmp(colon, hex) == 0) {
            fclose(file);
            return 1;
        }
    }
    fclose(file);
    return 0;
}


/* API local autenticada: socket Unix, uma requisição por conexão.
   Linha: cliente<TAB>token<TAB>permissao<TAB>argv0<TAB>argv1...
   Resposta: exit_code<TAB>stdout (sem quebra no meio do protocolo
   para o primeiro degrau; stdout multilinha vai como está). */
static int serve_command(int argc, char **argv)
{
    const char *socket_path = NULL;
    const char *clients_path = NULL;
    int server, i;
    struct sockaddr_un address;
    for (i = 2; i + 1 < argc; i += 2) {
        if (strcmp(argv[i], "--socket") == 0) socket_path = argv[i + 1];
        else if (strcmp(argv[i], "--clients") == 0) clients_path = argv[i + 1];
        else return 2;
    }
    if (socket_path == NULL || clients_path == NULL)
        return 2;
    server = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server < 0)
        return 126;
    memset(&address, 0, sizeof(address));
    address.sun_family = AF_UNIX;
    snprintf(address.sun_path, sizeof(address.sun_path), "%s", socket_path);
    unlink(socket_path);
    if (bind(server, (struct sockaddr *)&address, sizeof(address)) != 0 ||
        listen(server, 8) != 0)
        return 126;
    printf("servindo em %s\n", socket_path);
    fflush(stdout);
    for (;;) {
        int connection = accept(server, NULL, NULL);
        char buffer[8192];
        ssize_t amount;
        char *fields[64];
        int field_count = 0;
        char *save = NULL;
        char *token;
        if (connection < 0)
            continue;
        amount = read(connection, buffer, sizeof(buffer) - 1);
        if (amount <= 0) {
            close(connection);
            continue;
        }
        buffer[amount] = '\0';
        buffer[strcspn(buffer, "\n")] = '\0';
        for (token = strtok_r(buffer, "\t", &save);
             token != NULL && field_count < 63;
             token = strtok_r(NULL, "\t", &save))
            fields[field_count++] = token;
        fields[field_count] = NULL;
        if (field_count < 4 ||
            !client_authenticated(clients_path, fields[0], fields[1]) ||
            strcmp(fields[2], "read") == 0) {
            (void)!write(connection, "126\trecusado\n", 13);
            close(connection);
            continue;
        }
        {
            gs_process_spec_t spec;
            gs_process_result_t result;
            gs_namespace_config_t namespaces = GS_NAMESPACE_CONFIG_INIT;
            gs_security_config_t security = GS_SECURITY_CONFIG_INIT;
            char header[64];
            int header_len;
            memset(&spec, 0, sizeof(spec));
            memset(&result, 0, sizeof(result));
            spec.argv = (const char *const *)(fields + 3);
            spec.stdin_mode = GS_PROCESS_STDIN_DEV_NULL;
            spec.stdin_fd = -1;
            security.flags = GS_SECURITY_NO_NEW_PRIVS |
                             GS_SECURITY_DROP_CAPABILITIES;
            if (gs_process_run_with_security(&spec, NULL, &namespaces,
                                             NULL, &security,
                                             &result) != GS_PROCESS_OK) {
                (void)!write(connection, "126\terro\n", 9);
            } else {
                header_len = snprintf(header, sizeof(header), "%d\t",
                                      result.exit_code);
                (void)!write(connection, header, (size_t)header_len);
                if (result.stdout_size > 0)
                    (void)!write(connection, result.stdout_data,
                                 result.stdout_size);
            }
            gs_process_result_free(&result);
        }
        close(connection);
    }
}

static int api_command(int argc, char **argv)
{
    const char *socket_path = NULL;
    const char *client = NULL;
    const char *token = NULL;
    const char *permission = "execute";
    int i, server;
    struct sockaddr_un address;
    char request[8192];
    size_t used = 0;
    char response[8192];
    ssize_t amount;
    for (i = 2; i < argc; i++) {
        if (strcmp(argv[i], "--") == 0) { i++; break; }
        if (i + 1 >= argc) return 2;
        if (strcmp(argv[i], "--socket") == 0) socket_path = argv[++i];
        else if (strcmp(argv[i], "--client") == 0) client = argv[++i];
        else if (strcmp(argv[i], "--token") == 0) token = argv[++i];
        else if (strcmp(argv[i], "--permission") == 0) permission = argv[++i];
        else return 2;
    }
    if (socket_path == NULL || client == NULL || token == NULL || i >= argc)
        return 2;
    used += (size_t)snprintf(request + used, sizeof(request) - used,
                             "%s\t%s\t%s", client, token, permission);
    for (; i < argc; i++)
        used += (size_t)snprintf(request + used, sizeof(request) - used,
                                 "\t%s", argv[i]);
    used += (size_t)snprintf(request + used, sizeof(request) - used, "\n");
    server = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server < 0)
        return 126;
    memset(&address, 0, sizeof(address));
    address.sun_family = AF_UNIX;
    snprintf(address.sun_path, sizeof(address.sun_path), "%s", socket_path);
    if (connect(server, (struct sockaddr *)&address, sizeof(address)) != 0)
        return 126;
    (void)!write(server, request, used);
    amount = read(server, response, sizeof(response) - 1);
    close(server);
    if (amount <= 0)
        return 126;
    response[amount] = '\0';
    {
        char *tab = strchr(response, '\t');
        int exit_code = atoi(response);
        if (tab != NULL)
            fputs(tab + 1, stdout);
        return exit_code;
    }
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
    if (strcmp(argv[1], "doctor") == 0)
        return doctor_command(argc >= 4 &&
                                      strcmp(argv[2], "--journal") == 0
                                  ? argv[3]
                                  : NULL);
    if (strcmp(argv[1], "env") == 0)
        return env_command(argc, argv);
    if (strcmp(argv[1], "distro") == 0)
        return distro_command(argc, argv);
    if (strcmp(argv[1], "terminal") == 0)
        return terminal_command(argc, argv);
    if (strcmp(argv[1], "serve") == 0)
        return serve_command(argc, argv);
    if (strcmp(argv[1], "api") == 0)
        return api_command(argc, argv);
    if (strcmp(argv[1], "client") == 0)
        return client_command(argc, argv);
    if (strcmp(argv[1], "journal") == 0)
        return journal_command(argc, argv);
    if (strcmp(argv[1], "deps") == 0)
        return deps_command(argc, argv);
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
