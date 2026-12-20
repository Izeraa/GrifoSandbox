#!/bin/sh
# Testa cada falsa distro construída em build/distros: verifica o
# manifesto/hash e executa a entrada dentro da caixa. SKIP nunca é
# PASS: distro ausente é relatada como SKIP, não como sucesso.
set -u
BIN=${1:-./build/grifo-sandbox}
fail=0
if [ ! -d build/distros ]; then
    echo "SKIP nenhuma falsa distro construida (rode as receitas scripts/build-*-distro.sh)"
    exit 0
fi
if ! "$BIN" run --user-namespace -- /bin/true >/dev/null 2>&1; then
    echo "SKIP user namespace indisponivel neste host"
    exit 0
fi
for distro in build/distros/*/; do
    [ -d "$distro" ] || continue
    name=$(basename "$distro")
    if ! "$BIN" distro verify "$distro" >/dev/null 2>&1; then
        echo "FAIL $name: integridade recusada"
        fail=1
        continue
    fi
    case "$name" in
        sqlite) out=$("$BIN" run --user-namespace --distro "$distro" -- "SELECT 40+2" 2>/dev/null) ;;
        python) out=$("$BIN" run --user-namespace --distro "$distro" -- -c "print(40+2)" 2>/dev/null) ;;
        gcc) out=$("$BIN" run --user-namespace --distro "$distro" -- --version 2>/dev/null | head -1) ;;
        rust) out=$("$BIN" run --user-namespace --distro "$distro" -- --version 2>/dev/null) ;;
        debian) out=$("$BIN" run --user-namespace --distro "$distro" -- -c "echo debian-ok" 2>/dev/null) ;;
        *) out=$("$BIN" run --user-namespace --distro "$distro" -- --version 2>/dev/null | head -1) ;;
    esac
    if [ -n "$out" ]; then
        echo "PASS $name: $out"
    else
        echo "FAIL $name: entrada nao respondeu"
        fail=1
    fi
done
exit $fail
