#!/usr/bin/env bash

set -euo pipefail

TOOLCHAIN_DIR=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)

TARGET=${TARGET:-x86_64-ort}
CANONICAL_TARGET=${CANONICAL_TARGET:-x86_64-pc-ort}
ARCH=${ARCH:-x86-64}
ABI=${ABI:-sysv}
BINUTILS_VERSION=${BINUTILS_VERSION:-2.43.1}
BINUTILS_SHA512=${BINUTILS_SHA512:-20977ad17729141a2c26d358628f44a0944b84dcfefdec2ba029c2d02f40dfc41cc91c0631044560d2bd6f9a51e1f15846b4b311befbe14f1239f14ff7d57824}
GCC_VERSION=${GCC_VERSION:-14.2.0}
GCC_SHA512=${GCC_SHA512:-932bdef0cda94bacedf452ab17f103c0cb511ff2cec55e9112fc0328cbf1d803b42595728ea7b200e0a057c03e85626f937012e49a7515bc5dd256b2bf4bc396}

BUILD_DIR=${BUILD_DIR:-$TOOLCHAIN_DIR/build}
DOWNLOAD_DIR=${DOWNLOAD_DIR:-$BUILD_DIR/downloads}
SOURCES_DIR=${SOURCES_DIR:-$BUILD_DIR/src}
BINUTILS_BUILD_DIR=${BINUTILS_BUILD_DIR:-$BUILD_DIR/binutils-build}
GCC_BUILD_DIR=${GCC_BUILD_DIR:-$BUILD_DIR/gcc-build}
PREFIX=${PREFIX:-$TOOLCHAIN_DIR/cross}
SYSROOT=${SYSROOT:-$TOOLCHAIN_DIR/sysroot}
JOBS=${JOBS:-1}

die() {
    printf 'toolchain: error: %s\n' "$*" >&2
    exit 1
}

run_build_container() {
    local script=$1 project_dir
    project_dir=$(cd -- "$TOOLCHAIN_DIR/../.." && pwd)
    command -v docker >/dev/null 2>&1 || die "Docker is required to build the GNU toolchain on macOS"

    docker run --rm \
        -v "$project_dir:/root/env" \
        -w /root/env \
        -e TARGET -e CANONICAL_TARGET -e ARCH -e ABI \
        -e BINUTILS_VERSION -e BINUTILS_SHA512 \
        -e GCC_VERSION -e GCC_SHA512 -e JOBS \
        ort-build \
        sh -lc "bash src/toolchain/scripts/$script"
}

require_cmd() {
    command -v "$1" >/dev/null 2>&1 || die "required command not found: $1"
}

validate_jobs() {
    case "$JOBS" in
        ''|*[!0-9]*) die "JOBS must be a positive integer (got '$JOBS')" ;;
    esac
    [ "$JOBS" -gt 0 ] || die "JOBS must be greater than zero"
}

require_linux_build_host() {
    [ "$(uname -s)" = Linux ] || die "GNU toolchain builds require a Linux build host; use a Linux container on macOS"
}

verify_sha512() {
    local expected=$1 file=$2
    if command -v sha512sum >/dev/null 2>&1; then
        printf '%s  %s\n' "$expected" "$file" | sha512sum -c - >/dev/null 2>&1
    elif command -v shasum >/dev/null 2>&1; then
        printf '%s  %s\n' "$expected" "$file" | shasum -a 512 -c - >/dev/null 2>&1
    else
        die "sha512sum or shasum is required to verify release archives"
    fi
}

validate_release_versions() {
    local name value
    for name in BINUTILS_VERSION GCC_VERSION; do
        value=${!name}
        case "$value" in
            ''|*[!0-9.]*|.*|*.) die "$name must contain only numeric release components" ;;
        esac
        case "$value" in
            *..*) die "$name must not contain empty release components" ;;
        esac
    done
}

validate_target_names() {
    [[ "$TARGET" =~ ^[A-Za-z0-9._+-]+$ ]] ||
        die "invalid target name: $TARGET"
    [[ "$CANONICAL_TARGET" =~ ^[A-Za-z0-9._+-]+$ ]] ||
        die "invalid canonical target name: $CANONICAL_TARGET"
}

ensure_source() {
    local archive=$1 dirname=$2 expected_file=$3
    local source="$SOURCES_DIR/$dirname"

    mkdir -p "$SOURCES_DIR"
    if [ ! -d "$source" ]; then
        tar -xf "$archive" -C "$SOURCES_DIR"
    fi
    [ -f "$source/$expected_file" ] || die "source tree is incomplete: $source"
    printf '%s\n' "$source"
}

apply_version_patch() {
    local source=$1 patch_file=$2
    local marker="$source/.ort-target-patch"

    [ -f "$patch_file" ] || die "no target patch for this source version: $patch_file"

    if [ -f "$marker" ]; then
        patch --batch --reverse --dry-run -d "$source" -p1 < "$patch_file" >/dev/null ||
            die "patch marker exists but target patch no longer matches $source"
        return
    fi

    if patch --batch --forward --dry-run -d "$source" -p1 < "$patch_file" >/dev/null 2>&1; then
        patch --batch --forward -d "$source" -p1 < "$patch_file"
    elif patch --batch --reverse --dry-run -d "$source" -p1 < "$patch_file" >/dev/null 2>&1; then
        :
    else
        die "target patch does not apply cleanly to $source"
    fi
    printf '%s\n' "$patch_file" > "$marker"
}

validate_release_versions
validate_target_names
