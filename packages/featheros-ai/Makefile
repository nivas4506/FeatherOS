CC ?= gcc
CFLAGS ?= -O2 -Wall
GTK_CFLAGS := $(shell pkg-config --cflags gtk+-3.0)
GTK_LIBS := $(shell pkg-config --libs gtk+-3.0)
PREFIX ?= /usr
DESTDIR ?=

BINARIES := featherd feather-ai feather-hud feather-assistant

.PHONY: all clean install

all: $(BINARIES)

featherd: src/ai-daemon/featherd.c
	$(CC) $(CFLAGS) -Isrc/include $< -o $@

feather-ai: src/tools/feather-ai.c
	$(CC) $(CFLAGS) -Isrc/include $< -o $@

feather-hud: src/desktop/feather-hud.c
	$(CC) $(CFLAGS) -Isrc/desktop -Isrc/include $(GTK_CFLAGS) $< -o $@ $(GTK_LIBS)

feather-assistant: src/desktop/feather-assistant.c
	$(CC) $(CFLAGS) -Isrc/desktop -Isrc/include $(GTK_CFLAGS) $< -o $@ $(GTK_LIBS)

install: all
	install -d $(DESTDIR)$(PREFIX)/bin
	install -m 0755 featherd feather-ai feather-hud feather-assistant $(DESTDIR)$(PREFIX)/bin/
	install -m 0755 src/tools/feather-rag $(DESTDIR)$(PREFIX)/bin/feather-rag
	install -Dm644 src/include/feather/ai.h $(DESTDIR)$(PREFIX)/include/feather/ai.h
	install -Dm644 src/desktop/feather-theme.h $(DESTDIR)$(PREFIX)/include/feather/theme.h
	install -Dm644 src/desktop/feather-ui.h $(DESTDIR)$(PREFIX)/include/feather/ui.h
	install -Dm644 feather-hud.desktop $(DESTDIR)$(PREFIX)/share/applications/feather-hud.desktop
	install -Dm644 feather-assistant.desktop $(DESTDIR)$(PREFIX)/share/applications/feather-assistant.desktop
	install -Dm644 featherd.service $(DESTDIR)$(PREFIX)/lib/systemd/system/featherd.service
	install -d $(DESTDIR)$(PREFIX)/share/feather/models

clean:
	rm -f $(BINARIES)
