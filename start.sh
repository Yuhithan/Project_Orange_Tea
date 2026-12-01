
#!/bin/sh
set -eu

OSrm() {
    rm -f build-docker/OrangeteaOS.iso
    sleep 1
}

OSbuild() {
    docker run --rm -v "$PWD:/root/env" -w /root/env ort-build sh -lc 'cmake -S . -B build-docker && cmake --build build-docker --clean-first -j6'
}

toolsbuild() {
    docker run --rm \
        -v "$PWD:/root/env" \
        -w /root/env \
        ort-build \
        sh -c 'python3 tools/tff_to_bmp.py src/sysasset/font/tff/3270NerdFont-Regular.ttf include/custom/font.h'
}

OSrun() {
    qemu-system-x86_64 -m 4G -cdrom build-docker/OrangeteaOS.iso -vga std -d int,cpu_reset,guest_errors -D qemu.log
}

DObuild() {
    docker build buildenv/ -t ort-build
}

# Usage: ./orangetea.sh OSrm
#        ./orangetea.sh OSbuild
#        ./orangetea.sh OSrun

case "${1:-}" in
    OSrm)   OSrm ;;
    OSbuild) OSbuild ;;
    OSrun)  OSrun ;;
    DObuild) DObuild ;;
    toolsbuild) toolsbuild ;;
    *)
        echo "Usage: $0 {OSrm|OSbuild|OSrun}"
        exit 1
        ;;
esac
