# Funções comuns das receitas de falsa distro: copiar binário com o
# fecho de bibliotecas (ldd) preservando os caminhos, para a caixa
# enxergar o mesmo layout do host sem instalar nada nele.
copy_closure() {
    # $1 = distro dir, resto = binários do host
    distro=$1; shift
    for binary in "$@"; do
        mkdir -p "$distro$(dirname "$binary")"
        cp -L --preserve=mode,timestamps "$binary" "$distro$binary"
        ldd "$binary" 2>/dev/null | awk '{for(i=1;i<=NF;i++) if($i ~ /^\//) print $i}' |
        while read -r lib; do
            mkdir -p "$distro$(dirname "$lib")"
            cp -L --preserve=mode,timestamps "$lib" "$distro$lib" 2>/dev/null || true
        done
    done
    # Loader dinâmico no caminho que os binários esperam.
    for loader in /lib64/ld-linux-x86-64.so.2 /lib/ld-linux-aarch64.so.1; do
        if [ -e "$loader" ]; then
            mkdir -p "$distro$(dirname "$loader")"
            cp -L --preserve=mode,timestamps "$loader" "$distro$loader"
        fi
    done
}
copy_tree() {
    # $1 = distro dir, $2 = caminho do host
    if [ -e "$2" ]; then
        mkdir -p "$1$(dirname "$2")"
        cp -r --preserve=mode,timestamps "$2" "$1$2" 2>/dev/null || cp -rL --preserve=mode,timestamps "$2" "$1$2"
    fi
}
