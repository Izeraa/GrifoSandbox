#!/bin/sh
# Falsa distro GCC: compilador, cc1, headers e CRT copiados do host.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT"
. scripts/distro-common.sh
GCC=$(command -v gcc)
VERSION=$(gcc -dumpfullversion -dumpversion)
DISTRO=${1:-build/distros/gcc}
mkdir -p "$DISTRO/bin"
copy_closure "$DISTRO" "$GCC" "$(command -v ld)" "$(command -v as)"
for helper in /usr/libexec/gcc/*/*/cc1 /usr/libexec/gcc/*/*/collect2               /usr/lib/gcc/*/*/collect2; do
    [ -e "$helper" ] && copy_closure "$DISTRO" "$helper"
done
copy_tree "$DISTRO" /usr/lib/gcc
copy_tree "$DISTRO" /usr/libexec/gcc
copy_tree "$DISTRO" /usr/include
for crt in crt1.o Scrt1.o crti.o crtn.o libgcc_s.so.1 libgcc.a libc_nonshared.a; do
    copy_tree "$DISTRO" "/usr/lib/x86_64-linux-gnu/$crt"
    copy_tree "$DISTRO" "/lib/x86_64-linux-gnu/$crt"
done
copy_tree "$DISTRO" /usr/lib/x86_64-linux-gnu/crt1.o
copy_tree "$DISTRO" /usr/lib/x86_64-linux-gnu/crti.o
copy_tree "$DISTRO" /usr/lib/x86_64-linux-gnu/crtn.o
copy_tree "$DISTRO" /usr/lib/x86_64-linux-gnu/libc.so
copy_tree "$DISTRO" /usr/lib/x86_64-linux-gnu/libc.a
copy_tree "$DISTRO" /lib/x86_64-linux-gnu/libc.so.6
# A entrada fica em usr/bin para o driver achar cc1 pelo caminho
# relativo, do mesmo jeito que no host.
mkdir -p "$DISTRO/usr/bin"
cp -aL "$GCC" "$DISTRO/usr/bin/gcc"
[ -x build/grifo-sandbox ] || make build/grifo-sandbox
./build/grifo-sandbox distro register "$DISTRO" gcc "$VERSION" \
    usr/bin/gcc process
echo "falsa distro gcc pronta em $DISTRO"
