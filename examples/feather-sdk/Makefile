CC := gcc
CFLAGS := -O2 -Wall -Wextra $(shell pkg-config --cflags gtk+-3.0) -I../../src/include -I../../src/desktop
LDFLAGS := $(shell pkg-config --libs gtk+-3.0)

all: hello-ai

hello-ai: hello-ai.c
	$(CC) $(CFLAGS) $< -o $@ $(LDFLAGS)

clean:
	rm -f hello-ai
