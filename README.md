# Ruffle Classic

A native C Flash-runtime project for RevisionOS on iPod Classic 6G/6.5G. This is a native implementation effort: it does not embed the Rust Ruffle player and it is not affiliated with Ruffle or Adobe.

**Honest status:** this update adds a much wider runtime foundation, but it is not yet a complete Ruffle-equivalent player and does not claim Candy Crush compatibility. AVM1 has an initial bytecode subset; AVM2 has an ABC structural parser and a deliberately small numeric bytecode interpreter. The renderer and player now include initial nested-sprite frame replay, lossless SWF bitmap decoding, and a partial vector/text path; this is still not a complete SWF display-list or ActionScript implementation.

## Target

- iPod Classic 6G / 6.5G with RevisionOS eApp runtime
- ARM926EJ-S, freestanding C
- Click Wheel controls
- 8 MiB eApp heap configured in the package build
- Bounded SWF input (the first player shell currently accepts files up to 4 MiB)

## Build

Use Linux or WSL with GNU make, Git, Python 3, and the Rockbox ARM GCC 9.5.0 toolchain (arm-elf-eabi-):

    ./build.sh

The script bootstraps the eApp SDK from https://github.com/aurelian-th/ipod-things. An existing SDK checkout can be selected with:

    SDK=/path/to/ipod-things/source/games/eapp-sdk ./build.sh

The package is created in build/ruffleclassic/. Install it under /Revision/Games/ruffleclassic/ with Homebrew enabled. Add your own legally obtained SWF as game.swf to the app package to test the player shell.

## New runtime code in this update

- **FWS/CWS/ZWS ingestion:** FWS validation, zlib/DEFLATE decoding for CWS with Adler-32 verification, and LZMA decoding for ZWS. Expansion is caller-buffered and has compressed-size/dictionary limits.
- **SWF parsing:** frame header, stage RECT, frame rate/count, bounded tag traversal and tag-family inventory.
- **AVM1 partial interpreter:** ActionPush, constant pools, arithmetic/logic, variables, string operations, stack helpers, conditional/unconditional branches, frame waits and timeline controls. Objects, functions, prototype chains, clip events and built-ins remain absent.
- **AVM2/ABC:** validates ABC pools, methods, classes, scripts, traits and method bodies; stores bytecode. The numeric interpreter adds locals, integer/uint pushes, conversions, arithmetic, bitwise operations and branches. It is not an AVM2 object/scope/class runtime.
- **Rendering and display list:** 16.16 transforms, scanline polygon fill, solid-fill DefineShape/2/3/4 paths, quadratic-edge approximation, lossless DefineBitsLossless/2 RGB/ARGB decoding, JPEG DefineBits/DefineBitsJPEG3 decoding and alpha blending, PlaceObject/PlaceObject2/basic PlaceObject3/RemoveObject/RemoveObject2, recursive nested DefineSprite frame replay, DefineButton/DefineButton2 state records, simple hit testing and click-wheel pointer activation.
- **Timeline/player:** 8.8 frame-rate accumulator, frame-range indexing, depth-sorted display list, basic frame replay, play/pause and frame stepping.
- **Audio:** decodes and plays DefineSound PCM (format 3), Flash ADPCM (format 1), and MP3 (format 2) through the eApp PCM sound API. It includes 8-bit PCM conversion and 5512 Hz resampling. Streaming audio and full SoundInfo looping/pan/volume semantics are not implemented.
- **Text/font fallback:** DefineFont2/3 glyph code-table mapping and DefineText/DefineText2 record parsing rendered through the SDK's built-in 5x7 font. Embedded glyph outlines, kerning, advanced layout and non-ASCII glyph rasterization are still unsupported.
- **Host tests:** FWS parsing, CWS/ZWS decompression, AVM1 arithmetic/branching, ABC/AVM2 numeric methods, nested sprite timelines, button click dispatch, PCM playback, fonts and lossless bitmap decode/render.

## Not yet complete

- SWF shape-style and edge-record decoding, gradients, bitmap fills, morph shapes, masks, filters and full display-list semantics
- complete button transition/action-condition handling, button filter/blend rendering, clip events, advanced PlaceObject3 filters/clip actions, masks, morphs, nested-sprite event semantics and full frame-script/timeline semantics
- full AVM1 compatibility (objects, prototypes, functions, scopes, with, constructors, built-ins, E4X and browser APIs)
- full AVM2 compatibility (objects, classes, inheritance, traits, namespaces, scope chain, multinames, method calls, exceptions, garbage collection and built-ins)
- embedded font glyph-outline rasterization, full DefineText layout, kerning, font metrics, CFF fonts and non-ASCII text rendering
- JPEG/PNG image decoding (lossless RGB/ARGB bitmaps are implemented)
- ADPCM, MP3 and streaming audio, plus full audio synchronization/looping/volume semantics
- video codecs, filters, blend modes, accessibility and networking APIs
- performance tuning and real hardware testing

Those parts are tightly coupled: a game cannot run merely because its SWF decompresses or its ABC file parses. Candy Crush Flash-era releases may use many of these systems. A legal game SWF and actual iPod testing are required before compatibility can be claimed.

## Tests

    make -C tests check

GitHub Actions runs the same portable host tests on pushes and pull requests.

## Third-party code

- Mark Adler's puff DEFLATE decoder: zlib license, notice retained in vendor/zlib/puff.h.
- Igor Pavlov's LZMA SDK decoder: public domain, upstream notice retained in vendor/lzma/LICENSE.md.

See THIRD_PARTY_NOTICES.md.

## License

Project code: GPL-3.0-only. Third-party source remains under its original license.
