#!/usr/bin/make -f
# Build everything: run "make" in this folder. The plugins appear in bin/.
# (Bass Prism Link comes first: on Windows it is built into the plugin)
all: dgl
	$(MAKE) -C tools/bass-prism-link
	$(MAKE) -C plugins/bass-prism

# Bass Prism Link (Windows and Mac): brings TONE3000 sign-ins back from the web browser
link:
	$(MAKE) -C tools/bass-prism-link

# DPF's drawing library, used by the pedal face
dgl:
	$(MAKE) -C dpf/dgl opengl

clean:
	$(MAKE) -C plugins/bass-prism clean
	$(MAKE) -C dpf/dgl clean
	$(MAKE) -C tools/bass-prism-link clean
	rm -rf bin build

# Sound check: proves the desktop plugin gives exactly the same output as the MOD version.
check: all
	sh tests/check-sound.sh

.PHONY: all dgl link clean check
