#!/bin/sh
# Regressoes do CLI: validacao de limites, vazamento de ambiente em PID
# namespace, zip (round-trip e zips maliciosos) e o servidor serve/api.
# SKIP nunca e PASS: o que o host nao permite e relatado como SKIP.
set -u
BIN=${GRIFO_SANDBOX_BIN:-./build/grifo-sandbox}
TMP=$(mktemp -d)
SERVER_PID=""
cleanup() {
    [ -n "$SERVER_PID" ] && kill "$SERVER_PID" 2>/dev/null
    rm -rf "$TMP"
}
trap cleanup EXIT INT TERM
fail=0
ok()   { echo "PASS $1"; }
bad()  { echo "FAIL $1" >&2; fail=1; }
skip() { echo "SKIP $1"; }

# ---- limites numericos -------------------------------------------------
"$BIN" run --timeout 4294967296 -- /bin/true >/dev/null 2>&1
[ $? -eq 2 ] && ok "timeout acima de UINT_MAX recusado (nao vira 'sem timeout')" \
             || bad "timeout 4294967296 foi aceito"
"$BIN" run --timeout -1 -- /bin/true >/dev/null 2>&1
[ $? -eq 2 ] && ok "timeout negativo recusado" || bad "timeout -1 aceito"

# ---- 64 --env nao estouram o vetor -------------------------------------
set --
i=0
while [ $i -lt 64 ]; do set -- "$@" --env "V$i=1"; i=$((i + 1)); done
count=$(LANG=C LC_ALL=C TZ=UTC "$BIN" run "$@" -- /usr/bin/env 2>/dev/null | grep -c '^V[0-9]*=1$')
[ "$count" -eq 64 ] && ok "64 --env + PATH/LANG/LC_ALL/TZ" || bad "64 --env: $count variaveis"

# ---- ambiente filtrado tambem dentro de PID namespace -------------------
if "$BIN" run --user-namespace --namespace pid -- /bin/true >/dev/null 2>&1; then
    leaked=$(GRIFO_SECRET=hunter2 "$BIN" run --user-namespace --namespace pid -- /usr/bin/env | grep -c GRIFO_SECRET)
    [ "$leaked" -eq 0 ] && ok "segredo do host nao vaza em PID namespace" \
                        || bad "GRIFO_SECRET vazou em PID namespace"
else
    skip "PID namespace indisponivel neste host"
fi

# ---- saida capturada tem limite -----------------------------------------
err=$("$BIN" run --timeout 1500 --max-output 1000 -- /usr/bin/yes 2>&1 >/dev/null)
echo "$err" | grep -q truncada && ok "--max-output trunca" || bad "sem aviso de truncamento"
size=$("$BIN" run --timeout 3000 -- /usr/bin/yes 2>/dev/null | wc -c)
[ "$size" -eq 67108864 ] && ok "limite padrao de 64 MiB por fluxo" || bad "limite padrao: $size bytes"

# ---- zip: round-trip de arquivos, diretorios vazios, symlinks, modos ----
ENV="$TMP/env"
"$BIN" env create "$ENV" >/dev/null || bad "env create"
mkdir -p "$ENV/rootfs/bin" "$ENV/rootfs/vazio" "$ENV/rootfs/usr/lib"
printf 'exec' > "$ENV/rootfs/bin/tool";   chmod 755 "$ENV/rootfs/bin/tool"
printf 'segredo' > "$ENV/rootfs/dados";   chmod 600 "$ENV/rootfs/dados"
ln -s usr/lib "$ENV/rootfs/lib"
ln -s /etc/alternatives/x "$ENV/rootfs/absoluto"
if "$BIN" env snapshot "$ENV" "$TMP/env.zip" >/dev/null &&
   "$BIN" env restore "$TMP/env.zip" "$TMP/restaurado" >/dev/null; then
    R="$TMP/restaurado/rootfs"
    [ -d "$R/vazio" ] && ok "diretorio vazio preservado" || bad "diretorio vazio perdido"
    [ "$(readlink "$R/lib")" = "usr/lib" ] && [ "$(readlink "$R/absoluto")" = "/etc/alternatives/x" ] \
        && ok "symlinks preservados como symlink" || bad "symlinks perdidos"
    [ "$(stat -c %a "$R/bin/tool")" = 755 ] && [ "$(stat -c %a "$R/dados")" = 600 ] \
        && ok "modos preservados (755 e 600)" || bad "modos: $(stat -c %a "$R/bin/tool") $(stat -c %a "$R/dados")"
else
    bad "snapshot/restore falhou"
fi

# ---- zips maliciosos (precisa de python3 para fabricar) -----------------
if command -v python3 >/dev/null 2>&1; then
    OUTSIDE="$TMP/fora"; mkdir "$OUTSIDE"
    python3 - "$TMP" "$OUTSIDE" <<'PY'
import sys, zipfile, struct
tmp, outside = sys.argv[1], sys.argv[2]
def mk(name, entries):
    with zipfile.ZipFile(f"{tmp}/{name}.zip", "w", zipfile.ZIP_STORED) as z:
        for ename, data, mode in entries:
            zi = zipfile.ZipInfo(ename); zi.external_attr = mode << 16
            z.writestr(zi, data)
mk("traversal", [("../escapou", b"x", 0o100644)])
mk("absoluto",  [("/tmp/escapou-abs", b"x", 0o100644)])
mk("slip",      [("a", outside, 0o120777), ("a/pwned", b"x", 0o100644)])
mk("ok", [("grifo-environment.txt", b"kind=environment\n", 0o100644)])
good = open(f"{tmp}/ok.zip", "rb").read()
open(f"{tmp}/truncado.zip", "wb").write(good[:len(good) // 2])
# tamanho gigante no diretorio central: leitura fora do buffer se nao houver checagem
b = bytearray(good); i = b.find(b"PK\x01\x02")
struct.pack_into("<I", b, i + 20, 0xFFFFFFF0); struct.pack_into("<I", b, i + 24, 0xFFFFFFF0)
open(f"{tmp}/gigante.zip", "wb").write(b)
PY
    for z in traversal absoluto slip truncado gigante; do
        "$BIN" env restore "$TMP/$z.zip" "$TMP/out-$z" >/dev/null 2>&1
        rc=$?
        if [ $rc -ge 126 ] || [ $rc -eq 1 ]; then ok "zip malicioso recusado: $z (rc=$rc)"; else bad "zip $z: rc=$rc"; fi
    done
    [ ! -e "$TMP/escapou" ] && [ ! -e /tmp/escapou-abs ] && [ ! -e "$OUTSIDE/pwned" ] \
        && ok "nada escrito fora do destino (traversal, absoluto, symlink-slip)" \
        || bad "arquivo escrito fora do destino"
else
    skip "python3 ausente: zips maliciosos nao fabricados"
fi

# ---- serve/api -----------------------------------------------------------
if command -v python3 >/dev/null 2>&1; then
    CLIENTS="$TMP/clients"; SOCK="$TMP/s.sock"
    TOKEN=$("$BIN" client add "$CLIENTS" tester | awk '{print $2}')
    GRIFO_SECRET=hunter2 "$BIN" serve --socket "$SOCK" --clients "$CLIENTS" >"$TMP/serve.log" 2>&1 &
    SERVER_PID=$!
    n=0; while [ ! -S "$SOCK" ] && [ $n -lt 50 ]; do sleep 0.1; n=$((n + 1)); done
    api() { "$BIN" api --socket "$SOCK" --client tester --token "$TOKEN" -- "$@"; }
    [ "$(stat -c %a "$SOCK")" = 600 ] && ok "socket 0600" || bad "socket com permissao $(stat -c %a "$SOCK")"
    [ "$(api /bin/echo oi)" = oi ] && ok "api basica" || bad "api basica"
    size=$(api /usr/bin/head -c 100000 /dev/zero | wc -c)
    [ "$size" -eq 100000 ] && ok "saida de 100 KB inteira (antes cortava em 8 KiB)" || bad "saida: $size bytes"
    api /usr/bin/env | grep -q GRIFO_SECRET && bad "servidor vazou o ambiente" || ok "ambiente do servidor nao vaza"
    long=$(python3 -c "print('a'*9000)")
    api /bin/echo "$long" >/dev/null 2>&1; [ $? -eq 2 ] && ok "pedido > 8 KiB recusado no cliente" || bad "pedido longo aceito"
    # cliente que desconecta antes da resposta nao derruba o servidor (SIGPIPE)
    python3 - "$SOCK" "$TOKEN" <<'PY'
import socket, sys
s = socket.socket(socket.AF_UNIX); s.connect(sys.argv[1])
s.sendall(f"tester\t{sys.argv[2]}\texecute\t/bin/sleep\t1\n".encode()); s.close()
PY
    sleep 1.5
    [ "$(api /bin/echo vivo)" = vivo ] && ok "servidor sobrevive a cliente que desconecta" || bad "servidor morreu"
    # conexao ociosa nao trava o servidor para sempre
    python3 -c "
import socket, sys, time
s = socket.socket(socket.AF_UNIX); s.connect('$SOCK'); time.sleep(9)" &
    IDLE=$!
    sleep 0.3
    start=$(date +%s)
    out=$(api /bin/echo depois-do-ocioso)
    elapsed=$(( $(date +%s) - start ))
    [ "$out" = depois-do-ocioso ] && [ $elapsed -le 8 ] && ok "conexao ociosa liberada em ${elapsed}s" || bad "servidor travado por conexao ociosa (${elapsed}s)"
    kill $IDLE 2>/dev/null; wait $IDLE 2>/dev/null
else
    skip "python3 ausente: testes de serve/api"
fi

[ $fail -eq 0 ] && echo "test_cli_hardening: ok" || echo "test_cli_hardening: FALHOU" >&2
exit $fail
