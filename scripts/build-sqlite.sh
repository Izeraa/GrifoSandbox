#!/bin/sh
# Copia a biblioteca SQLite do repositório MyFriend do Izera e gera
# a amalgamation em third_party/sqlite/. O zip (15 MB) e o sqlite3.c
# gerado (9,8 MB) não cabem no caminho de envio do repositório, por
# isso a cópia é feita por este script com hash conferido.
set -eu
URL="https://raw.githubusercontent.com/Izeraa/MyFriend/d9569f6511a9b5065c6ee1825d0bc412da69db30/sqlite-src-3550000.zip"
SHA256="253298b330bb5c78035db3334610b7aad3f03f92f6079a667ab22d58e3c91a8f"
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
curl -fsSL -o "$WORK/sqlite-src.zip" "$URL"
echo "$SHA256  $WORK/sqlite-src.zip" | sha256sum -c -
cd "$WORK"
unzip -q sqlite-src.zip
cd sqlite-src-3550000
chmod -R +x autosetup configure tool 2>/dev/null || true
./configure --quiet
make sqlite3.c
mkdir -p "$ROOT/third_party/sqlite"
cp sqlite3.c sqlite3.h "$ROOT/third_party/sqlite/"
echo "sqlite pronto em third_party/sqlite/ (sqlite3.c + sqlite3.h)"
