CC ?= cc
CFLAGS ?= -std=c99 -O2 -Wall -Wextra -Werror -Wno-misleading-indentation
COMMON := ../src/swf/swf.c ../src/swf/tags.c
DECOMP := ../src/swf/decompress.c ../vendor/miniz/miniz_tinfl.c ../vendor/lzma/LzmaDec.c
STUBS := stubs/eapp_draw.c
PLAYER := ../src/player/player.c ../src/render/shape.c ../src/render/morph.c ../src/render/bitmap.c ../src/render/jpeg.c ../src/render/paint.c ../src/render/effects.c ../src/render/render.c ../src/swf/swf.c ../src/swf/tags.c ../src/avm1/avm1.c ../src/avm2/abc.c ../src/avm2/vm.c ../src/runtime/timeline.c ../src/audio/pcm.c ../src/audio/adpcm.c ../src/audio/mp3.c ../src/audio/stream.c ../src/audio/swf_stream.c ../src/text/font.c ../vendor/miniz/miniz_tinfl.c $(STUBS)
all: test_swf test_decompress test_avm1 test_abc test_morph test_player_morph test_player test_pcm test_font test_bitmap test_adpcm test_mp3 test_jpeg test_paint test_effects test_stream test_swf_stream
test_swf: test_swf.c $(COMMON)
	$(CC) $(CFLAGS) -o $@ $^
test_decompress: test_decompress.c $(COMMON) $(DECOMP)
	$(CC) $(CFLAGS) -o $@ $^
test_avm1: test_avm1.c ../src/avm1/avm1.c
	$(CC) $(CFLAGS) -o $@ $^
test_abc: test_abc.c ../src/avm2/abc.c ../src/avm2/vm.c
	$(CC) $(CFLAGS) -o $@ $^
test_morph: test_morph.c ../src/render/morph.c ../src/render/render.c $(STUBS)
	$(CC) $(CFLAGS) -Istubs -o $@ $^
test_player_morph: test_player_morph.c $(PLAYER)
	$(CC) $(CFLAGS) -Istubs -o $@ $^
test_player: test_player.c $(PLAYER)
	$(CC) $(CFLAGS) -Istubs -o $@ $^
test_pcm: test_pcm.c ../src/audio/pcm.c
	$(CC) $(CFLAGS) -o $@ $^
test_font: test_font.c ../src/text/font.c ../src/render/render.c $(STUBS)
	$(CC) $(CFLAGS) -Istubs -o $@ $^
test_adpcm: test_adpcm.c ../src/audio/adpcm.c
	$(CC) $(CFLAGS) -o $@ $^
test_mp3: test_mp3.c ../src/audio/mp3.c data/tone.mp3
	$(CC) $(CFLAGS) -o $@ test_mp3.c ../src/audio/mp3.c
test_jpeg: test_jpeg.c ../src/render/bitmap.c ../src/render/jpeg.c ../src/render/render.c ../vendor/miniz/miniz_tinfl.c $(STUBS)
	$(CC) $(CFLAGS) -Istubs -o $@ $^
test_bitmap: test_bitmap.c ../src/render/bitmap.c ../src/render/jpeg.c ../src/render/render.c ../vendor/miniz/miniz_tinfl.c $(STUBS)
	$(CC) $(CFLAGS) -Istubs -o $@ $^
test_paint: test_paint.c ../src/render/paint.c ../src/render/render.c $(STUBS)
	$(CC) $(CFLAGS) -Istubs -o $@ $^
test_effects: test_effects.c ../src/render/effects.c ../src/render/render.c $(STUBS)
	$(CC) $(CFLAGS) -Istubs -o $@ $^
test_stream: test_stream.c ../src/audio/stream.c
	$(CC) $(CFLAGS) -o $@ $^
test_swf_stream: test_swf_stream.c ../src/audio/swf_stream.c ../src/audio/stream.c ../src/audio/adpcm.c ../src/audio/mp3.c
	$(CC) $(CFLAGS) -o $@ $^
check: all
	./test_swf
	./test_decompress
	./test_avm1
	./test_abc
	./test_morph
	./test_player_morph
	./test_player
	./test_pcm
	./test_font
	./test_bitmap
	./test_adpcm
	./test_mp3
	./test_jpeg
	./test_paint
	./test_effects
	./test_stream
	./test_swf_stream
clean:
	rm -f test_swf test_decompress test_avm1 test_abc test_morph test_player_morph test_player test_pcm test_font test_bitmap test_adpcm test_mp3 test_jpeg test_paint test_effects test_stream test_swf_stream
.PHONY: all check clean
