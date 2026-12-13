# Ruffle Classic

A native C Flash-player research port for RevisionOS on iPod Classic 6G/6.5G.

**This is an early development scaffold, not yet a working Flash player.** The first milestone is a native eApp shell and a defensive SWF container/header reader. ActionScript execution, SWF tag interpretation, vector rendering, text, filters, and audio are not implemented yet.

## Target

- iPod Classic 6G / 6.5G
- RevisionOS eApp runtime
- Native ARM eApp package
- C implementation (no Rust runtime dependency)

## Build

Use Linux or WSL with GNU make, Git, Python 3, and the Rockbox ARM GCC 9.5.0 toolchain (arm-elf-eabi-). Then run:

    ./build.sh

The script fetches only the eApp SDK directory from the public ipod-things repository and builds the package. To use an SDK checkout already on disk:

    SDK=/path/to/ipod-things/source/games/eapp-sdk ./build.sh

To use a different cross-compiler prefix:

    CROSS_COMPILE=arm-none-eabi- ./build.sh

The resulting installable package folder is build/ruffleclassic/. Copy that folder to /Revision/Games/ruffleclassic/ on the iPod with Homebrew enabled. The package is not a signed Apple game.

## Current status

- [x] Native eApp entry point and Click Wheel input
- [x] SWF signature and declared-length validation
- [x] FWS (uncompressed) and CWS (zlib-compressed) container identification
- [ ] ZWS/LZMA decompression
- [ ] SWF tag stream parser
- [ ] Shape and bitmap display list
- [ ] AVM1 (ActionScript 1/2)
- [ ] AVM2 (ActionScript 3 / ABC)
- [ ] Text, fonts, filters and masks
- [ ] Sound and video
- [ ] Real-game compatibility testing

## Controls

- Click Wheel: move through the status screen
- Center: inspect the bundled SWF file, when one is supplied
- Menu: exit

## Flash game files

Place a legally obtained SWF file in the package's FILES list in the Makefile and add its relative path to RUFFLE_DEFAULT_SWF in main.c. Do not commit copyrighted game files unless you have permission to redistribute them.

## Architecture

src/swf handles the SWF container independently from the eApp UI. Future runtime modules will be added behind this boundary rather than importing Ruffle's Rust frontend.

## License

Project code: GPL-3.0-only. See LICENSE. Ruffle is a separate upstream project; this repository is a clean native reimplementation effort and is not affiliated with Ruffle or Adobe.
