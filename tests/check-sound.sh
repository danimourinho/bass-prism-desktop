#!/bin/sh
# Sound check for Bass Prism desktop.
# 1. Builds the MOD version (LV2) from the MOD repo, at a fixed version, on this same computer.
# 2. Plays the same test audio, with the same knob moves, through the MOD version and through the new VST3
#    (and the VST2, when it was built: the 32-bit Windows version for older music programs).
# 3. Compares the two outputs sample by sample. They must be identical.
set -e
cd "$(dirname "$0")/.."
ROOT="$(pwd)"
MOD_REPO="https://github.com/danimourinho/bass-prism.git"
MOD_COMMIT="ab19f18fec199fe7056864c18946e75549319a78"   # Bass Prism 1.0 for MOD

mkdir -p build/check
cd build/check
if [ ! -d mod-src ]; then
    git clone -q "$MOD_REPO" mod-src
fi
(cd mod-src && { git cat-file -e "$MOD_COMMIT^{commit}" 2>/dev/null || git fetch -q origin; } && git checkout -q "$MOD_COMMIT")

# build the MOD version with the same DPF and the same compiler settings
rm -rf modref && mkdir -p modref/plugins && cp -r mod-src/src modref/plugins/bass-prism
ln -sfn "$ROOT/dpf" modref/dpf
sed -i.bak 's#\.\./\.\./Makefile\.plugins\.mk#../../dpf/Makefile.plugins.mk#' modref/plugins/bass-prism/Makefile
make -s -C modref/plugins/bass-prism

# the test player
${CXX:-c++} -O2 -std=c++17 -Wno-multichar $TEST_FLAGS -I"$ROOT/dpf/distrho/src" "$ROOT/tests/render.cpp" -o render $TEST_LIBS

MOD_LIB="$(find modref/bin/bass-prism.lv2 -name 'bass-prism_dsp.*' | head -n 1)"
VST3_LIB="$(find "$ROOT/bin/bass-prism.vst3/Contents" -type f \( -name 'bass-prism.so' -o -name 'bass-prism.vst3' -o -path '*/MacOS/bass-prism' \) | head -n 1)"
VST2_LIB="$(find "$ROOT/bin" -maxdepth 1 -type f -name 'bass-prism-vst.*' | head -n 1)"   # only in the 32-bit Windows build
echo "MOD version:  $MOD_LIB"
echo "VST3 version: $VST3_LIB"
[ -n "$VST2_LIB" ] && echo "VST2 version: $VST2_LIB"

status=0
for SR in 44100 48000 96000; do
    echo "== sample rate $SR Hz"
    ./render lv2 "$MOD_LIB" $SR mod_$SR.raw
    ./render vst3 "$VST3_LIB" $SR vst3_$SR.raw
    ./render compare mod_$SR.raw vst3_$SR.raw || status=1
    if [ -n "$VST2_LIB" ]; then
        # VST2 sends knob values in lower precision, so the MOD version gets the very same knob values here
        echo "-- VST2"
        ./render lv2-vst2knobs "$MOD_LIB" $SR modv2_$SR.raw
        ./render vst2 "$VST2_LIB" $SR vst2_$SR.raw
        ./render compare modv2_$SR.raw vst2_$SR.raw || status=1
    fi
done
exit $status
