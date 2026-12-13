# SPDX-License-Identifier: GPL-3.0-only
ID := ruffleclassic
NAME := Ruffle Classic
VERSION ?= 0.1.0
KIND ?= game
SOURCES := main.c src/swf/swf.c
ICON := icon.png
HEAP_KIB := 2048

SDK ?= .deps/ipod-things/source/games/eapp-sdk
CROSS_COMPILE ?= arm-elf-eabi-

include $(SDK)/eapp.mk
