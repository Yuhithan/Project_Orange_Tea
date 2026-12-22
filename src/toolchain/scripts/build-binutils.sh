#!/usr/bin/env bash

source "$(dirname "$0")/common.sh"

if [ "$(uname -s)" != Linux ]; then
    run_build_container build-binutils.sh
    exit
fi

require_linux_build_host
validate_jobs
for command_name in make gcc g++ bison flex makeinfo patch tar; do
    require_cmd "$command_name"
done

archive="$DOWNLOAD_DIR/binutils-$BINUTILS_VERSION.tar.xz"
if [ ! -f "$archive" ]; then
    bash "$TOOLCHAIN_DIR/scripts/download.sh" binutils
fi
verify_sha512 "$BINUTILS_SHA512" "$archive" || die "checksum mismatch: $archive"

source_dir=$(ensure_source \
    "$archive" \
    "binutils-$BINUTILS_VERSION" \
    "configure")
apply_version_patch \
    "$source_dir" \
    "$TOOLCHAIN_DIR/patches/binutils/binutils-$BINUTILS_VERSION-ort.patch"

mkdir -p "$BINUTILS_BUILD_DIR" "$PREFIX" "$SYSROOT/usr/include" "$SYSROOT/usr/lib"
cd "$BINUTILS_BUILD_DIR"

if [ ! -f Makefile ]; then
    "$source_dir/configure" \
        --target="$TARGET" \
        --prefix="$PREFIX" \
        --with-sysroot="$SYSROOT" \
        --disable-nls \
        --disable-werror \
        --disable-gdb \
        --disable-sim \
        --disable-gold
fi

make -j"$JOBS"
make install

"$PREFIX/bin/$TARGET-as" --version >/dev/null
"$PREFIX/bin/$TARGET-ld" -V | grep -q 'elf_x86_64' ||
    die "installed linker does not provide the x86_64 ELF emulation"
printf 'Installed Binutils %s for %s in %s\n' "$BINUTILS_VERSION" "$TARGET" "$PREFIX"
