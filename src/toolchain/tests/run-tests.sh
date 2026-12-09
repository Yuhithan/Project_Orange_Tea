#!/usr/bin/env bash

source "$(dirname "$0")/../scripts/common.sh"

compiler="$PREFIX/bin/$TARGET-gcc"
assembler="$PREFIX/bin/$TARGET-as"
linker="$PREFIX/bin/$TARGET-ld"
readelf="$PREFIX/bin/$TARGET-readelf"
objdump="$PREFIX/bin/$TARGET-objdump"

for tool in "$compiler" "$assembler" "$linker" "$readelf" "$objdump"; do
    [ -x "$tool" ] || die "required installed tool not found: $tool"
done

[ "$("$compiler" -dumpmachine)" = "$CANONICAL_TARGET" ] ||
    die "compiler target does not equal $CANONICAL_TARGET"
"$compiler" --version | head -n 1

reported_sysroot=$("$compiler" -print-sysroot)
[ "$reported_sysroot" = "$SYSROOT" ] ||
    die "compiler sysroot mismatch: expected '$SYSROOT', got '$reported_sysroot'"
"$compiler" -print-search-dirs >/dev/null

libgcc=$("$compiler" -print-libgcc-file-name)
[ -f "$libgcc" ] || die "libgcc archive is missing: $libgcc"
printf 'Compiler target and sysroot: PASS\n'
printf 'libgcc: %s\n' "$libgcc"

test_dir="$BUILD_DIR/tests"
mkdir -p "$test_dir"
source_file="$TOOLCHAIN_DIR/tests/freestanding.c"
object_file="$test_dir/freestanding.o"
assembly_file="$test_dir/freestanding.s"
assembly_object="$test_dir/assembly.o"
executable="$test_dir/freestanding.elf"

"$compiler" -ffreestanding -fno-pie -fno-stack-protector \
    -m64 -c "$source_file" -o "$object_file"
"$readelf" -h "$object_file" | grep -q 'Class:.*ELF64' ||
    die "compiler output is not ELF64"
"$readelf" -h "$object_file" | grep -q 'Data:.*little endian' ||
    die "compiler output is not little-endian"
"$readelf" -h "$object_file" | grep -q 'Machine:.*X86-64' ||
    die "compiler output does not target x86_64"
"$readelf" -h "$object_file" | grep -q 'Type:.*REL' ||
    die "compiler did not produce a relocatable object"
printf 'ELF64 relocatable object: PASS\n'

"$compiler" -ffreestanding -fno-pie -fno-stack-protector \
    -m64 -S "$source_file" -o "$assembly_file"
"$assembler" "$assembly_file" -o "$assembly_object"
"$objdump" -d "$assembly_object" | grep -q '<_start>' ||
    die "assembled output does not contain _start"
printf 'GCC assembly output and GNU assembler: PASS\n'

"$compiler" -ffreestanding -fno-pie -fno-stack-protector \
    -m64 -nostdlib -static -no-pie \
    -Wl,-Ttext-segment=0x08000000 \
    -Wl,-e,_start \
    -Wl,--build-id=none \
    "$source_file" -o "$executable"
"$readelf" -h "$executable" | grep -q 'Class:.*ELF64' ||
    die "linked executable is not ELF64"
"$readelf" -h "$executable" | grep -q 'Type:.*EXEC' ||
    die "linker did not produce ET_EXEC"
"$readelf" -l "$executable" | grep -q 'LOAD' ||
    die "linked executable has no loadable segment"
if "$readelf" -l "$executable" | grep -Eq 'INTERP|DYNAMIC'; then
    die "freestanding executable unexpectedly requires dynamic linking"
fi
"$objdump" -d "$executable" | grep -q '<_start>' ||
    die "linked executable does not contain _start"
printf 'Static freestanding ELF link and ELF inspection: PASS\n'
printf 'Artifacts: %s\n' "$test_dir"
