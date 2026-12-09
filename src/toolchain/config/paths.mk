BUILD_DIR ?= $(TOOLCHAIN_DIR)/build
DOWNLOAD_DIR ?= $(BUILD_DIR)/downloads
SOURCES_DIR ?= $(BUILD_DIR)/src
BINUTILS_BUILD_DIR ?= $(BUILD_DIR)/binutils-build
GCC_BUILD_DIR ?= $(BUILD_DIR)/gcc-build
PREFIX ?= $(TOOLCHAIN_DIR)/cross
SYSROOT ?= $(TOOLCHAIN_DIR)/sysroot
JOBS ?= $(shell nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 1)
