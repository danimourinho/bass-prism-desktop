#!/usr/bin/make -f
# Bass Prism Link: the little helper that brings TONE3000 sign-ins back from the web browser.
#   Windows: bin/bass-prism-link.exe        macOS: bin/Bass Prism Link.app
# Linux needs no program: the pedal face sets up a small script itself.
VERSION = 1.3.1
BIN = ../../bin
UNAME := $(shell uname -s)

ifeq ($(OS),Windows_NT)
ifeq ($(origin CC),default)
CC = gcc
endif
all: $(BIN)/bass-prism-link.exe ../../build/T3KHelper.hpp
else ifeq ($(UNAME),Darwin)
all: $(BIN)/Bass\ Prism\ Link.app
else
all:
	@echo "Bass Prism Link: nothing to build on this system"
endif

$(BIN)/bass-prism-link.exe: link-win.c
	mkdir -p $(BIN)
	$(CC) -O2 -Wall -municode -mwindows $(CFLAGS) $< -o $@ -lshell32 -ladvapi32 $(LDFLAGS) -s

# the same program as numbers, to build into the plugin: it can then set up the link without the installer
../../build/T3KHelper.hpp: $(BIN)/bass-prism-link.exe
	mkdir -p ../../build
	(echo "// made by tools/bass-prism-link/Makefile, do not edit"; \
	 echo "namespace T3KHelper { static const unsigned char data[] = {"; \
	 od -An -v -tu1 $< | sed 's/  */,/g; s/^,//; s/$$/,/'; echo "}; }") > $@

APP = $(BIN)/Bass Prism Link.app
$(BIN)/Bass\ Prism\ Link.app: link-mac.m Info.plist
	rm -rf "$(APP)"
	mkdir -p "$(APP)/Contents/MacOS"
	sed "s/VERSION/$(VERSION)/g" Info.plist > "$(APP)/Contents/Info.plist"
	printf 'APPL????' > "$(APP)/Contents/PkgInfo"
	$(CC) -O2 -Wall -fobjc-arc $(CFLAGS) link-mac.m -o "$(APP)/Contents/MacOS/bass-prism-link" -framework Cocoa $(LDFLAGS)
	codesign --force --sign - "$(APP)"

clean:
	rm -rf $(BIN)/bass-prism-link.exe ../../build/T3KHelper.hpp "$(BIN)/Bass Prism Link.app"

.PHONY: all clean
