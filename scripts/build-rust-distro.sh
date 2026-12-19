#!/bin/sh
# Falsa distro Rust: rustc + cargo + sysroot copiados da toolchain
# já instalada na máquina (rustup ou sistema), sem instalar nada.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT"
. scripts/distro-common.sh
RUSTC=$(command -v rustc || true)
if [ -z "$RUSTC" ]; then
    echo "rustc nao encontrado: instale a toolchain Rust primeiro" >&2
    echo "(a falsa distro copia a toolchain, nao baixa nada sozinha)" >&2
    exit 1
fi
SYSROOT=$(rustc --print sysroot)
VERSION=$(rustc --version | awk '{print $2}')
DISTRO=${1:-build/distros/rust}
mkdir -p "$DISTRO/bin"
copy_tree "$DISTRO" "$SYSROOT"
copy_closure "$DISTRO" "$(command -v cargo || echo "$RUSTC")"
cp -aL "$SYSROOT/bin/rustc" "$DISTRO/bin/rustc"
[ -x build/grifo-sandbox ] || make build/grifo-sandbox
./build/grifo-sandbox distro register "$DISTRO" rust "$VERSION" \
    bin/rustc process
echo "falsa distro rust pronta em $DISTRO"
