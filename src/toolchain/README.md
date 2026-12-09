# MyOS GCC cross-toolchain

This directory builds a Linux-hosted GNU toolchain for `x86_64-myos`. It
targets ELF64 little-endian x86_64 and the System V AMD64 ABI. The target is
registered as MyOS in the pinned GNU sources; it is not an alias for
`x86_64-elf`.
GNU `config.sub` canonicalizes the short `x86_64-myos` alias to
`x86_64-pc-myos`; the installed command prefix remains `x86_64-myos-`.

## What is built

- GNU Binutils 2.43.1, including `as`, `ld`, `ar`, `readelf`, and `objdump`.
- GCC 14.2.0 with C enabled and the matching target `libgcc`.
- A compiler sysroot at `sysroot/`.

Binutils' x86_64 ELF BFD vector and `elf_x86_64` linker emulation are reused.
The GCC target configuration selects GCC's x86_64 ELF backend and includes
`__myos__` / `__MYOS__` predefined macros. Version-specific patches are in
`patches/binutils/` and `patches/gcc/`; changing source versions requires a
matching patch and release SHA-512 checksum.

The GCC build is intentionally headerless and builds no libc or startup
objects. The existing OS has musl source under `src/libc/musl`, an ORTos
overlay under `src/libc/ortos`, and generated libc artifacts in the OS build
tree. Those artifacts were configured for `x86_64-elf`; they are not silently
copied into this distinct target's sysroot. No `crt0`, `crt1`, or libc is
invented here. The OS must provide a MyOS-compatible libc/startup set before
hosted `main()` programs can be linked with the ordinary GCC driver.

The current executable loader accepts static ELF64 `ET_EXEC` and `ET_DYN`
images and enters at the ELF entry point. It does not support interpreters or
dynamic linking. The OS syscall ABI is custom (`int $0x80` with MyOS syscall
numbers), so Linux syscall headers or Linux-built libc binaries are not a
valid substitute. The existing userspace build convention places text at
`0x08000000`; the example below follows it. A generated executable is not
claimed to run unless separately tested on MyOS.

## Host requirements

Builds require Linux, a C/C++ host compiler, GNU make, patch, tar, curl,
SHA-512 utilities, bison, flex, texinfo, and wget (for GCC's pinned GMP, MPFR,
and MPC prerequisites). Building on macOS requires running these scripts in a
Linux container with this directory mounted read-write. No command uses sudo
or changes the host compiler.

## Build

From `src/toolchain/`:

```sh
make info
make download
make binutils
make gcc
# or: make all
make test
```

By default, tools install to `cross/`, the sysroot path is `sysroot/`, and
intermediate sources and builds are stored in `build/`. These are configurable:

```sh
make all PREFIX="$HOME/opt/myos" SYSROOT="$HOME/opt/myos-sysroot" JOBS=8
```

`make clean` removes only the configured Binutils/GCC build directories,
downloaded archives, and extracted sources under the toolchain's `build/`
directory. It deliberately retains the installed prefix and sysroot.

To select another GNU release, set its version, matching SHA-512, and provide
an exact-version patch at the corresponding `patches/{binutils,gcc}/` path.
The download step verifies the configured hash before extracting either
archive.

## Tests

`make test` checks compiler version/target, sysroot and search directories,
`libgcc`, ELF64 relocatable object generation, compiler assembly output,
GNU assembly, and static linking. It uses `readelf` and `objdump` on generated
files and does not execute them.

## Compile a freestanding MyOS program

An application that supplies its own entry point and uses no libc can be
compiled and statically linked as follows:

```sh
cross/bin/x86_64-myos-gcc \
  -ffreestanding -fno-pie -fno-stack-protector -m64 \
  -nostdlib -static -no-pie \
  -Wl,-Ttext-segment=0x08000000 -Wl,-e,_start \
  program.c -o program.elf
```

`program.c` must define `_start`; this command does not synthesize startup
code, implement `main()` startup, or provide libc. Once a matching MyOS libc
and startup objects are built and installed under `sysroot/usr`, a normal
hosted compile/link command can use that sysroot. For compilation only:

```sh
cross/bin/x86_64-myos-gcc -ffreestanding -fno-pie -m64 \
  -c program.c -o program.o
```
