TOOLCHAIN_DIR := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))

include $(TOOLCHAIN_DIR)/config/target.mk
include $(TOOLCHAIN_DIR)/config/versions.mk
include $(TOOLCHAIN_DIR)/config/paths.mk

export TOOLCHAIN_DIR TARGET CANONICAL_TARGET ARCH ABI
export BINUTILS_VERSION BINUTILS_SHA512 GCC_VERSION GCC_SHA512
export PREFIX SYSROOT BUILD_DIR DOWNLOAD_DIR SOURCES_DIR
export BINUTILS_BUILD_DIR GCC_BUILD_DIR JOBS

.PHONY: all download binutils gcc test info clean

all: gcc

download:
	@bash "$(TOOLCHAIN_DIR)/scripts/download.sh" all

binutils: download
	@bash "$(TOOLCHAIN_DIR)/scripts/build-binutils.sh"

gcc: binutils
	@bash "$(TOOLCHAIN_DIR)/scripts/build-gcc.sh"

test:
	@bash "$(TOOLCHAIN_DIR)/tests/run-tests.sh"

info:
	@printf '%s\n' \
	  "Target:             $(TARGET)" \
	  "Canonical target:   $(CANONICAL_TARGET)" \
	  "Architecture:       $(ARCH)" \
	  "ABI:                System V AMD64 ($(ABI))" \
	  "Binutils version:   $(BINUTILS_VERSION)" \
	  "GCC version:        $(GCC_VERSION)" \
	  "Install prefix:     $(PREFIX)" \
	  "Sysroot:            $(SYSROOT)" \
	  "Build directory:    $(BUILD_DIR)" \
	  "Parallel jobs:      $(JOBS)"

clean:
	@bash "$(TOOLCHAIN_DIR)/scripts/clean.sh"
