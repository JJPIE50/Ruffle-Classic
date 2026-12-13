CC ?= cc
CFLAGS ?= -std=c99 -Wall -Wextra -Werror -O2
all: test_swf
test_swf: test_swf.c ../src/swf/swf.c ../src/swf/tags.c
	$(CC) $(CFLAGS) -o $@ $^
check: test_swf
	./test_swf
clean:
	rm -f test_swf
.PHONY: all check clean
