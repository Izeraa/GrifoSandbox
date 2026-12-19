#ifndef GRIFO_SANDBOX_DISTRIBUTION_H
#define GRIFO_SANDBOX_DISTRIBUTION_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Distribution Manager (primeiro degrau): cataloga distribuições de
 * processos locais por manifesto. Cada distribuição é um diretório com
 * um arquivo grifo-distribution.txt (chave=valor) declarando nome,
 * versão, plataforma, arquitetura, tipo e arquivo de entrada, mais o
 * SHA-256 do arquivo de entrada registrado no ato do registro.
 * Verificar recalcula o hash: manifesto sem hash que confere não é
 * distribuição pronta. Nenhum download, nenhuma instalação no host.
 */
#define GS_DISTRIBUTION_MANIFEST_NAME "grifo-distribution.txt"
#define GS_DISTRIBUTION_NAME_MAX 64u
#define GS_DISTRIBUTION_FIELD_MAX 128u

typedef enum gs_distribution_status {
    GS_DISTRIBUTION_OK = 0,
    GS_DISTRIBUTION_ERROR_INVALID_ARGUMENT,
    GS_DISTRIBUTION_ERROR_NOT_FOUND,
    GS_DISTRIBUTION_ERROR_INTEGRITY,
    GS_DISTRIBUTION_ERROR_SYSTEM
} gs_distribution_status_t;

typedef enum gs_distribution_kind {
    GS_DISTRIBUTION_KIND_PROCESS = 1,
    GS_DISTRIBUTION_KIND_DEBIAN = 2
} gs_distribution_kind_t;

typedef struct gs_distribution_info {
    char name[GS_DISTRIBUTION_NAME_MAX];
    char version[GS_DISTRIBUTION_FIELD_MAX];
    char platform[GS_DISTRIBUTION_FIELD_MAX];
    char architecture[GS_DISTRIBUTION_FIELD_MAX];
    char entry[GS_DISTRIBUTION_FIELD_MAX];
    char entry_sha256[65];
    gs_distribution_kind_t kind;
} gs_distribution_info_t;

/* SHA-256 hex de um texto (64 chars + NUL). */
void gs_sha256_hex(const char *text, char hex[65]);

/* Registra: valida os campos, calcula o SHA-256 de directory/entry e
   grava o manifesto dentro do diretório. */
gs_distribution_status_t gs_distribution_register(
    const char *directory, const gs_distribution_info_t *info);

/* Lê o manifesto de um diretório de distribuição. */
gs_distribution_status_t gs_distribution_inspect(
    const char *directory, gs_distribution_info_t *info);

/* Inspeciona e confere o SHA-256 atual do arquivo de entrada. */
gs_distribution_status_t gs_distribution_verify(const char *directory);

/* Lista os nomes das distribuições sob um diretório de catálogo.
   Chama callback para cada subdiretório com manifesto válido. */
typedef void (*gs_distribution_list_callback)(const char *directory,
                                              const gs_distribution_info_t *info,
                                              void *context);
gs_distribution_status_t gs_distribution_list(
    const char *catalog_directory,
    gs_distribution_list_callback callback, void *context);

/* Backup limpo: verifica, copia a árvore e verifica a cópia. */
gs_distribution_status_t gs_distribution_backup(const char *directory,
                                                const char *backup_directory);

/* Restaura a partir de um backup verificado e verifica o destino. */
gs_distribution_status_t gs_distribution_restore(const char *backup_directory,
                                                 const char *directory);

const char *gs_distribution_status_string(gs_distribution_status_t status);

#ifdef __cplusplus
}
#endif
#endif
