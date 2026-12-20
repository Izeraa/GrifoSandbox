#!/bin/sh
# Testes negativos: de dentro do sandbox, o host não é alcançável.
# Cada caso passa quando o acesso FALHA. Se algum acesso funcionar,
# o isolamento quebrou e o teste falha alto.
set -eu

BIN=${GRIFO_SANDBOX_BIN:-./build/grifo-sandbox}
if ! "$BIN" run --user-namespace -- /bin/true >/dev/null 2>&1; then
    echo "SKIP: user namespace indisponivel neste host"
    exit 0
fi
if [ ! -e /lib/x86_64-linux-gnu/libc.so.6 ] || [ ! -e /lib64/ld-linux-x86-64.so.2 ]; then
    echo "SKIP: este teste monta um rootfs x86_64 (glibc em /lib/x86_64-linux-gnu)"
    exit 0
fi
ENV_DIR=$(mktemp -d)
HOST_SECRET="$ENV_DIR/segredo-do-host.txt"
echo "nao-pode-vazar" > "$HOST_SECRET"

"$BIN" env create "$ENV_DIR/ambiente" >/dev/null
mkdir -p "$ENV_DIR/ambiente/rootfs/bin" \
         "$ENV_DIR/ambiente/rootfs/lib/x86_64-linux-gnu" \
         "$ENV_DIR/ambiente/rootfs/lib64"
cp /bin/sh "$ENV_DIR/ambiente/rootfs/bin/"
cp -aL /lib/x86_64-linux-gnu/libc.so.6 \
       /lib/x86_64-linux-gnu/ld-linux-x86-64.so.2 \
       "$ENV_DIR/ambiente/rootfs/lib/x86_64-linux-gnu/"
cp -aL /lib64/ld-linux-x86-64.so.2 "$ENV_DIR/ambiente/rootfs/lib64/"
chmod -R a+rwX "$ENV_DIR/ambiente"

run_inside() {
    "$BIN" run --user-namespace --environment "$ENV_DIR/ambiente" \
        --namespace network,uts -- /bin/sh -c "$1"
}

# 1. Arquivo do host fora do rootfs não existe lá dentro.
if run_inside "read l < $HOST_SECRET" 2>/dev/null; then
    echo "FALHOU: leu arquivo do host" >&2; exit 1
fi
echo "ok: arquivo do host invisivel"

# 2. Subir com .. não escapa da raiz nova.
if run_inside 'read l < /../../../../etc/hostname' 2>/dev/null; then
    # /etc/hostname pode existir dentro se o rootfs tiver; aqui não tem.
    echo "FALHOU: escapou com .." >&2; exit 1
fi
echo "ok: .. nao escapa"

# 3. Segredo de ambiente do pai não vaza.
if GRIFO_SEGREDO=valor "$BIN" run --user-namespace \
       --environment "$ENV_DIR/ambiente" -- /bin/sh -c \
       'test -n "$GRIFO_SEGREDO"' 2>/dev/null; then
    echo "FALHOU: segredo de ambiente vazou" >&2; exit 1
fi
echo "ok: ambiente filtrado"

# 4. Escrever fora não alcança o host: /tmp de dentro não é o do host.
run_inside 'echo dentro > /marca.txt'
if [ -e /marca.txt ]; then
    echo "FALHOU: escreveu na raiz do host" >&2; exit 1
fi
echo "ok: escrita contida"

"$BIN" env remove "$ENV_DIR/ambiente" >/dev/null
rm -rf "$ENV_DIR"
echo "test_negative_isolation: ok"
