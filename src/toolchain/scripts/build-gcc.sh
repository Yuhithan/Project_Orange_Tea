#!/usr/bin/env bash

source "$(dirname "$0")/common.sh"

if [ "$(uname -s)" != Linux ]; then
    run_build_container build-gcc.sh
    exit
fi

require_linux_build_host
validate_jobs
for command_name in make gcc g++ bison flex makeinfo patch tar wget; do
    require_cmd "$command_name"
done

binutils="$PREFIX/bin/$TARGET-ld"
[ -x "$binutils" ] || die "target Binutils is missing; run 'make binutils' first"

archive="$DOWNLOAD_DIR/gcc-$GCC_VERSION.tar.xz"
if [ ! -f "$archive" ]; then
    bash "$TOOLCHAIN_DIR/scripts/download.sh" gcc
fi
verify_sha512 "$GCC_SHA512" "$archive" || die "checksum mismatch: $archive"

source_dir=$(ensure_source \
    "$archive" \
    "gcc-$GCC_VERSION" \
    "configure")
apply_version_patch \
    "$source_dir" \
    "$TOOLCHAIN_DIR/patches/gcc/gcc-$GCC_VERSION-ort.patch"

if [ ! -d "$source_dir/gmp" ] ||
   [ ! -d "$source_dir/mpfr" ] ||
   [ ! -d "$source_dir/mpc" ]; then
    require_cmd wget
    (
        cd "$source_dir"
        ./contrib/download_prerequisites
    )
fi

mkdir -p "$GCC_BUILD_DIR" "$PREFIX" "$SYSROOT/usr/include" "$SYSROOT/usr/lib"
cd "$GCC_BUILD_DIR"

if [ ! -f Makefile ]; then
    "$source_dir/configure" \
        --target="$TARGET" \
        --prefix="$PREFIX" \
        --with-sysroot="$SYSROOT" \
        --with-native-system-header-dir=/usr/include \
        --with-arch="$ARCH" \
        --with-abi="$ABI" \
        --with-as="$PREFIX/bin/$TARGET-as" \
        --with-ld="$PREFIX/bin/$TARGET-ld" \
        --with-gnu-as \
        --with-gnu-ld \
        --enable-languages=c \
        --enable-checking=release \
        --disable-bootstrap \
        --disable-nls \
        --disable-shared \
        --disable-threads \
        --without-headers
fi

make -j"$JOBS" all-gcc all-target-libgcc
make install-gcc install-target-libgcc

compiler="$PREFIX/bin/$TARGET-gcc"
[ -x "$compiler" ] || die "GCC installation did not produce $compiler"
[ "$("$compiler" -dumpmachine)" = "$CANONICAL_TARGET" ] ||
    die "installed compiler reports unexpected target: $("$compiler" -dumpmachine)"
libgcc=$("$compiler" -print-libgcc-file-name)
[ -f "$libgcc" ] || die "libgcc was not installed at $libgcc"
printf 'Installed GCC %s and libgcc for %s in %s\n' "$GCC_VERSION" "$TARGET" "$PREFIX"
