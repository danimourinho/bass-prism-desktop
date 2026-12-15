#!/bin/sh
# Makes the Mac installer (dist/Bass-Prism-VERSION.pkg) with Apple's own free tools.
# Run on a Mac after "make" and "sh scripts/package.sh macos" (which signs the plugins for free, "ad-hoc").
set -e
cd "$(dirname "$0")/.."
VERSION=1.3
SRC=dist/Bass-Prism-macOS
WORK=build/mac-installer
rm -rf "$WORK" && mkdir -p "$WORK/vst3" "$WORK/clap" "$WORK/link" "$WORK/resources"
cp -R "$SRC/bass-prism.vst3" "$WORK/vst3/"
cp -R "$SRC/bass-prism.clap" "$WORK/clap/"
cp -R "$SRC/Bass Prism Free Link.app" "$WORK/link/"

# one small package per plugin format
# (plus Bass Prism Link, the little helper for the TONE3000 button)
for fmt in vst3 clap link; do
    case $fmt in
        vst3) DEST=/Library/Audio/Plug-Ins/VST3 ;;
        clap) DEST=/Library/Audio/Plug-Ins/CLAP ;;
        link) DEST="/Library/Application Support/HLG Audio Labs/Bass Prism" ;;
    esac
    # always install to the standard folder: never "move" the update to another copy found elsewhere
    pkgbuild --analyze --root "$WORK/$fmt" "$WORK/$fmt.plist"
    plutil -replace 0.BundleIsRelocatable -bool NO "$WORK/$fmt.plist"
    pkgbuild --root "$WORK/$fmt" --component-plist "$WORK/$fmt.plist" \
        --identifier "com.hlg-audio-labs.bass-prism.$fmt" --version "$VERSION" \
        --install-location "$DEST" "$WORK/$fmt.pkg"
done

# the installer pages
cp LICENSE "$WORK/resources/LICENSE.txt"
for f in welcome.html conclusion.html; do
    sed "s/VERSION/$VERSION/g" "scripts/mac-installer/$f" > "$WORK/resources/$f"
done
sed "s/VERSION/$VERSION/g" scripts/mac-installer/distribution.xml > "$WORK/distribution.xml"

mkdir -p dist
productbuild --distribution "$WORK/distribution.xml" --resources "$WORK/resources" \
    --package-path "$WORK" "dist/Bass-Prism-$VERSION.pkg"
echo "made dist/Bass-Prism-$VERSION.pkg"
