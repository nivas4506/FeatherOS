CC      ?= gcc
CFLAGS  ?= -O2 -Wall -Wextra
GTK     := $(shell pkg-config --cflags --libs gtk+-3.0)

all: hello-ai

hello-ai: hello-ai.c
	$(CC) $(CFLAGS) $< -o $@ $(GTK)

clean:
	rm -f hello-ai
