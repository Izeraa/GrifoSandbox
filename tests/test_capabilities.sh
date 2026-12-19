#!/bin/sh
# Dentro do sandbox com perfil shell: todos os conjuntos de
# capabilities zerados, inclusive o bounding set.
set -eu
BIN=${GRIFO_SANDBOX_BIN:-./build/grifo-sandbox}
out=$("$BIN" run --user-namespace --security shell -- \
      /bin/sh -c 'grep ^Cap /proc/self/status')
echo "$out"
for set in CapInh CapPrm CapEff CapBnd CapAmb; do
    echo "$out" | grep -q "^$set:[[:space:]]*0000000000000000$" || {
        echo "FALHOU: $set nao zerado" >&2; exit 1; }
done
echo "test_capabilities: ok"
