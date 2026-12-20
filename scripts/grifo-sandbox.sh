#!/bin/sh
# Interface de automação .sh do Grifo Sandbox.
#
# Não duplica lógica do núcleo: localiza o executável oficial
# (grifo-sandbox ou grifo-sandbox.bin) e delega todos os argumentos,
# preservando código de saída e saída estruturada. Um único caminho
# de validação para CLI, .sh e .bin.
#
# Ordem de procura:
#   1. $GRIFO_SANDBOX_BIN, se definido
#   2. grifo-sandbox.bin ao lado deste script ou em ../build
#   3. grifo-sandbox ao lado deste script, em ../build ou no PATH
set -eu

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)

if [ -n "${GRIFO_SANDBOX_BIN:-}" ]; then
    exec "$GRIFO_SANDBOX_BIN" "$@"
fi

for candidate in \
    "$script_dir/grifo-sandbox.bin" \
    "$script_dir/../build/grifo-sandbox.bin" \
    "$script_dir/grifo-sandbox" \
    "$script_dir/../build/grifo-sandbox"
do
    if [ -x "$candidate" ]; then
        exec "$candidate" "$@"
    fi
done

if command -v grifo-sandbox >/dev/null 2>&1; then
    exec grifo-sandbox "$@"
fi

echo "grifo-sandbox.sh: executável oficial não encontrado" >&2
exit 126
