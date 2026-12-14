# Ruffle Classic

A native C Flash-runtime project for RevisionOS on iPod Classic 6G/6.5G. This is a native implementation effort: it does not embed the Rust Ruffle player and it is not affiliated with Ruffle or Adobe.

**Honest status:** this is an evolving SWF/ActionScript runtime, not a complete Flash Player or Ruffle-equivalent engine. The project adds individually testable compatibility components; support for those primitives does not imply that every matching SWF tag or ActionScript API is wired through the player.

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

## Runtime components

- **SWF ingestion:** FWS validation, zlib/DEFLATE decoding for CWS with Adler-32 verification, and LZMA decoding for ZWS. Expansion is caller-buffered and compressed-size/dictionary limits are enforced.
- **SWF parser:** frame header, stage RECT, frame rate/count, bounded tag traversal and tag-family inventory.
- **AVM1:** an expanded ActionScript 1/2 subset with stack operations, arithmetic/bitwise logic, variables, strings, bounded arrays/objects and member access, named DefineFunction/basic DefineFunction2, parameter/local scopes and returns, plus host built-ins for trace, elapsed-time getTimer, random, parseInt/parseFloat, Number/String/Boolean/isNaN/isFinite, selected Math methods, and player-tick-driven setInterval/clearInterval/setTimeout/clearTimeout callbacks. Function2 register semantics, closures, prototypes, display-object bindings and most built-ins remain incomplete.
- **AVM2/ABC:** validates ABC pools, methods, classes, scripts, traits and method bodies; preserves bounded integer, unsigned, double and string constants; and runs a bounded typed-value subset with locals, strings, arrays, plain objects and named property/slot access, basic array/string methods, numeric coercion, arithmetic, bitwise operations, comparisons, conditional branches, lookup switches and returns. The VM still does not implement full multiname/namespace semantics, class and trait construction, exception handling, garbage collection or the Flash Player built-in object model. It now executes bounded script initializers, `newfunction`, `call`, `callstatic`, and function-valued `callproperty` calls into a shared global object, core globals (`Number`, `String`, `Boolean`, `parseInt`, `parseFloat`, `isNaN`, `isFinite`, `trace`) and a basic `Math` object, string/number/boolean coercions, XML escape conversion, type tests, and integer arithmetic opcodes.
- **Display list and shapes:** 16.16 transforms, scanline polygon fill, solid and gradient/bitmap DefineShape/2/3/4 fills, quadratic-edge approximation, lossless DefineBitsLossless/2 RGB/ARGB decoding, JPEG DefineBits/DefineBitsJPEG3 decoding, PlaceObject/2/basic PlaceObject3/RemoveObject/2, nested DefineSprite replay, basic DefineButton/2 hit testing and transition handling, and bounded PlaceObject2/3 clip-action parsing/dispatch for initialize, construct, load, enterFrame, unload, mouse, keyboard and button-related events. Button drag semantics and full state conditions remain partial.
- **Paint:** the SWF Shape1/2/3/4 parser binds solid, linear/radial/focal gradient and bitmap fill records to polygon rendering. Paint sampling supports gradient stops with pad/repeat/reflect spread and transformed nearest-neighbor bitmap patterns. Alpha, advanced interpolation and some line-style variants are not fully supported.
- **Effects, masks and filters:** PlaceObject3 BlurFilter, DropShadowFilter, GlowFilter and ColorMatrixFilter are parsed and applied through offscreen rendering, alpha-aware blur, color tinting and compositing. DropShadow offsets are transformed through the display matrix. Other SWF filter records are parsed/skipped but are not yet rendered. Inner/knockout behavior remains approximate. Root `clipDepth` now renders actual mask characters into an alpha plane and clips following depths against their rasterized shape (binary alpha at current renderer precision); nested-mask isolation is still partial. DefineMorphShape/2 playback handles paired straight/quadratic edge topology and solid-color interpolation from PlaceObject ratio; morph gradients, bitmap fills and line-style interpolation remain incomplete.
- **Text/fonts:** DefineFont2/3 glyph offset tables and code mappings are parsed; embedded glyph outline edges and curves are rasterized for DefineText/DefineText2 records, with a built-in 5x7 fallback. Full metrics, kerning, advanced layout, CSM text settings, edit text and complete Unicode handling remain outstanding.
- **Audio:** decodes DefineSound PCM (format 3), Flash ADPCM (format 1) and MP3 (format 2). A bounded interleaved PCM ring queue supports frame-aligned producer/consumer streaming, wraparound and underrun accounting; SoundStreamHead/Head2 and SoundStreamBlock decoders can decode PCM, ADPCM and MP3 blocks into that queue. The player now collects SoundStreamHead/Head2 and SoundStreamBlock tags across movie frames, decodes PCM/ADPCM/MP3 blocks and submits the combined PCM stream to the eApp sound engine. The current implementation pre-decodes a bounded 2 MiB stream buffer at load time; it is not a live low-latency decoder and is not yet synchronized to frame-clock drift.
- **Timeline/input:** 8.8 frame-rate accumulator, root frame indexing, basic display-list replay, play/pause and click-wheel pointer/button dispatch.
- **Tests:** host-side coverage for SWF ingestion/decompression, AVM1 stack/functions/strings/arrays/timers, ABC/AVM2 values/objects/calls/script startup/global APIs, player timelines/buttons/stream audio, rendered MorphShape and clipDepth masks, PlaceObject3 Blur/DropShadow/Glow/ColorMatrix filters, image decoding, PCM/ADPCM/MP3, gradient sampling and the audio ring queue.

## Remaining compatibility work

A complete player still needs full AVM1 and AVM2 virtual machines and AS2/AS3 host object models; full font metrics/layout; all MorphShape styles and arbitrary path masks; the remaining SWF filters and blend modes; full Button2/clip-event semantics; real-time clock-synchronized streaming audio; and broad Flash APIs such as Display, Events, Text, NetConnection/URLLoader, LocalConnection, SharedObject, timers, stage, security and browser integration. Existing subsets do not provide full Flash Player compatibility.

Candy Crush compatibility is unverified. A legally obtained game SWF and real RevisionOS/iPod testing are required before claiming that a particular release runs.

## Tests

    make -C tests check

GitHub Actions runs the same portable host tests on pushes and pull requests.

## Third-party code

- Igor Pavlov's LZMA SDK decoder: public domain, upstream notice retained in vendor/lzma/LICENSE.md.
- miniz, minimp3 and stb_image are vendored under their upstream licenses; see per-library notices and THIRD_PARTY_NOTICES.md.

## License

Project code: GPL-3.0-only. Third-party source remains under its original license.
