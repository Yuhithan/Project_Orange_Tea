
#!/bin/sh
set -eu

OSrm() {
    rm -f build-docker/OrangeteaOS.iso
    sleep 1
}

OSbuild() {
    docker run --rm -v "$PWD:/root/env" -w /root/env ort-build sh -lc 'cmake -S . -B build-docker && cmake --build build-docker --clean-first -j6'
}

OSdisk() {
    docker run --rm \
        -v "$PWD:/root/env" \
        -w /root/env \
        ort-build \
        sh -c '
            if [ ! -f storage.img ]; then
                dd if=/dev/zero of=storage.img bs=512 count=2880 status=none
                mformat -i storage.img -f 1440 ::
            fi
            for file in storage/*; do
                [ -f "$file" ] || continue
                mcopy -o -i storage.img "$file" "::/$(basename "$file")"
            done
        '
}

toolsbuild() {
    docker run --rm \
        -v "$PWD:/root/env" \
        -w /root/env \
        ort-build \
        sh -c 'python3 tools/tff_to_bmp.py src/sysasset/font/tff/3270NerdFont-Regular.ttf include/custom/font.h'
}

OSrun() {
    OSdisk
    qemu-system-x86_64 -m 4G -snapshot -boot order=d \
        -drive file=storage.img,format=raw,if=ide,index=0 \
        -cdrom build-docker/OrangeteaOS.iso \
        -vga std -d int,cpu_reset,guest_errors -D qemu.log
}

DObuild() {
    docker build buildenv/ -t ort-build
}

# Usage: ./start.sh OSdisk
#        ./start.sh OSrm
#        ./orangetea.sh OSbuild
#        ./orangetea.sh OSrun

case "${1:-}" in
    OSrm)   OSrm ;;
    OSbuild) OSbuild ;;
    OSrun)  OSrun ;;
    OSdisk) OSdisk ;;
    DObuild) DObuild ;;
    toolsbuild) toolsbuild ;;
    *)
        echo "Usage: $0 {OSdisk|OSrm|OSbuild|OSrun|DObuild|toolsbuild}"
        exit 1
        ;;
esac
