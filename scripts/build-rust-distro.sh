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
# Sysroot vira a raiz da falsa distro: bin/rustc acha ../lib do
# mesmo jeito que na toolchain instalada.
cp -r --preserve=mode,timestamps "$SYSROOT"/. "$DISTRO"/
copy_closure "$DISTRO" "$SYSROOT/bin/rustc" "$SYSROOT/bin/cargo"
# rustc precisa de linker: cc/ld/as do host entram como ferramenta
# da falsa distro, com o fecho deles.
if command -v gcc >/dev/null 2>&1; then
    copy_closure "$DISTRO" "$(command -v gcc)" "$(command -v ld)" "$(command -v as)"
    copy_tree "$DISTRO" /usr/lib/gcc
    copy_tree "$DISTRO" /usr/libexec/gcc
    for crt in crt1.o Scrt1.o crti.o crtn.o libgcc_s.so.1 libgcc.a libc_nonshared.a libc.so libc.a libc.so.6 libm.so libm.a libm.so.6 libmvec.so.1 libdl.so libdl.so.2 libpthread.so libpthread.so.0 librt.so librt.so.1 libutil.so libutil.so.1; do
        copy_tree "$DISTRO" "/usr/lib/x86_64-linux-gnu/$crt"
        copy_tree "$DISTRO" "/lib/x86_64-linux-gnu/$crt"
    done
    # libutil/librt/libpthread só existem como .so.1/.a no host;
    # o linker procura o nome .so.
    for name in util rt pthread dl; do
        for dir in usr/lib/x86_64-linux-gnu lib/x86_64-linux-gnu; do
            if [ ! -e "$DISTRO/$dir/lib$name.so" ] && [ -e "$DISTRO/$dir/lib$name.so.1" ]; then
                cp "$DISTRO/$dir/lib$name.so.1" "$DISTRO/$dir/lib$name.so"
            fi
            if [ ! -e "$DISTRO/$dir/lib$name.so" ] && [ -e "$DISTRO/$dir/lib$name.so.0" ]; then
                cp "$DISTRO/$dir/lib$name.so.0" "$DISTRO/$dir/lib$name.so"
            fi
            if [ ! -e "$DISTRO/$dir/lib$name.so" ] && [ -e "$DISTRO/$dir/lib$name.so.2" ]; then
                cp "$DISTRO/$dir/lib$name.so.2" "$DISTRO/$dir/lib$name.so"
            fi
        done
    done
    mkdir -p "$DISTRO/usr/bin"
    cp -L --preserve=mode,timestamps "$(command -v gcc)" "$DISTRO/usr/bin/cc"
    # O wrapper lld da toolchain exige /proc/self/exe; dentro da
    # caixa sem procfs ele falha. Troca pelo ld do host.
    for wrapper in "$DISTRO"/lib/rustlib/*/bin/gcc-ld/ld.lld; do
        [ -e "$wrapper" ] && cp -L --preserve=mode,timestamps "$(command -v ld)" "$wrapper"
    done
fi
[ -x build/grifo-sandbox ] || make build/grifo-sandbox
./build/grifo-sandbox distro register "$DISTRO" rust "$VERSION" \
    bin/rustc process
echo "falsa distro rust pronta em $DISTRO"
