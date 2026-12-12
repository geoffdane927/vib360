CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -O2

.PHONY: all test clean
all: test

test: test_audio_toc
	./test_audio_toc

test_audio_toc: audio_toc.c audio_toc.h tests/test_audio_toc.c
	$(CC) $(CFLAGS) -I. audio_toc.c tests/test_audio_toc.c -o $@

clean:
	rm -f test_audio_toc
