#!/bin/sh
# Testes negativos do Dependency Manager: tudo que não é READY
# bloqueia com 126. UNKNOWN/MISSING/INCOMPATIBLE nunca executam.
set -u
BIN=${1:-./build/grifo-sandbox}
fail=0
check_blocked() {
    desc=$1; shift
    "$BIN" deps check "$@" >/dev/null 2>&1
    code=$?
    if [ "$code" -eq 126 ]; then
        echo "PASS bloqueia: $desc"
    else
        echo "FAIL nao bloqueou ($code): $desc"
        fail=1
    fi
}
check_blocked "caminho inexistente" /nao/existe/programa
echo texto > /tmp/grifo-nao-elf
check_blocked "arquivo que nao e ELF" /tmp/grifo-nao-elf
check_blocked "diretorio" /tmp
if "$BIN" deps check /bin/true >/dev/null 2>&1; then
    echo "PASS libera: /bin/true READY"
else
    echo "FAIL /bin/true deveria ser READY"
    fail=1
fi
exit $fail
