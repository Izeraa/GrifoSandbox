#!/bin/sh
# Monta a falsa distro SQLite: biblioteca como distribuição de
# processo, registrada e verificada pelo Distribution Manager.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT"
[ -f third_party/sqlite/sqlite3.c ] || scripts/build-sqlite.sh
[ -x build/grifo-sandbox ] || make build/grifo-sandbox
DISTRO=${1:-build/distros/sqlite}
mkdir -p "$DISTRO/bin"
cc -O2 -static -Ithird_party/sqlite distros/sqlite/entry.c \
   third_party/sqlite/sqlite3.c -lpthread -ldl -lm \
   -o "$DISTRO/bin/sqlite-entry"
cp third_party/sqlite/sqlite3.h "$DISTRO/"
./build/grifo-sandbox distro register "$DISTRO" sqlite 3.55.0 \
    bin/sqlite-entry process
echo "falsa distro sqlite pronta em $DISTRO"
echo "testar: ./build/grifo-sandbox run --user-namespace --distro $DISTRO --"
