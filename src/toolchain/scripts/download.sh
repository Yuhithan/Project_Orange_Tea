#!/usr/bin/env bash

source "$(dirname "$0")/common.sh"

require_cmd curl
require_cmd tar
validate_jobs
mkdir -p "$DOWNLOAD_DIR"

download_archive() {
    local name=$1 url=$2 checksum=$3
    local file="$DOWNLOAD_DIR/$name"

    [ -n "$checksum" ] || die "no SHA-512 checksum configured for $name"
    if [ -f "$file" ]; then
        verify_sha512 "$checksum" "$file" || die "checksum mismatch for existing archive: $file"
        printf 'Verified %s\n' "$file"
        return
    fi

    local temporary="$file.tmp.$$"
    trap 'rm -f "$temporary"' EXIT
    curl --fail --location --retry 3 --output "$temporary" "$url"
    verify_sha512 "$checksum" "$temporary" || die "downloaded archive checksum mismatch: $name"
    mv "$temporary" "$file"
    trap - EXIT
    printf 'Downloaded and verified %s\n' "$file"
}

download_binutils() {
    download_archive \
        "binutils-$BINUTILS_VERSION.tar.xz" \
        "https://ftp.gnu.org/gnu/binutils/binutils-$BINUTILS_VERSION.tar.xz" \
        "$BINUTILS_SHA512"
}

download_gcc() {
    download_archive \
        "gcc-$GCC_VERSION.tar.xz" \
        "https://gcc.gnu.org/pub/gcc/releases/gcc-$GCC_VERSION/gcc-$GCC_VERSION.tar.xz" \
        "$GCC_SHA512"
}
download_bash() {
    download_archive \
        "bash-$BASH_VERSION.tar.xz" \
        "https://ftp.gnu.org/gnu/bash/bash-$BASH_VERSION.tar.xz" \
        "$BASH_SHA512"
}

case "${1:-all}" in
    binutils) download_binutils ;;
    gcc) download_gcc ;;
    all)
        download_binutils
        download_gcc
        download_bash
        ;;
    *) die "usage: $0 [binutils|gcc|all]" ;;
esac
