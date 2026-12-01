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
a temporary snapshot, so runtime writes do not alter the saved image. On first
run, the script creates a 1.44 MB FAT12 image and copies files from `storage/`
into it. The OS mounts FAT12/FAT16 volumes and supports short 8.3 filenames
through the shell commands `ls [path]` and `cat <file>`. The OS filesystem API
is read-only and does not support long filenames.

Run `./start.sh OSdisk` to create or update the image without launching QEMU.
Add files to `storage/` before running this command or `OSrun`.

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
