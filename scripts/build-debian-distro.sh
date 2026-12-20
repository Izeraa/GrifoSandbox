#!/bin/sh
# Falsa distro especial Debian: baixa o rootfs oficial (imagem LXC
# do Debian), extrai para a pasta e registra como kind=debian.
# Download explícito deste script; o runtime nunca baixa sozinho.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT"
BASE="https://images.linuxcontainers.org/images/debian/bookworm/amd64/default"
# Última imagem publicada no índice.
LATEST=$(curl -fsSL "$BASE/" | grep -oE 'href="[0-9]{8}_[0-9]{2}%3A[0-9]{2}/"' | tail -1 | sed 's/href="//; s/"//')
DISTRO=${1:-build/distros/debian}
mkdir -p "$DISTRO"
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
echo "baixando Debian bookworm ($LATEST)..."
curl -fsSL -o "$WORK/rootfs.tar.xz" "$BASE/$LATEST/rootfs.tar.xz"
curl -fsSL -o "$WORK/SHA256SUMS" "$BASE/$LATEST/SHA256SUMS"
(cd "$WORK" && grep rootfs.tar.xz SHA256SUMS | sha256sum -c -)
tar --no-same-owner -xJf "$WORK/rootfs.tar.xz" -C "$DISTRO"
# Ajustes para rodar dentro da caixa (user namespace de um uid só):
# apt não pode cair para o usuário _apt, e resolv.conf do rootfs é
# symlink para o systemd, que não existe aqui dentro.
echo 'APT::Sandbox::User "root";' > "$DISTRO/etc/apt/apt.conf.d/99grifo"
rm -f "$DISTRO/etc/resolv.conf"
cp /etc/resolv.conf "$DISTRO/etc/resolv.conf" 2>/dev/null || true
cp /etc/hosts "$DISTRO/etc/hosts" 2>/dev/null || true
[ -x build/grifo-sandbox ] || make build/grifo-sandbox
./build/grifo-sandbox distro register "$DISTRO" debian bookworm \
    bin/bash debian
echo "falsa distro debian pronta em $DISTRO"
