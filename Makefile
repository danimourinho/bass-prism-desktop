#!/usr/bin/make -f
# Build everything: run "make" in this folder. The plugins appear in bin/.
all:
	$(MAKE) -C plugins/bass-prism

clean:
	$(MAKE) -C plugins/bass-prism clean
	rm -rf bin build

# Sound check: proves the desktop plugin gives exactly the same output as the MOD version.
check: all
	sh tests/check-sound.sh

.PHONY: all clean check
