#!/bin/bash
# Builds Aeth.app (launcher with the plug-ins inside) and Aeth-<version>-macOS-Installer.pkg.
#   installer/macos/build_pkg.sh <version> <build dir> <output dir>
set -euo pipefail

VERSION="$1"
BUILD="$2"
OUT="$3"
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mktemp -d)"
mkdir -p "$OUT" "$WORK/root" "$WORK/resources"

# 1. Aeth.app with the plug-ins as payload
APP="$WORK/root/Aeth.app"
ditto "$BUILD/Aeth_artefacts/Release/Aeth.app" "$APP"
PAYLOAD="$APP/Contents/Resources/Plugins"
mkdir -p "$PAYLOAD"
for t in VoxStutter VoxRiser; do
    for p in "$BUILD/${t}_artefacts/Release/VST3/$t.vst3" \
             "$BUILD/${t}_artefacts/Release/AU/$t.component" \
             "$BUILD/${t}_artefacts/Release/Standalone/$t.app"; do
        codesign --force --deep -s - "$p"
        ditto "$p" "$PAYLOAD/$(basename "$p")"
    done
done
codesign --force -s - "$APP"
codesign --verify --verbose "$APP"

# keep a copy of the app for the zip
rm -rf "$OUT/Aeth.app"
ditto "$APP" "$OUT/Aeth.app"

# 2. component package (app is NOT relocatable, so it always goes to /Applications)
PLIST="$WORK/component.plist"
pkgbuild --analyze --root "$WORK/root" "$PLIST"
n=$(/usr/libexec/PlistBuddy -c "Print" "$PLIST" | grep -c "BundleIsRelocatable" || true)
for ((i = 0; i < n; i++)); do
    /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$PLIST"
done
pkgbuild --root "$WORK/root" --component-plist "$PLIST" --identifier com.aeth.launcher.pkg \
         --version "$VERSION" --install-location /Applications --scripts "$HERE/scripts" "$WORK/aeth.pkg"

# 3. product archive with welcome page
sed "s/@VERSION@/$VERSION/g" "$HERE/distribution.xml" > "$WORK/distribution.xml"
cp "$HERE/welcome.html" "$WORK/resources/welcome.html"
productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK" \
             --resources "$WORK/resources" "$OUT/Aeth-$VERSION-macOS-Installer.pkg"

echo "Built $OUT/Aeth-$VERSION-macOS-Installer.pkg"
pkgutil --payload-files "$WORK/aeth.pkg" | grep -E "\.(vst3|component|app)$"
