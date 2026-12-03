# ORTos

ORTos is a minimal freestanding x86_64 kernel booted by GRUB 2. It retains the
Multiboot2 boot path, a small early memory allocator, CPU exception handling,
and `print.c` as its VGA 80-by-25 text-mode output interface. It includes a
keyboard shell and read-only FAT12/FAT16 storage on the primary ATA disk.

## Build
```sh
 docker run --rm \
  -v "$PWD:/root/env" \
  -w /root/env \
  ort-build \
  sh -lc 'nasm -v && rm -rf build-docker && cmake -S . -B build-docker && cmake --build build-docker -j2'
```

The bare-metal kernel requires an x86_64-elf C compiler/linker and NASM. The ISO
target additionally requires `grub-mkrescue` and `xorriso`.

The Multiboot2 header does not request a graphics framebuffer, and the GRUB
configuration retains text mode. The kernel initializes VGA text output,
validates the Multiboot2 handoff, initializes memory and keyboard input, then
starts the shell.

## FAT read-only storage

`./start.sh OSrun` attaches `storage.img` as the primary IDE master. QEMU uses
a temporary snapshot, so runtime writes do not alter the saved image.
`./start.sh OSdisk` builds a runtime sysroot under `build-docker/src/sysroot`,
stages files from `storage/` into it, places the kernel at `boot/kernel.bin`,
and creates a FAT image sized for its contents. The OS mounts FAT12/FAT16
volumes and supports short 8.3 filenames
through the shell commands `ls [path]` and `cat <file>`. The OS filesystem API
is read-only and does not support long filenames. The shell lists the root
directory at startup; use `cat README.TXT` (or another listed name) to display
a file's contents.

## ELF executables

Use `exec <file.exe>` to load and run a static ELF64 little-endian x86_64
executable from FAT storage. The `.exe` suffix is only a filename; PE files,
dynamic linking, interpreters, and TLS segments are not supported. The early
kernel page pool limits executable and process memory.

User programs enter at the ELF entry point with an empty argument and
environment list. Include `exec/syscall.h` for `ortos_exit(status)` and
`ortos_write(fd, buffer, length)`; file descriptors 1 and 2 write to the
console.

## NTFS assembly driver

`src/arch/x86_64/fs/ntfs.asm` provides a read-only primary-master ATA PIO
driver and NTFS volume/file helpers. Its exported entry points are
`ntfs_mount`, `ntfs_read_sectors`, `ntfs_find_root_file`, and `ntfs_read_file`.
Mounting accepts either a direct NTFS volume or an MBR partition of type `0x07`.
File lookup supports ASCII names in the root directory; reads support resident
and uncompressed, non-resident unnamed data streams. The driver does not modify
disks, traverse subdirectories, or handle compressed/encrypted streams. This
assembly helper is separate from the FAT filesystem; `start.sh OSrun` attaches
the FAT image described above, not an NTFS volume.
