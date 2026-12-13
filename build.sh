#!/usr/bin/env sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
cd "$ROOT"
SDK_DIR="${SDK:-$ROOT/.deps/ipod-things/source/games/eapp-sdk}"
CROSS_COMPILE="${CROSS_COMPILE:-arm-elf-eabi-}"
if [ ! -f "$SDK_DIR/eapp.mk" ]; then
    mkdir -p "$ROOT/.deps"
    if [ ! -d "$ROOT/.deps/ipod-things/.git" ]; then
        git clone --depth 1 --filter=blob:none --sparse https://github.com/aurelian-th/ipod-things.git "$ROOT/.deps/ipod-things"
    fi
    git -C "$ROOT/.deps/ipod-things" sparse-checkout set source/games/eapp-sdk
    SDK_DIR="$ROOT/.deps/ipod-things/source/games/eapp-sdk"
fi
make -f Makefile SDK="$SDK_DIR" CROSS_COMPILE="$CROSS_COMPILE" "$@"
