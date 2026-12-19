#!/bin/sh
# Falsa distro Python: interpretador + biblioteca padrão do host.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT"
. scripts/distro-common.sh
PYTHON=$(command -v python3)
VERSION=$(python3 -c 'import platform; print(platform.python_version())')
STDLIB=$(python3 -c 'import sysconfig; print(sysconfig.get_path("stdlib"))')
DISTRO=${1:-build/distros/python}
mkdir -p "$DISTRO/bin"
copy_closure "$DISTRO" "$PYTHON"
copy_tree "$DISTRO" "$STDLIB"
cp -aL "$PYTHON" "$DISTRO/bin/python3"
[ -x build/grifo-sandbox ] || make build/grifo-sandbox
./build/grifo-sandbox distro register "$DISTRO" python "$VERSION" \
    bin/python3 process
echo "falsa distro python pronta em $DISTRO"
