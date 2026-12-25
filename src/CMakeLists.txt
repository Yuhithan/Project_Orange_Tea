# ============================================================================
# ORTOS - Minimal Kernel Build
# ============================================================================

set(ORTOS_BUILD_DIR "${CMAKE_CURRENT_BINARY_DIR}/ortos-objects")

# ============================================================================
# Build tools
# ============================================================================

find_program(ORTOS_C_COMPILER NAMES x86_64-elf-gcc gcc)
find_program(ORTOS_CPP_COMPILER NAMES x86_64-elf-g++ g++)
find_program(ORTOS_LINKER NAMES x86_64-elf-ld ld)
find_program(ORTOS_ASSEMBLER NAMES nasm)
find_program(GRUB_MKRESCUE NAMES grub-mkrescue)
find_program(ORTOS_MAKE_EXECUTABLE NAMES gmake make)

if(NOT ORTOS_C_COMPILER)
    message(FATAL_ERROR "A C compiler is required.")
endif()

if(NOT ORTOS_LINKER)
    message(FATAL_ERROR "A linker is required.")
endif()

if(NOT ORTOS_ASSEMBLER)
    message(FATAL_ERROR "NASM is required.")
endif()

if(NOT ORTOS_MAKE_EXECUTABLE)
    message(FATAL_ERROR "GNU make is required for the musl target.")
endif()

if(NOT ORTOS_CPP_COMPILER)
    message(FATAL_ERROR "CPP COMPILER is required.")
endif()

# ============================================================================
# Validate required directories
# ============================================================================

foreach(required_var ORTOS_SOURCE_DIR ORTOS_INCLUDE_DIR ORTOS_TARGET_DIR)
    if(NOT DEFINED ${required_var})
        message(FATAL_ERROR "${required_var} is not defined.")
    endif()
endforeach()

# ============================================================================
# Architecture
# ============================================================================

set(ORTOS_BOOT_ARCH x86_64)
option(ORTOS_ENABLE_MEMORY_TESTS "Run Phase 1 memory tests during boot" OFF)
option(ORTOS_ENABLE_MUSL_TESTS "Run the musl smoke ELF during boot" OFF)
# Keep input tracing available for bring-up, but quiet in normal builds.
option(ORTOS_ENABLE_INPUT_DEBUG "Log keyboard-to-userspace input events" OFF)
set(ORTOS_MUSL_SOURCE_DIR "${ORTOS_SOURCE_DIR}/libc/musl")
set(ORTOS_MUSL_BUILD_DIR "${CMAKE_CURRENT_BINARY_DIR}/musl-build")
set(ORTOS_MUSL_SYSROOT "${CMAKE_CURRENT_BINARY_DIR}/musl-sysroot")
set(ORTOS_RUNTIME_SYSROOT "${CMAKE_CURRENT_BINARY_DIR}/sysroot")
set(ORTOS_SHELL_ELF "${CMAKE_CURRENT_BINARY_DIR}/bin/shell.elf")
set(ORTOS_SHELL_DEBUG_FLAGS)
if(ORTOS_ENABLE_INPUT_DEBUG)
    list(APPEND ORTOS_SHELL_DEBUG_FLAGS -DORTOS_ENABLE_INPUT_DEBUG)
endif()
set(ORTOS_KERNEL_BIN "${CMAKE_CURRENT_BINARY_DIR}/../kernel.bin")
set(ORTOS_MUSL_AR "ar" CACHE STRING "Archive tool used to build musl")
set(ORTOS_MUSL_RANLIB "ranlib" CACHE STRING "Ranlib tool used to build musl")

find_package(Python3 REQUIRED COMPONENTS Interpreter)

add_executable(ortos_sysroot_builder EXCLUDE_FROM_ALL
    "${CMAKE_CURRENT_SOURCE_DIR}/sysroot/sysroot.c"
)

add_custom_target(ortos_sysroot
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "${ORTOS_RUNTIME_SYSROOT}"
    COMMAND "$<TARGET_FILE:ortos_sysroot_builder>" "${ORTOS_RUNTIME_SYSROOT}"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/../storage"
            "${ORTOS_RUNTIME_SYSROOT}"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
            "${ORTOS_MUSL_SYSROOT}/usr/include"
            "${ORTOS_RUNTIME_SYSROOT}/usr/include"
    COMMAND "${CMAKE_COMMAND}" -E copy_directory
            "${ORTOS_MUSL_SYSROOT}/usr/lib"
            "${ORTOS_RUNTIME_SYSROOT}/usr/lib"
    COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${ORTOS_RUNTIME_SYSROOT}/bin"
    COMMAND "${CMAKE_COMMAND}" -E copy
            "${ORTOS_SHELL_ELF}"
            "${ORTOS_RUNTIME_SYSROOT}/bin/shell.elf"
    COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${ORTOS_RUNTIME_SYSROOT}/boot"
    COMMAND "${CMAKE_COMMAND}" -E copy
            "${ORTOS_KERNEL_BIN}"
            "${ORTOS_RUNTIME_SYSROOT}/boot/kernel.bin"
    DEPENDS ortos_musl
    COMMENT "Creating ORTos runtime sysroot"
    VERBATIM
)
add_dependencies(ortos_sysroot ortos_sysroot_builder ortos_shell)

file(GLOB_RECURSE ORTOS_MUSL_INPUTS CONFIGURE_DEPENDS
    "${ORTOS_MUSL_SOURCE_DIR}/*"
    "${ORTOS_SOURCE_DIR}/libc/ortos/*"
)
set(ORTOS_MUSL_STAMP "${ORTOS_MUSL_BUILD_DIR}/ortos-musl.stamp")

add_custom_command(
    OUTPUT "${ORTOS_MUSL_STAMP}"
    COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/prepare_ortos_musl.py"
            --source "${ORTOS_MUSL_SOURCE_DIR}"
            --destination "${ORTOS_MUSL_BUILD_DIR}"
            --overlay "${ORTOS_SOURCE_DIR}/libc/ortos"

    COMMAND "${CMAKE_COMMAND}" -E env
            "CC=${ORTOS_C_COMPILER}"
            "AR=${ORTOS_MUSL_AR}"
            "RANLIB=${ORTOS_MUSL_RANLIB}"
            "CFLAGS=-fno-stack-protector"
            "${CMAKE_COMMAND}" -E chdir "${ORTOS_MUSL_BUILD_DIR}"
            "${ORTOS_MUSL_BUILD_DIR}/configure"
            --target=x86_64-elf
            --prefix=/usr
            --syslibdir=/lib
            --disable-shared

    COMMAND "${CMAKE_COMMAND}" -E env --unset=MAKEFLAGS
            "${CMAKE_COMMAND}" -E chdir "${ORTOS_MUSL_BUILD_DIR}"
            "${ORTOS_MAKE_EXECUTABLE}" -j2
    COMMAND "${CMAKE_COMMAND}" -E env --unset=MAKEFLAGS
            "${CMAKE_COMMAND}" -E chdir "${ORTOS_MUSL_BUILD_DIR}"
            "${ORTOS_MAKE_EXECUTABLE}" install
            "DESTDIR=${ORTOS_MUSL_SYSROOT}"
    COMMAND "${CMAKE_COMMAND}" -E touch "${ORTOS_MUSL_STAMP}"

    BYPRODUCTS
        "${ORTOS_MUSL_SYSROOT}/usr/lib/libc.a"
        "${ORTOS_MUSL_SYSROOT}/usr/lib/crt1.o"
        "${ORTOS_MUSL_SYSROOT}/usr/lib/crti.o"
        "${ORTOS_MUSL_SYSROOT}/usr/lib/crtn.o"
        "${ORTOS_MUSL_SYSROOT}/usr/include/stdio.h"

    DEPENDS
        ${ORTOS_MUSL_INPUTS}
        "${CMAKE_CURRENT_SOURCE_DIR}/../tools/prepare_ortos_musl.py"

    COMMENT "Building static x86_64 musl for ORTos"
    VERBATIM
)
add_custom_target(ortos_musl DEPENDS "${ORTOS_MUSL_STAMP}")

set(ORTOS_MUSL_SMOKE_ELF
    "${CMAKE_CURRENT_BINARY_DIR}/musl-tests/MUSL.ELF"
)
add_custom_command(
    OUTPUT "${ORTOS_MUSL_SMOKE_ELF}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${CMAKE_CURRENT_BINARY_DIR}/musl-tests"
    COMMAND "${ORTOS_C_COMPILER}"
            -m64
            -static
            -no-pie
            -nostdlib
            -Wl,-Ttext-segment=0x08000000
            -Wl,-e,_start
            -Wl,-z,noexecstack
            "-I${ORTOS_MUSL_SYSROOT}/usr/include"
            "${ORTOS_MUSL_SYSROOT}/usr/lib/crt1.o"
            "${ORTOS_MUSL_SYSROOT}/usr/lib/crti.o"
            "${ORTOS_SOURCE_DIR}/userspace/tests/musl_smoke.c"
            "-L${ORTOS_MUSL_SYSROOT}/usr/lib"
            -lc
            -lgcc
            "${ORTOS_MUSL_SYSROOT}/usr/lib/crtn.o"
            -o "${ORTOS_MUSL_SMOKE_ELF}"
    DEPENDS
        "${ORTOS_SOURCE_DIR}/userspace/tests/musl_smoke.c"
        "${ORTOS_MUSL_SYSROOT}/usr/include/stdio.h"
        "${ORTOS_MUSL_SYSROOT}/usr/lib/crt1.o"
        "${ORTOS_MUSL_SYSROOT}/usr/lib/crti.o"
        "${ORTOS_MUSL_SYSROOT}/usr/lib/libc.a"
        "${ORTOS_MUSL_SYSROOT}/usr/lib/crtn.o"
    VERBATIM
)
add_custom_target(ortos_musl_smoke DEPENDS "${ORTOS_MUSL_SMOKE_ELF}")
add_dependencies(ortos_musl_smoke ortos_musl)

set(ORTOS_CALC_ELF
    "${CMAKE_CURRENT_BINARY_DIR}/musl-tests/CALC.ELF"
)
set(ORTOS_UPD_ELF
    "${CMAKE_CURRENT_BINARY_DIR}/musl-tests/UPD.ELF"
)
add_custom_command(
    OUTPUT "${ORTOS_CALC_ELF}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${CMAKE_CURRENT_BINARY_DIR}/musl-tests"
    COMMAND "${ORTOS_C_COMPILER}"
            -m64
            -static
            -no-pie
            -nostdlib
            -Wl,-Ttext-segment=0x08000000
            -Wl,-e,_start
            -Wl,-z,noexecstack
            "-I${ORTOS_MUSL_SYSROOT}/usr/include"
            "${ORTOS_MUSL_SYSROOT}/usr/lib/crt1.o"
            "${ORTOS_MUSL_SYSROOT}/usr/lib/crti.o"
            "${CMAKE_CURRENT_SOURCE_DIR}/../storage/home/tests/calc.c"
            "-L${ORTOS_MUSL_SYSROOT}/usr/lib"
            -lc
            -lgcc
            "${ORTOS_MUSL_SYSROOT}/usr/lib/crtn.o"
            -o "${ORTOS_CALC_ELF}"
    DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/../storage/home/tests/calc.c"
        "${ORTOS_MUSL_SYSROOT}/usr/include/stdio.h"
        "${ORTOS_MUSL_SYSROOT}/usr/lib/crt1.o"
        "${ORTOS_MUSL_SYSROOT}/usr/lib/crti.o"
        "${ORTOS_MUSL_SYSROOT}/usr/lib/libc.a"
        "${ORTOS_MUSL_SYSROOT}/usr/lib/crtn.o"
    VERBATIM
)
add_custom_target(ortos_calc DEPENDS "${ORTOS_CALC_ELF}")
add_dependencies(ortos_calc ortos_musl)

add_custom_command(
    OUTPUT "${ORTOS_UPD_ELF}"

    COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${CMAKE_CURRENT_BINARY_DIR}/musl-tests"

    COMMAND "${ORTOS_C_COMPILER}"
            -m64
            -static
            -no-pie
            -nostdlib
            -Wl,-Ttext-segment=0x08000000
            -Wl,-e,_start
            -Wl,-z,noexecstack
            "-I${ORTOS_MUSL_SYSROOT}/usr/include"
            "${ORTOS_MUSL_SYSROOT}/usr/lib/crt1.o"
            "${ORTOS_MUSL_SYSROOT}/usr/lib/crti.o"
            "${CMAKE_CURRENT_SOURCE_DIR}/../storage/home/tests/upd.c"
            "-L${ORTOS_MUSL_SYSROOT}/usr/lib"
            -lc
            -lgcc
            "${ORTOS_MUSL_SYSROOT}/usr/lib/crtn.o"
            -o "${ORTOS_UPD_ELF}"

    DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/../storage/home/tests/upd.c"
        "${ORTOS_MUSL_SYSROOT}/usr/include/stdio.h"
        "${ORTOS_MUSL_SYSROOT}/usr/lib/crt1.o"
        "${ORTOS_MUSL_SYSROOT}/usr/lib/crti.o"
        "${ORTOS_MUSL_SYSROOT}/usr/lib/libc.a"
        "${ORTOS_MUSL_SYSROOT}/usr/lib/crtn.o"

    VERBATIM
)

add_custom_target(ortos_upd DEPENDS "${ORTOS_UPD_ELF}")
add_dependencies(ortos_upd ortos_musl)

add_custom_command(
    OUTPUT "${ORTOS_SHELL_ELF}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory
            "${CMAKE_CURRENT_BINARY_DIR}/bin"
    COMMAND "${ORTOS_C_COMPILER}"
            -m64
            -static
            -no-pie
            -nostdlib
            -Wl,-Ttext-segment=0x08000000
            -Wl,-e,_start
            -Wl,-z,noexecstack
            "-I${ORTOS_MUSL_SYSROOT}/usr/include"
            "${ORTOS_MUSL_SYSROOT}/usr/lib/crt1.o"
            "${ORTOS_MUSL_SYSROOT}/usr/lib/crti.o"
            "${CMAKE_CURRENT_SOURCE_DIR}/userland/shell/shell.c"
            ${ORTOS_SHELL_DEBUG_FLAGS}
            "-L${ORTOS_MUSL_SYSROOT}/usr/lib"
            -lc
            -lgcc
            "${ORTOS_MUSL_SYSROOT}/usr/lib/crtn.o"
            -o "${ORTOS_SHELL_ELF}"
    DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/userland/shell/shell.c"
        "${ORTOS_MUSL_SYSROOT}/usr/include/stdio.h"
        "${ORTOS_MUSL_SYSROOT}/usr/lib/crt1.o"
        "${ORTOS_MUSL_SYSROOT}/usr/lib/crti.o"
        "${ORTOS_MUSL_SYSROOT}/usr/lib/libc.a"
        "${ORTOS_MUSL_SYSROOT}/usr/lib/crtn.o"
    VERBATIM
)
add_custom_target(ortos_shell DEPENDS "${ORTOS_SHELL_ELF}")
add_dependencies(ortos_shell ortos_musl)

# ============================================================================
# Kernel C sources
# ============================================================================

file(GLOB ORTOS_INTERRUPT_SOURCES CONFIGURE_DEPENDS
    "${ORTOS_SOURCE_DIR}/arch/${ORTOS_BOOT_ARCH}/interrupts/*.c"
)

set(ORTOS_KERNEL_C_SOURCES
    ${ORTOS_INTERRUPT_SOURCES}

    "${ORTOS_SOURCE_DIR}/drivers/printf.c"
    "${ORTOS_SOURCE_DIR}/drivers/gdt.c"
    "${ORTOS_SOURCE_DIR}/kernel/main.c"
    "${ORTOS_SOURCE_DIR}/kernel/memory/memory.c"
    "${ORTOS_SOURCE_DIR}/kernel/exec/address_space.c"
    "${ORTOS_SOURCE_DIR}/kernel/exec/execute.c"
    "${ORTOS_SOURCE_DIR}/kernel/exec/elf.c"
    "${ORTOS_SOURCE_DIR}/kernel/exec/loader.c"
    "${ORTOS_SOURCE_DIR}/arch/${ORTOS_BOOT_ARCH}/syscall/syscall_init.c"
    #"${ORTOS_SOURCE_DIR}/userland/shell/shell.c"
    #"${ORTOS_SOURCE_DIR}/userland/shell/string.c"
    #"${ORTOS_SOURCE_DIR}/userland/shell/batch.c"
    #"${ORTOS_SOURCE_DIR}/userland/shell/readDisk.c"
    #"${ORTOS_SOURCE_DIR}/drivers/disk.c"
    "${ORTOS_SOURCE_DIR}/drivers/port.c"
    "${ORTOS_SOURCE_DIR}/drivers/rtc.c"
    "${ORTOS_SOURCE_DIR}/drivers/pic.c"
    "${ORTOS_SOURCE_DIR}/drivers/idt.c"
    "${ORTOS_SOURCE_DIR}/drivers/ps2.c"
    "${ORTOS_SOURCE_DIR}/drivers/keyboard/keyboard.c"
    "${ORTOS_SOURCE_DIR}/drivers/framebuffer.c"
    "${ORTOS_SOURCE_DIR}/custom/boot.c"
    "${ORTOS_SOURCE_DIR}/custom/text.c"
    "${ORTOS_SOURCE_DIR}/fat/disk.c"
    "${ORTOS_SOURCE_DIR}/fat/fat.c"
    "${ORTOS_SOURCE_DIR}/fat/storage.c"
)

if(ORTOS_ENABLE_MEMORY_TESTS)
    list(APPEND ORTOS_KERNEL_C_SOURCES
        "${ORTOS_SOURCE_DIR}/kernel/memory/memory_test.c"
    )
endif()

# ============================================================================
# Validate source files
# ============================================================================

foreach(source IN LISTS ORTOS_KERNEL_C_SOURCES)
    if(NOT EXISTS "${source}")
        message(FATAL_ERROR "Required source file not found: ${source}")
    endif()
endforeach()

# ============================================================================
# Kernel headers
# ============================================================================

file(GLOB_RECURSE ORTOS_KERNEL_HEADERS CONFIGURE_DEPENDS
    "${ORTOS_INCLUDE_DIR}/core/*.h"
    "${ORTOS_INCLUDE_DIR}/drivers/*.h"
    "${ORTOS_INCLUDE_DIR}/exec/*.h"
    "${ORTOS_INCLUDE_DIR}/syscall/diet/*.h"
    "${ORTOS_INCLUDE_DIR}/apps/shell/*.h"
    "${ORTOS_INCLUDE_DIR}/${ORTOS_BOOT_ARCH}/*.h"
    "${ORTOS_INCLUDE_DIR}/custom/text.h"
    "${ORTOS_INCLUDE_DIR}/custom/font.h"
    "${ORTOS_INCLUDE_DIR}/custom/boot.h"
    "${ORTOS_INCLUDE_DIR}/custom/logo.h"
    "${ORTOS_INCLUDE_DIR}/fat/*.h"
)

# ============================================================================
# Boot assembly
# ============================================================================

set(ORTOS_BOOT_ASM_SOURCES
    "${ORTOS_SOURCE_DIR}/arch/${ORTOS_BOOT_ARCH}/boot/header.asm"
    "${ORTOS_SOURCE_DIR}/arch/${ORTOS_BOOT_ARCH}/boot/interrupts.asm"
    "${ORTOS_SOURCE_DIR}/arch/${ORTOS_BOOT_ARCH}/boot/main.asm"
    "${ORTOS_SOURCE_DIR}/arch/${ORTOS_BOOT_ARCH}/boot/main64.asm"
    "${ORTOS_SOURCE_DIR}/arch/${ORTOS_BOOT_ARCH}/boot/x86_64.asm"
    #"${ORTOS_SOURCE_DIR}/arch/${ORTOS_BOOT_ARCH}/fs/ntfs.asm"
    "${ORTOS_SOURCE_DIR}/arch/${ORTOS_BOOT_ARCH}/port.asm"
    "${ORTOS_SOURCE_DIR}/arch/${ORTOS_BOOT_ARCH}/user_exec.asm"
    "${ORTOS_SOURCE_DIR}/arch/${ORTOS_BOOT_ARCH}/syscall/sys_entry.asm"
    "${ORTOS_SOURCE_DIR}/arch/${ORTOS_BOOT_ARCH}/idt_.asm"
)

foreach(source IN LISTS ORTOS_BOOT_ASM_SOURCES)
    if(NOT EXISTS "${source}")
        message(FATAL_ERROR "Required boot file not found: ${source}")
    endif()
endforeach()

# ============================================================================
# Compiler flags
# ============================================================================

set(ORTOS_C_FLAGS
    -ffreestanding
    -m64
    -fno-pie
    -fno-stack-protector
    -mno-red-zone
    -Wall
    -Wextra
    -Werror
)

if(ORTOS_ENABLE_MEMORY_TESTS)
    list(APPEND ORTOS_C_FLAGS -DORTOS_ENABLE_MEMORY_TESTS)
endif()
if(ORTOS_ENABLE_MUSL_TESTS)
    list(APPEND ORTOS_C_FLAGS -DORTOS_ENABLE_MUSL_TESTS)
endif()
if(ORTOS_ENABLE_INPUT_DEBUG)
    list(APPEND ORTOS_C_FLAGS -DORTOS_ENABLE_INPUT_DEBUG)
endif()

# ============================================================================
# Kernel C objects / Core
# ============================================================================

set(ORTOS_KERNEL_OBJECTS)

foreach(source IN LISTS ORTOS_KERNEL_C_SOURCES)

    get_filename_component(name "${source}" NAME_WE)
    string(MD5 source_id "${source}")

    set(object "${ORTOS_BUILD_DIR}/${name}_${source_id}.o")

    add_custom_command(
        OUTPUT "${object}"

        COMMAND "${CMAKE_COMMAND}" -E make_directory
                "${ORTOS_BUILD_DIR}"

        COMMAND "${ORTOS_C_COMPILER}"
                ${ORTOS_C_FLAGS}
                -c "${source}"
                -o "${object}"
                "-I${ORTOS_INCLUDE_DIR}"

        DEPENDS
            "${source}"
            ${ORTOS_KERNEL_HEADERS}

        VERBATIM
    )

    list(APPEND ORTOS_KERNEL_OBJECTS "${object}")

endforeach()

# ============================================================================
# Boot objects
# ============================================================================

set(ORTOS_BOOT_OBJECTS)

foreach(source IN LISTS ORTOS_BOOT_ASM_SOURCES)

    get_filename_component(name "${source}" NAME_WE)
    string(MD5 source_id "${source}")

    set(object "${ORTOS_BUILD_DIR}/boot_${name}_${source_id}.o")

    add_custom_command(
        OUTPUT "${object}"

        COMMAND "${CMAKE_COMMAND}" -E make_directory
                "${ORTOS_BUILD_DIR}"

        COMMAND "${ORTOS_ASSEMBLER}"
                -f elf64
                "${source}"
                -o "${object}"

        DEPENDS "${source}"

        VERBATIM
    )

    list(APPEND ORTOS_BOOT_OBJECTS "${object}")

endforeach()

# ============================================================================
# Kernel binary
# ============================================================================

add_custom_command(
    OUTPUT "${ORTOS_KERNEL_BIN}"

    COMMAND "${ORTOS_LINKER}"
            -n
            -o "${ORTOS_KERNEL_BIN}"
            -T "${ORTOS_TARGET_DIR}/linker.ld"
            ${ORTOS_KERNEL_OBJECTS}
            ${ORTOS_BOOT_OBJECTS}

    DEPENDS
        ${ORTOS_KERNEL_OBJECTS}
        ${ORTOS_BOOT_OBJECTS}
        "${ORTOS_TARGET_DIR}/linker.ld"

    VERBATIM
)

add_custom_target(
    ortos_kernel ALL
    DEPENDS "${ORTOS_KERNEL_BIN}"
)
add_dependencies(ortos_sysroot ortos_kernel)

# ============================================================================
# Bootable ISO
# ============================================================================

if(GRUB_MKRESCUE)

    set(ORTOS_ISO_ROOT "${CMAKE_CURRENT_BINARY_DIR}/iso")
    set(ORTOS_ISO "${CMAKE_CURRENT_BINARY_DIR}/../OrangeteaOS.iso")

    file(MAKE_DIRECTORY "${ORTOS_ISO_ROOT}/boot/grub")

    configure_file(
        "${ORTOS_TARGET_DIR}/iso/boot/grub/grub.cfg"
        "${ORTOS_ISO_ROOT}/boot/grub/grub.cfg"
        COPYONLY
    )

    add_custom_command(
        OUTPUT "${ORTOS_ISO}"

        COMMAND "${CMAKE_COMMAND}" -E make_directory
                "${ORTOS_ISO_ROOT}/boot"

        COMMAND "${CMAKE_COMMAND}" -E copy
                "${ORTOS_KERNEL_BIN}"
                "${ORTOS_ISO_ROOT}/boot/kernel.bin"

        COMMAND "${GRUB_MKRESCUE}"
                -o "${ORTOS_ISO}"
                "${ORTOS_ISO_ROOT}"

        DEPENDS
            ortos_kernel
            "${ORTOS_TARGET_DIR}/iso/boot/grub/grub.cfg"

        VERBATIM
    )

    add_custom_target(
        orangetea_iso ALL
        DEPENDS "${ORTOS_ISO}"
    )

    # ========================================================================
    # Run OS
    # ========================================================================

    add_custom_target(
        run_os

        COMMAND sh
                "${CMAKE_CURRENT_SOURCE_DIR}/../tools/run_os.sh"
                "${ORTOS_ISO}"

        DEPENDS orangetea_iso

        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/.."

        USES_TERMINAL
    )

else()

    message(WARNING
        "grub-mkrescue was not found. ISO target is unavailable."
    )

endif()

# ============================================================================
# Build summary
# ============================================================================

message(STATUS "ORTOS minimal kernel configuration")
message(STATUS "Architecture: ${ORTOS_BOOT_ARCH}")
message(STATUS "C compiler: ${ORTOS_C_COMPILER}")
message(STATUS "Assembler: ${ORTOS_ASSEMBLER}")
message(STATUS "Kernel C files: ${ORTOS_KERNEL_C_SOURCES}")
message(STATUS "Framebuffer: 1280x720x32")
message(STATUS "Display: Linear graphics")
