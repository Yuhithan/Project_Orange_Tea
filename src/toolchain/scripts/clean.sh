#!/usr/bin/env bash

source "$(dirname "$0")/common.sh"

expected_build_dir="$TOOLCHAIN_DIR/build"
[ "$BUILD_DIR" = "$expected_build_dir" ] ||
    die "make clean only removes artifacts under the default build directory: $expected_build_dir"
[ ! -L "$expected_build_dir" ] ||
    die "refusing to clean through a symlinked build directory: $expected_build_dir"
[ ! -L "$expected_build_dir/src" ] ||
    die "refusing to clean through a symlinked source directory: $expected_build_dir/src"

for path in \
    "$expected_build_dir/binutils-build" \
    "$expected_build_dir/gcc-build" \
    "$expected_build_dir/patchcheck" \
    "$expected_build_dir/src/binutils-$BINUTILS_VERSION" \
    "$expected_build_dir/src/gcc-$GCC_VERSION" \
    "$expected_build_dir/downloads"; do
    if [ -e "$path" ]; then
        [ ! -L "$path" ] || die "refusing to remove a symlink: $path"
        rm -rf -- "$path"
    fi
done

printf 'Removed toolchain build, source, and download artifacts. Install prefix retained: %s\n' "$PREFIX"
