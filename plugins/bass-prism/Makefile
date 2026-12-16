#!/usr/bin/make -f
# Bass Prism desktop build: VST3 and CLAP plugins with the pedal face.
NAME = bass-prism
FILES_DSP = BassPrismPlugin.cpp
FILES_UI = BassPrismUI.cpp T3KLink.cpp T3KPicture.cpp
include ../../dpf/Makefile.plugins.mk
# TONE3000 link (pedal face only): opening the browser, and the link check on Windows
ifeq ($(WINDOWS),true)
EXTRA_UI_LIBS += -lshell32 -ladvapi32
endif
TARGETS = vst3 clap
all: $(TARGETS)
