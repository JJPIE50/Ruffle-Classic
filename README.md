# Ruffle Classic

A native C Flash-player research port for RevisionOS on iPod Classic 6G/6.5G. This is a clean-room native runtime project; it does not embed Ruffle's Rust code.

**Status: early runtime foundation, not yet a playable general-purpose Flash player.** The current code validates FWS headers, parses the movie frame header and bounded SWF tag records, and inventories common tag families. It does not yet decompress CWS/ZWS, render shapes, execute ActionScript, or decode media.

## Target

- iPod Classic 6G / 6.5G running RevisionOS eApp runtime
- ARM926EJ-S, freestanding C, no Rust dependency
- Small bounded parsers suitable for constrained memory
- SWF parsing kept separate from the eApp UI
- No copyrighted SWF assets included

## Build

Linux or WSL with GNU make, Git, Python 3, and the Rockbox ARM GCC 9.5.0 toolchain (arm-elf-eabi-):

    ./build.sh

The script bootstraps the eApp SDK from https://github.com/aurelian-th/ipod-things. An existing SDK checkout can be selected with:

    SDK=/path/to/ipod-things/source/games/eapp-sdk ./build.sh

The package is generated in build/ruffleclassic/. Install the package folder under /Revision/Games/ruffleclassic/ with Homebrew enabled.

## Host tests

    make -C tests check

## Implemented

- [x] Native eApp shell and Click Wheel input
- [x] FWS/CWS/ZWS signature recognition and declared-length checks
- [x] FWS RECT, stage bounds, frame rate and frame count parsing
- [x] Bounded SWF tag-record traversal and End-tag validation
- [x] Inventory counters for common shape, bitmap, text, action, sound and sprite tags
- [x] Host-side parser test and GitHub Actions workflow

## Not implemented yet

- [ ] CWS zlib and ZWS LZMA decompression
- [ ] Shape records, fills, strokes, gradients, morphs and display list
- [ ] Bitmap decoding and text/font rendering
- [ ] Timeline, clips, buttons, masks and filters
- [ ] AVM1 ActionScript 1/2 virtual machine
- [ ] AVM2 ActionScript 3 / ABC virtual machine
- [ ] MP3/ADPCM/Speex audio and video codecs
- [ ] Input mapping, focus, timers and browser APIs
- [ ] Candy Crush SWF compatibility testing on hardware

A tag inventory is not equivalent to rendering or playback. Candy Crush-era Flash games depend on ActionScript, vector display lists, text, sound, timers and event semantics. Those runtime systems must be implemented and tested before such a game can run.

## Flash game files

Place a legally obtained SWF in the package's FILES list in the Makefile and configure its relative path in RUFFLE_DEFAULT_SWF in main.c. Do not commit commercial game files unless you have permission to redistribute them.

## License

Project code: GPL-3.0-only. See LICENSE. Ruffle is a separate upstream project; this repository is not affiliated with Ruffle or Adobe.
