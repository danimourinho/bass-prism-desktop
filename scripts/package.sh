#!/bin/sh
# Puts the finished plugins and the install notes in one folder, ready to download.
#   sh scripts/package.sh linux|windows|macos
set -e
cd "$(dirname "$0")/.."
case "$1" in
    linux)   OUT=dist/Bass-Prism-Linux-x64 ;;
    windows) OUT=dist/Bass-Prism-Windows-x64 ;;
    macos)   OUT=dist/Bass-Prism-macOS ;;
    *) echo "usage: package.sh linux|windows|macos"; exit 1 ;;
esac
rm -rf "$OUT" && mkdir -p "$OUT"
cp -R bin/bass-prism.vst3 "$OUT/"
cp -R bin/bass-prism.clap "$OUT/"
if [ "$1" = macos ]; then
    # free "ad-hoc" signature: lets Apple Silicon Macs load the plugin (this is not Apple notarisation)
    codesign --force --deep --sign - "$OUT/bass-prism.vst3" "$OUT/bass-prism.clap"
fi
cp LICENSE "$OUT/LICENSE.txt"
cp "scripts/INSTALL-$1.txt" "$OUT/INSTALL.txt"
echo "packaged into $OUT"
ls -R "$OUT"
