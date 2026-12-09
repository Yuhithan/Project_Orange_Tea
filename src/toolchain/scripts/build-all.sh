#!/usr/bin/env bash

source "$(dirname "$0")/common.sh"

bash "$TOOLCHAIN_DIR/scripts/download.sh" all
bash "$TOOLCHAIN_DIR/scripts/build-binutils.sh"
bash "$TOOLCHAIN_DIR/scripts/build-gcc.sh"
