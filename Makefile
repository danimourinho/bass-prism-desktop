#!/usr/bin/make -f
# Build everything: run "make" in this folder. The plugins appear in bin/.
all: dgl
	$(MAKE) -C plugins/bass-prism

# DPF's drawing library, used by the pedal face
dgl:
	$(MAKE) -C dpf/dgl opengl

clean:
	$(MAKE) -C plugins/bass-prism clean
	$(MAKE) -C dpf/dgl clean
	rm -rf bin build

# Sound check: proves the desktop plugin gives exactly the same output as the MOD version.
check: all
	sh tests/check-sound.sh

.PHONY: all dgl clean check
