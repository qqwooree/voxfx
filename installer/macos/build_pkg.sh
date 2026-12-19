#!/bin/bash
# Builds Aeth-<version>-macOS.pkg: installs the Aeth launcher into /Applications.
# The plug-ins are NOT inside - Aeth downloads them from the signed online catalog.
#   installer/macos/build_pkg.sh <version> <build dir> <output dir>
set -euo pipefail

VERSION="$1"
BUILD="$2"
OUT="$3"
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mktemp -d)"
mkdir -p "$OUT" "$WORK/root" "$WORK/resources"

APP="$WORK/root/Aeth.app"
ditto "$BUILD/Aeth_artefacts/Release/Aeth.app" "$APP"
codesign --force --deep -s - "$APP"
codesign --verify --verbose "$APP"

# component package (not relocatable: always /Applications)
PLIST="$WORK/component.plist"
pkgbuild --analyze --root "$WORK/root" "$PLIST"
n=$(/usr/libexec/PlistBuddy -c "Print" "$PLIST" | grep -c "BundleIsRelocatable" || true)
for ((i = 0; i < n; i++)); do
    /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$PLIST"
done
pkgbuild --root "$WORK/root" --component-plist "$PLIST" --identifier com.aeth.launcher.pkg \
         --version "$VERSION" --install-location /Applications --scripts "$HERE/scripts" "$WORK/aeth.pkg"

sed "s/@VERSION@/$VERSION/g" "$HERE/distribution.xml" > "$WORK/distribution.xml"
cp "$HERE/welcome.html" "$WORK/resources/welcome.html"
productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK" \
             --resources "$WORK/resources" "$OUT/Aeth-$VERSION-macOS.pkg"

ditto -c -k --keepParent "$APP" "$OUT/Aeth-$VERSION-macOS-app.zip"
echo "Built $OUT/Aeth-$VERSION-macOS.pkg"
