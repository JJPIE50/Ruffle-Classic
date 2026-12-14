# SPDX-License-Identifier: GPL-3.0-only
ID := ruffleclassic
NAME := Ruffle Classic
VERSION ?= 0.3.2
KIND ?= game
SOURCES := main.c \
    src/swf/swf.c src/swf/tags.c src/swf/decompress.c \
    src/avm1/avm1.c src/avm2/abc.c src/avm2/vm.c \
    src/render/render.c src/render/shape.c src/render/morph.c src/render/bitmap.c src/render/jpeg.c src/render/paint.c src/render/effects.c src/player/player.c src/runtime/timeline.c \
    src/audio/pcm.c src/audio/adpcm.c src/audio/mp3.c src/audio/stream.c src/audio/swf_stream.c src/text/text.c src/text/font.c \
    vendor/miniz/miniz_tinfl.c vendor/lzma/LzmaDec.c
ICON := icon.png
HEAP_KIB := 8192
SDK ?= .deps/ipod-things/source/games/eapp-sdk
CROSS_COMPILE ?= arm-elf-eabi-
EXTRA_CFLAGS += -Wno-misleading-indentation
include $(SDK)/eapp.mk
