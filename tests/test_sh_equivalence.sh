#!/bin/sh
# Equivalência de comportamento: chamada direta, .sh e .bin emitem o
# mesmo envelope JSON e o mesmo código de saída para o mesmo comando.
set -eu

direct=$(./build/grifo-sandbox run --json -- /bin/echo equivalencia)
via_sh=$(sh ./scripts/grifo-sandbox.sh run --json -- /bin/echo equivalencia)
via_bin=$(./build/grifo-sandbox.bin run --json -- /bin/echo equivalencia)

[ "$direct" = "$via_sh" ] || { echo "direto != .sh: $direct / $via_sh" >&2; exit 1; }
[ "$direct" = "$via_bin" ] || { echo "direto != .bin: $direct / $via_bin" >&2; exit 1; }

set +e
sh ./scripts/grifo-sandbox.sh run -- /bin/false
code_sh=$?
./build/grifo-sandbox.bin run -- /bin/false
code_bin=$?
set -e
[ "$code_sh" -eq 1 ] && [ "$code_bin" -eq 1 ] || {
    echo "códigos divergem: .sh=$code_sh .bin=$code_bin" >&2; exit 1; }

echo "test_sh_equivalence: ok"
