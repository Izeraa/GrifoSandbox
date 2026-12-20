#!/bin/sh
# Testes de contrato: cliente externo não contorna validação.
# Cada caso passa quando o pedido inválido é RECUSADO.
set -eu
BIN=${GRIFO_SANDBOX_BIN:-./build/grifo-sandbox}
refuse() { # nome comando...
    name=$1; shift
    if "$@" >/dev/null 2>&1; then
        echo "FALHOU: $name foi aceito" >&2; exit 1
    fi
    echo "ok: $name recusado"
}
# Perfil desconhecido não vira execução sem segurança.
refuse perfil-desconhecido "$BIN" run --security nao-existe -- /bin/true
# Seccomp sem no_new_privs é configuração inválida.
refuse seccomp-sem-nnp "$BIN" run --security seccomp-denylist -- /bin/true
# Denylist e allowlist juntas conflitam.
refuse seccomp-conflitante "$BIN" run \
    --security no-new-privs,seccomp-denylist,seccomp-allowlist -- /bin/true
# Namespace desconhecido não é ignorado.
refuse namespace-desconhecido "$BIN" run --namespace nao-existe -- /bin/true
# Opção desconhecida não é ignorada.
refuse opcao-desconhecida "$BIN" run --nao-existe -- /bin/true
# Ambiente sem marcador não é removido.
TMP=$(mktemp -d)
refuse remover-sem-marcador "$BIN" env remove "$TMP"
[ -d "$TMP" ] || { echo "FALHOU: diretorio removido" >&2; exit 1; }
rm -rf "$TMP"
# Distribuição adulterada não executa.
TMP=$(mktemp -d)
mkdir -p "$TMP/distro/bin"
cp /bin/true "$TMP/distro/bin/true"
"$BIN" distro register "$TMP/distro" teste 1.0 bin/true >/dev/null
printf 'x' >> "$TMP/distro/bin/true"
refuse distro-adulterada "$BIN" run --user-namespace \
    --distro "$TMP/distro" --
rm -rf "$TMP"
echo "test_contract: ok"
