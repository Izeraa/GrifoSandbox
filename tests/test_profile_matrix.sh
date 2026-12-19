#!/bin/sh
# Matriz de compatibilidade: perfil x workload. Imprime a tabela e
# falha se um perfil quebrar o workload que ele promete sustentar.
set -eu
BIN=${GRIFO_SANDBOX_BIN:-./build/grifo-sandbox}
fail=0
check() { # perfil nome comando...
    profile=$1; name=$2; shift 2
    if "$BIN" run --security "$profile" -- "$@" >/dev/null 2>&1; then
        result=ok
    else
        result=FALHA
    fi
    printf '%-12s %-18s %s\n' "$profile" "$name" "$result"
    # minimal só promete binário simples; os outros prometem shell.
    if [ "$profile" != minimal ] && [ "$result" = FALHA ]; then
        fail=1
    fi
    if [ "$profile" = minimal ] && [ "$name" = binario-simples ] && \
       [ "$result" = FALHA ]; then
        fail=1
    fi
}
for profile in minimal shell development network; do
    check "$profile" binario-simples /bin/true
    check "$profile" shell /bin/sh -c 'echo x; ls / >/dev/null'
    check "$profile" fork-exec /bin/sh -c '/bin/echo filho >/dev/null'
done
[ "$fail" = 0 ] && echo "test_profile_matrix: ok" || exit 1
