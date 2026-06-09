CC = gcc
CFLAGS = -O2 -Wall -Wextra -std=c99
TARGET = bmp2rgb565

all: $(TARGET)

$(TARGET): bmp2rgb565.c
	$(CC) $(CFLAGS) -o $@ $<

test: $(TARGET) test_gen.c
	$(CC) $(CFLAGS) -o test_gen test_gen.c
	./test_gen test_sprite.bmp
	./$(TARGET) test_sprite.bmp sprite_data.h
	@echo "--- Generated header ---"
	@cat sprite_data.h

clean:
	rm -f $(TARGET) test_gen test_sprite.bmp sprite_data.h

.PHONY: all test clean
