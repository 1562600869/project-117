CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -O2

all: bmp2rgb565

bmp2rgb565: bmp2rgb565.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f bmp2rgb565 test_gen_bmp

test_gen_bmp: test_gen_bmp.c
	$(CC) $(CFLAGS) -o $@ $<

test: bmp2rgb565 test_gen_bmp
	./test_gen_bmp
	./bmp2rgb565 test_sprite.bmp test_sprite.h
	@echo "--- Generated header (first 30 lines) ---"
	@head -30 test_sprite.h

.PHONY: all clean test
