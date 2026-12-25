
#!/bin/sh
set -eu

OSrm() {
    rm -f build-docker/OrangeteaOS.iso
    sleep 1
}

OSbuild() {
    docker run --rm -v "$PWD:/root/env" -w /root/env ort-build sh -lc 'cmake -S . -B build-docker -DORTOS_ENABLE_MUSL_TESTS=OFF && cmake --build build-docker --clean-first -j6'
}

muslbuild() {
    docker run --rm -v "$PWD:/root/env" -w /root/env ort-build sh -lc 'cmake -S . -B build-docker && cmake --build build-docker --target ortos_musl -j2'
}

musltest() {
    docker run --rm \
        -v "$PWD:/root/env" \
        -w /root/env \
        ort-build \
        sh -lc '
            set -eu
            cmake -S . -B /tmp/ortos-musl-verify \
                -DORTOS_ENABLE_MUSL_TESTS=ON
            cmake --build /tmp/ortos-musl-verify \
                --target ortos_musl_smoke orangetea_iso -j2
            x86_64-elf-readelf -h -l \
                /tmp/ortos-musl-verify/src/musl-tests/MUSL.ELF
            dd if=/dev/zero of=/tmp/ortos-musl-disk.img \
                bs=512 count=2880 status=none
            mformat -i /tmp/ortos-musl-disk.img -f 1440 ::
            printf "ORTos file test\n" > /tmp/DATA.TXT
            mcopy -o -i /tmp/ortos-musl-disk.img \
                /tmp/ortos-musl-verify/src/musl-tests/MUSL.ELF ::/MUSL.ELF
            mcopy -o -i /tmp/ortos-musl-disk.img \
                /tmp/DATA.TXT ::/DATA.TXT
            rm -f /tmp/ortos-musl-verify-debug.log
            set +e
            timeout 25s qemu-system-x86_64 -m 4G -boot order=d \
                -drive file=/tmp/ortos-musl-disk.img,format=raw,if=ide,index=0 \
                -cdrom /tmp/ortos-musl-verify/OrangeteaOS.iso \
                -vga std -display none -serial none -monitor none \
                -debugcon file:/tmp/ortos-musl-verify-debug.log \
                -global isa-debugcon.iobase=0xe9 \
                -no-reboot -no-shutdown
            qemu_status=$?
            set -e
            cat /tmp/ortos-musl-verify-debug.log 2>/dev/null || true
            if grep -q "MUSL:PASS" /tmp/ortos-musl-verify-debug.log; then
                exit 0
            fi
            echo "QEMU status: $qemu_status"
            exit 1
        '
}

OSdisk() {
   docker run --rm \
    -v "$PWD:/root/env" \
    -w /root/env \
    ort-build \
    sh -lc '
        set -eux

        image=storage.img.tmp

        trap '\''rc=$?
            if [ "$rc" -ne 0 ]; then
                echo "BUILD FAILED with exit code $rc"
                echo "Current directory:"
                pwd
                echo "Storage files:"
                ls -lh storage.img* 2>/dev/null || true
                echo "Sysroot:"
                ls -lah build-docker/src/sysroot 2>/dev/null || true
            fi
            rm -f "$image"
            exit "$rc"
        '\'' EXIT

        # Check required tools
        command -v cmake
        command -v mformat
        command -v mcopy
        command -v mmd
        command -v dd

        # Configure
        cmake -S . -B build-docker

        # Build everything
        cmake --build build-docker \
            --target orangetea_iso ortos_sysroot \
                    ortos_musl_smoke ortos_calc ortos_upd \
            -j2

        # Runtime sysroot
        sysroot=build-docker/src/sysroot

        test -d "$sysroot"

        # MUSL
        musl_smoke=build-docker/src/musl-tests/MUSL.ELF
        test -f "$musl_smoke"
        cp "$musl_smoke" "$sysroot/MUSL.ELF"

        # CALC
        calc_elf=build-docker/src/musl-tests/CALC.ELF
        test -f "$calc_elf"

        mkdir -p "$sysroot/home/tests"
        cp "$calc_elf" "$sysroot/home/tests/CALC.ELF"

        # UPD
        upd_elf=build-docker/src/musl-tests/UPD.ELF
        test -f "$upd_elf"

        cp "$upd_elf" "$sysroot/home/tests/UPD.ELF"

        # Verify executables
        ls -lh "$sysroot/MUSL.ELF"
        ls -lh "$sysroot/home/tests/"

        # Calculate image size
        size_kib=$(du -sk "$sysroot" | cut -f1)
        file_count=$(find "$sysroot" -type f | wc -l)
        sectors=$((size_kib * 2 + file_count * 8 + 4096))

        if [ "$sectors" -lt 2880 ]; then
            sectors=2880
        fi

        echo "Image sectors: $sectors"

        # Create image
        rm -f "$image"

        dd if=/dev/zero \
            of="$image" \
            bs=512 \
            count="$sectors" \
            status=none

        # Format FAT
        mformat -i "$image" -T "$sectors" ::

        # Copy sysroot
        for file in "$sysroot"/* "$sysroot"/.[!.]* "$sysroot"/..?*; do
            [ -e "$file" ] || continue
            echo "Copying: $file"
            mcopy -s -o -i "$image" "$file" "::/"
        done

        # Verify FAT image
        mdir -i "$image" ::

        # Publish image
        mv -f "$image" storage.img

        test -f storage.img

        echo "================================"
        echo "ORTOS BUILD SUCCESSFUL"
        echo "================================"
        ls -lh storage.img
    ' 
}

test() {
    docker run --rm \
        -v "$PWD:/root/env" \
        -w /root/env \
        ort-build \
        sh -c 'x86_64-elf-g++'

}

tfftools() {
    docker run --rm \
        -v "$PWD:/root/env" \
        -w /root/env \
        ort-build \
        sh -c 'python3 tools/tff_to_bmp.py src/sysasset/font/tff/3270NerdFont-Regular.ttf include/custom/font.h'
}

imagetools() {
 docker run --rm \
        -v "$PWD:/root/env" \
        -w /root/env \
        ort-build \
        sh -c 'python3 tools/image_to_bmp.py src/sysasset/logo/logo.png include/custom/logo.h'
}

OSrun() {
    #OSdisk
    qemu-system-x86_64 -m 1G -snapshot -boot order=d \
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
#        ./start.sh muslbuild
#        ./start.sh musltest
#        ./orangetea.sh OSrun

case "${1:-}" in
    OSrm)   OSrm ;;
    OSbuild) OSbuild ;;
    muslbuild) muslbuild ;;
    musltest) musltest ;;
    OSrun)  OSrun ;;
    OSdisk) OSdisk ;;
    DObuild) DObuild ;;
    tfftools) tfftools ;;
    imagetools) imagetools ;;
    test) test ;;
    *)
        echo "Usage: $0 {OSdisk|OSrm|OSbuild|muslbuild|musltest|OSrun|DObuild|toolsbuild}"
        exit 1
        ;;
esac
