#!/usr/bin/make -f
# Bass Prism Link: the little helper that brings TONE3000 sign-ins back from the web browser.
#   Windows: bin/bass-prism-link.exe        macOS: bin/Bass Prism Link.app
# Linux needs no program: the pedal face sets up a small script itself.
VERSION = 1.3
BIN = ../../bin
UNAME := $(shell uname -s)

ifeq ($(OS),Windows_NT)
ifeq ($(origin CC),default)
CC = gcc
endif
all: $(BIN)/bass-prism-link.exe
else ifeq ($(UNAME),Darwin)
all: $(BIN)/Bass\ Prism\ Link.app
else
all:
	@echo "Bass Prism Link: nothing to build on this system"
endif

$(BIN)/bass-prism-link.exe: link-win.c
	mkdir -p $(BIN)
	$(CC) -O2 -Wall -municode -mwindows $(CFLAGS) $< -o $@ -lshell32 -ladvapi32 $(LDFLAGS)

APP = $(BIN)/Bass Prism Link.app
$(BIN)/Bass\ Prism\ Link.app: link-mac.m Info.plist
	rm -rf "$(APP)"
	mkdir -p "$(APP)/Contents/MacOS"
	sed "s/VERSION/$(VERSION)/g" Info.plist > "$(APP)/Contents/Info.plist"
	printf 'APPL????' > "$(APP)/Contents/PkgInfo"
	$(CC) -O2 -Wall -fobjc-arc $(CFLAGS) link-mac.m -o "$(APP)/Contents/MacOS/bass-prism-link" -framework Cocoa $(LDFLAGS)
	codesign --force --sign - "$(APP)"

clean:
	rm -rf $(BIN)/bass-prism-link.exe "$(BIN)/Bass Prism Link.app"

.PHONY: all clean
