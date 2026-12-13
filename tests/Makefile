CC ?= cc
CFLAGS ?= -std=c99 -O2 -Wall -Wextra -Werror -Wno-misleading-indentation
COMMON := ../src/swf/swf.c ../src/swf/tags.c
DECOMP := ../src/swf/decompress.c ../vendor/miniz/miniz_tinfl.c ../vendor/lzma/LzmaDec.c
all: test_swf test_decompress test_avm1 test_abc
test_swf: test_swf.c $(COMMON)
	$(CC) $(CFLAGS) -o $@ $^
test_decompress: test_decompress.c $(COMMON) $(DECOMP)
	$(CC) $(CFLAGS) -o $@ $^
test_avm1: test_avm1.c ../src/avm1/avm1.c
	$(CC) $(CFLAGS) -o $@ $^
test_abc: test_abc.c ../src/avm2/abc.c
	$(CC) $(CFLAGS) -o $@ $^
check: all
	./test_swf
	./test_decompress
	./test_avm1
	./test_abc
clean:
	rm -f test_swf test_decompress test_avm1 test_abc
.PHONY: all check clean
