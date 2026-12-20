#define _POSIX_C_SOURCE 200809L
#include "grifo_sandbox/distribution.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/* SHA-256 (FIPS 180-4), implementação própria sem dependência externa. */
typedef struct {
    uint32_t state[8];
    uint64_t length;
    unsigned char block[64];
    size_t block_used;
} sha256_t;

static const uint32_t sha256_k[64] = {
    0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,
    0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
    0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
    0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
    0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,
    0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
    0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,
    0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u
};

#define ROTR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static void sha256_compress(sha256_t *ctx, const unsigned char *block)
{
    uint32_t w[64];
    uint32_t a,b,c,d,e,f,g,h;
    int i;
    for (i = 0; i < 16; i++)
        w[i] = ((uint32_t)block[i*4] << 24) | ((uint32_t)block[i*4+1] << 16) |
               ((uint32_t)block[i*4+2] << 8) | (uint32_t)block[i*4+3];
    for (i = 16; i < 64; i++) {
        uint32_t s0 = ROTR(w[i-15],7) ^ ROTR(w[i-15],18) ^ (w[i-15] >> 3);
        uint32_t s1 = ROTR(w[i-2],17) ^ ROTR(w[i-2],19) ^ (w[i-2] >> 10);
        w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    a=ctx->state[0]; b=ctx->state[1]; c=ctx->state[2]; d=ctx->state[3];
    e=ctx->state[4]; f=ctx->state[5]; g=ctx->state[6]; h=ctx->state[7];
    for (i = 0; i < 64; i++) {
        uint32_t s1 = ROTR(e,6) ^ ROTR(e,11) ^ ROTR(e,25);
        uint32_t ch = (e & f) ^ (~e & g);
        uint32_t t1 = h + s1 + ch + sha256_k[i] + w[i];
        uint32_t s0 = ROTR(a,2) ^ ROTR(a,13) ^ ROTR(a,22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = s0 + maj;
        h=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
    }
    ctx->state[0]+=a; ctx->state[1]+=b; ctx->state[2]+=c; ctx->state[3]+=d;
    ctx->state[4]+=e; ctx->state[5]+=f; ctx->state[6]+=g; ctx->state[7]+=h;
}

static void sha256_init(sha256_t *ctx)
{
    static const uint32_t initial[8] = {
        0x6a09e667u,0xbb67ae85u,0x3c6ef372u,0xa54ff53au,
        0x510e527fu,0x9b05688cu,0x1f83d9abu,0x5be0cd19u
    };
    memcpy(ctx->state, initial, sizeof(initial));
    ctx->length = 0;
    ctx->block_used = 0;
}

static void sha256_update(sha256_t *ctx, const unsigned char *data, size_t size)
{
    ctx->length += size;
    while (size > 0) {
        size_t take = 64 - ctx->block_used;
        if (take > size) take = size;
        memcpy(ctx->block + ctx->block_used, data, take);
        ctx->block_used += take;
        data += take;
        size -= take;
        if (ctx->block_used == 64) {
            sha256_compress(ctx, ctx->block);
            ctx->block_used = 0;
        }
    }
}

static void sha256_final(sha256_t *ctx, unsigned char digest[32])
{
    uint64_t bits = ctx->length * 8u;
    unsigned char pad = 0x80;
    unsigned char zero = 0;
    unsigned char length_bytes[8];
    int i;
    sha256_update(ctx, &pad, 1);
    while (ctx->block_used != 56)
        sha256_update(ctx, &zero, 1);
    for (i = 0; i < 8; i++)
        length_bytes[i] = (unsigned char)(bits >> (56 - i * 8));
    /* length já cresceu com o padding; alimenta sem contar de novo */
    {
        size_t saved_used = ctx->block_used;
        memcpy(ctx->block + saved_used, length_bytes, 8);
        sha256_compress(ctx, ctx->block);
    }
    for (i = 0; i < 8; i++) {
        digest[i*4]   = (unsigned char)(ctx->state[i] >> 24);
        digest[i*4+1] = (unsigned char)(ctx->state[i] >> 16);
        digest[i*4+2] = (unsigned char)(ctx->state[i] >> 8);
        digest[i*4+3] = (unsigned char)(ctx->state[i]);
    }
}

static int sha256_file_hex(const char *path, char hex[65])
{
    static const char digits[] = "0123456789abcdef";
    unsigned char buffer[8192];
    unsigned char digest[32];
    sha256_t ctx;
    FILE *file = fopen(path, "rb");
    size_t read_count;
    int i;
    if (file == NULL) return -1;
    sha256_init(&ctx);
    while ((read_count = fread(buffer, 1, sizeof(buffer), file)) > 0)
        sha256_update(&ctx, buffer, read_count);
    if (ferror(file)) { fclose(file); return -1; }
    fclose(file);
    sha256_final(&ctx, digest);
    for (i = 0; i < 32; i++) {
        hex[i*2] = digits[digest[i] >> 4];
        hex[i*2+1] = digits[digest[i] & 15];
    }
    hex[64] = '\0';
    return 0;
}

void gs_sha256_hex(const char *text, char hex[65])
{
    static const char digits[] = "0123456789abcdef";
    unsigned char digest[32];
    sha256_t ctx;
    int i;
    sha256_init(&ctx);
    sha256_update(&ctx, (const unsigned char *)text, strlen(text));
    sha256_final(&ctx, digest);
    for (i = 0; i < 32; i++) {
        hex[i*2] = digits[digest[i] >> 4];
        hex[i*2+1] = digits[digest[i] & 15];
    }
    hex[64] = '\0';
}

static int valid_field(const char *value, size_t max)
{
    size_t i, length;
    if (value == NULL) return 0;
    length = strlen(value);
    if (length == 0 || length >= max) return 0;
    for (i = 0; i < length; i++) {
        unsigned char c = (unsigned char)value[i];
        if (!(isalnum(c) || c == '.' || c == '-' || c == '_' || c == '+'))
            return 0;
    }
    return 1;
}

static int valid_entry(const char *entry)
{
    size_t i, length;
    if (entry == NULL) return 0;
    length = strlen(entry);
    if (length == 0 || length >= GS_DISTRIBUTION_FIELD_MAX) return 0;
    if (entry[0] == '/' || strstr(entry, "..") != NULL) return 0;
    for (i = 0; i < length; i++) {
        unsigned char c = (unsigned char)entry[i];
        if (!(isalnum(c) || c == '.' || c == '-' || c == '_' || c == '/' || c == '+'))
            return 0;
    }
    return 1;
}

/* entry_sha256 do manifesto: exatamente 64 digitos hexadecimais minusculos
   (o formato que register grava e verify compara). */
static int valid_sha256_hex(const char *value)
{
    size_t i;
    if (value == NULL || strlen(value) != 64) return 0;
    for (i = 0; i < 64; i++) {
        char c = value[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return 0;
    }
    return 1;
}

static int join_path(char *out, size_t out_size, const char *dir, const char *name)
{
    int written = snprintf(out, out_size, "%s/%s", dir, name);
    return written > 0 && (size_t)written < out_size ? 0 : -1;
}

gs_distribution_status_t gs_distribution_register(
    const char *directory, const gs_distribution_info_t *info)
{
    char entry_path[1024];
    char manifest_path[1024];
    char hex[65];
    FILE *manifest;
    struct stat st;
    if (directory == NULL || info == NULL ||
        !valid_field(info->name, GS_DISTRIBUTION_NAME_MAX) ||
        !valid_field(info->version, GS_DISTRIBUTION_FIELD_MAX) ||
        !valid_field(info->platform, GS_DISTRIBUTION_FIELD_MAX) ||
        !valid_field(info->architecture, GS_DISTRIBUTION_FIELD_MAX) ||
        !valid_entry(info->entry) ||
        (info->kind != GS_DISTRIBUTION_KIND_PROCESS &&
         info->kind != GS_DISTRIBUTION_KIND_DEBIAN))
        return GS_DISTRIBUTION_ERROR_INVALID_ARGUMENT;
    if (stat(directory, &st) != 0 || !S_ISDIR(st.st_mode))
        return GS_DISTRIBUTION_ERROR_NOT_FOUND;
    if (join_path(entry_path, sizeof(entry_path), directory, info->entry) != 0 ||
        join_path(manifest_path, sizeof(manifest_path), directory,
                  GS_DISTRIBUTION_MANIFEST_NAME) != 0)
        return GS_DISTRIBUTION_ERROR_INVALID_ARGUMENT;
    if (sha256_file_hex(entry_path, hex) != 0)
        return GS_DISTRIBUTION_ERROR_NOT_FOUND;
    manifest = fopen(manifest_path, "w");
    if (manifest == NULL) return GS_DISTRIBUTION_ERROR_SYSTEM;
    fprintf(manifest,
            "name=%s\nversion=%s\nplatform=%s\narchitecture=%s\n"
            "kind=%s\nentry=%s\nentry_sha256=%s\n",
            info->name, info->version, info->platform, info->architecture,
            info->kind == GS_DISTRIBUTION_KIND_DEBIAN ? "debian" : "process",
            info->entry, hex);
    if (fclose(manifest) != 0) return GS_DISTRIBUTION_ERROR_SYSTEM;
    return GS_DISTRIBUTION_OK;
}

static void copy_field(char *out, size_t out_size, const char *value)
{
    size_t length = strlen(value);
    if (length >= out_size) length = out_size - 1;
    memcpy(out, value, length);
    out[length] = '\0';
}

gs_distribution_status_t gs_distribution_inspect(
    const char *directory, gs_distribution_info_t *info)
{
    char manifest_path[1024];
    char line[512];
    FILE *manifest;
    int seen = 0;
    if (directory == NULL || info == NULL)
        return GS_DISTRIBUTION_ERROR_INVALID_ARGUMENT;
    if (join_path(manifest_path, sizeof(manifest_path), directory,
                  GS_DISTRIBUTION_MANIFEST_NAME) != 0)
        return GS_DISTRIBUTION_ERROR_INVALID_ARGUMENT;
    manifest = fopen(manifest_path, "r");
    if (manifest == NULL) return GS_DISTRIBUTION_ERROR_NOT_FOUND;
    memset(info, 0, sizeof(*info));
    info->kind = GS_DISTRIBUTION_KIND_PROCESS;
    while (fgets(line, sizeof(line), manifest) != NULL) {
        char *equals = strchr(line, '=');
        char *value;
        size_t length;
        if (equals == NULL) continue;
        *equals = '\0';
        value = equals + 1;
        length = strlen(value);
        while (length > 0 && (value[length-1] == '\n' || value[length-1] == '\r'))
            value[--length] = '\0';
        if (strcmp(line, "name") == 0) { copy_field(info->name, sizeof(info->name), value); seen |= 1; }
        else if (strcmp(line, "version") == 0) { copy_field(info->version, sizeof(info->version), value); seen |= 2; }
        else if (strcmp(line, "platform") == 0) { copy_field(info->platform, sizeof(info->platform), value); seen |= 4; }
        else if (strcmp(line, "architecture") == 0) { copy_field(info->architecture, sizeof(info->architecture), value); seen |= 8; }
        else if (strcmp(line, "entry") == 0) { copy_field(info->entry, sizeof(info->entry), value); seen |= 16; }
        else if (strcmp(line, "entry_sha256") == 0) { copy_field(info->entry_sha256, sizeof(info->entry_sha256), value); seen |= 32; }
        else if (strcmp(line, "kind") == 0)
            info->kind = strcmp(value, "debian") == 0
                ? GS_DISTRIBUTION_KIND_DEBIAN : GS_DISTRIBUTION_KIND_PROCESS;
    }
    fclose(manifest);
    if (seen != 63 || !valid_field(info->name, GS_DISTRIBUTION_NAME_MAX) ||
        !valid_entry(info->entry) || !valid_sha256_hex(info->entry_sha256))
        return GS_DISTRIBUTION_ERROR_INTEGRITY;
    return GS_DISTRIBUTION_OK;
}

gs_distribution_status_t gs_distribution_verify(const char *directory)
{
    gs_distribution_info_t info;
    gs_distribution_status_t status = gs_distribution_inspect(directory, &info);
    char entry_path[1024];
    char hex[65];
    if (status != GS_DISTRIBUTION_OK) return status;
    if (join_path(entry_path, sizeof(entry_path), directory, info.entry) != 0)
        return GS_DISTRIBUTION_ERROR_INVALID_ARGUMENT;
    if (sha256_file_hex(entry_path, hex) != 0)
        return GS_DISTRIBUTION_ERROR_NOT_FOUND;
    return strcmp(hex, info.entry_sha256) == 0
        ? GS_DISTRIBUTION_OK : GS_DISTRIBUTION_ERROR_INTEGRITY;
}

gs_distribution_status_t gs_distribution_list(
    const char *catalog_directory,
    gs_distribution_list_callback callback, void *context)
{
    DIR *dir;
    struct dirent *entry;
    if (catalog_directory == NULL || callback == NULL)
        return GS_DISTRIBUTION_ERROR_INVALID_ARGUMENT;
    dir = opendir(catalog_directory);
    if (dir == NULL) return GS_DISTRIBUTION_ERROR_NOT_FOUND;
    while ((entry = readdir(dir)) != NULL) {
        char path[1024];
        gs_distribution_info_t info;
        if (entry->d_name[0] == '.') continue;
        if (join_path(path, sizeof(path), catalog_directory, entry->d_name) != 0)
            continue;
        if (gs_distribution_inspect(path, &info) == GS_DISTRIBUTION_OK)
            callback(path, &info, context);
    }
    closedir(dir);
    return GS_DISTRIBUTION_OK;
}

const char *gs_distribution_status_string(gs_distribution_status_t status)
{
    switch (status) {
    case GS_DISTRIBUTION_OK: return "success";
    case GS_DISTRIBUTION_ERROR_INVALID_ARGUMENT: return "invalid argument";
    case GS_DISTRIBUTION_ERROR_NOT_FOUND: return "not found";
    case GS_DISTRIBUTION_ERROR_INTEGRITY: return "integrity check failed";
    case GS_DISTRIBUTION_ERROR_SYSTEM: return "system call failed";
    default: return "unknown distribution status";
    }
}

/* Backup/restauração: cópia recursiva da árvore, sempre com
   verificação de integridade antes e depois. Symlinks são recusados:
   backup que segue link para fora da distribuição não é backup. */
static int copy_file(const char *source, const char *target, mode_t mode)
{
    unsigned char buffer[8192];
    FILE *in = fopen(source, "rb");
    FILE *out;
    size_t count;
    if (in == NULL) return -1;
    out = fopen(target, "wb");
    if (out == NULL) { fclose(in); return -1; }
    while ((count = fread(buffer, 1, sizeof(buffer), in)) > 0) {
        if (fwrite(buffer, 1, count, out) != count) {
            fclose(in); fclose(out); return -1;
        }
    }
    if (ferror(in)) {
        /* antes, este caminho vazava o descritor de "out" */
        fclose(in); fclose(out); return -1;
    }
    fclose(in);
    if (fclose(out) != 0) return -1;
    (void)chmod(target, mode & 0777);
    return 0;
}

/* Resolve "path" ou, se ele ainda nao existe, o diretorio pai dele. */
static int resolve_path_or_parent(const char *path, char *out)
{
    char copy[PATH_MAX];
    size_t length = strlen(path);
    char *slash;
    if (realpath(path, out) != NULL) return 0;
    if (length == 0 || length >= sizeof(copy)) return -1;
    memcpy(copy, path, length + 1);
    while (length > 1 && copy[length - 1] == '/') copy[--length] = '\0';
    slash = strrchr(copy, '/');
    if (slash == NULL) return realpath(".", out) != NULL ? 0 : -1;
    if (slash == copy) copy[1] = '\0'; else *slash = '\0';
    return realpath(copy, out) != NULL ? 0 : -1;
}

/* 1 se target e a propria origem ou esta dentro dela. Copiar uma arvore
   para dentro de si mesma cria uma recursao (copy_tree enxerga o diretorio
   recem-criado) e lixo ate estourar o limite de caminho. */
static int target_inside_source(const char *source, const char *target)
{
    char real_source[PATH_MAX], real_target[PATH_MAX];
    size_t length;
    if (realpath(source, real_source) == NULL ||
        resolve_path_or_parent(target, real_target) != 0)
        return 0; /* nao resolveu: copy_tree falha sozinha */
    length = strlen(real_source);
    return strncmp(real_target, real_source, length) == 0 &&
           (real_target[length] == '\0' || real_target[length] == '/' ||
            length == 1 /* origem e "/" */);
}

static int copy_tree(const char *source, const char *target)
{
    DIR *dir;
    struct dirent *entry;
    struct stat st;
    if (stat(source, &st) != 0 || !S_ISDIR(st.st_mode)) return -1;
    if (mkdir(target, 0755) != 0 && errno != EEXIST) return -1;
    dir = opendir(source);
    if (dir == NULL) return -1;
    while ((entry = readdir(dir)) != NULL) {
        char source_path[1024];
        char target_path[1024];
        struct stat item;
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;
        if (join_path(source_path, sizeof(source_path), source, entry->d_name) != 0 ||
            join_path(target_path, sizeof(target_path), target, entry->d_name) != 0 ||
            lstat(source_path, &item) != 0) {
            closedir(dir);
            return -1;
        }
        if (S_ISLNK(item.st_mode)) { closedir(dir); return -1; }
        if (S_ISDIR(item.st_mode)) {
            if (copy_tree(source_path, target_path) != 0) {
                closedir(dir);
                return -1;
            }
        } else if (S_ISREG(item.st_mode)) {
            if (copy_file(source_path, target_path, item.st_mode) != 0) {
                closedir(dir);
                return -1;
            }
        } else {
            closedir(dir);
            return -1;
        }
    }
    closedir(dir);
    return 0;
}

gs_distribution_status_t gs_distribution_backup(const char *directory,
                                                const char *backup_directory)
{
    gs_distribution_status_t status;
    if (directory == NULL || backup_directory == NULL ||
        strcmp(directory, backup_directory) == 0)
        return GS_DISTRIBUTION_ERROR_INVALID_ARGUMENT;
    status = gs_distribution_verify(directory);
    if (status != GS_DISTRIBUTION_OK) return status;
    if (target_inside_source(directory, backup_directory))
        return GS_DISTRIBUTION_ERROR_INVALID_ARGUMENT;
    if (copy_tree(directory, backup_directory) != 0)
        return GS_DISTRIBUTION_ERROR_SYSTEM;
    return gs_distribution_verify(backup_directory);
}

gs_distribution_status_t gs_distribution_restore(const char *backup_directory,
                                                 const char *directory)
{
    gs_distribution_status_t status;
    if (backup_directory == NULL || directory == NULL ||
        strcmp(backup_directory, directory) == 0)
        return GS_DISTRIBUTION_ERROR_INVALID_ARGUMENT;
    status = gs_distribution_verify(backup_directory);
    if (status != GS_DISTRIBUTION_OK) return status;
    if (target_inside_source(backup_directory, directory))
        return GS_DISTRIBUTION_ERROR_INVALID_ARGUMENT;
    if (copy_tree(backup_directory, directory) != 0)
        return GS_DISTRIBUTION_ERROR_SYSTEM;
    return gs_distribution_verify(directory);
}
