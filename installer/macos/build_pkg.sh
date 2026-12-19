#!/bin/bash
# Builds VoxFX-<version>-macOS-Installer.pkg from the CMake build output.
#   installer/macos/build_pkg.sh <version> <build dir> <output dir>
set -euo pipefail

VERSION="$1"
BUILD="$2"
OUT="$3"
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mktemp -d)"
mkdir -p "$OUT"

# stage: one root folder per component
mkdir -p "$WORK/root/vst3" "$WORK/root/au" "$WORK/root/app" "$WORK/pkgs"
for t in VoxStutter VoxRiser; do
    ditto "$BUILD/${t}_artefacts/Release/VST3/$t.vst3"           "$WORK/root/vst3/$t.vst3"
    ditto "$BUILD/${t}_artefacts/Release/AU/$t.component"        "$WORK/root/au/$t.component"
    ditto "$BUILD/${t}_artefacts/Release/Standalone/$t.app"      "$WORK/root/app/$t.app"
done

# build one component package; bundles are NOT relocatable, so they always land in the right folder
make_pkg () {
    local id="$1" root="$2" location="$3" name="$4" scripts="${5:-}"
    local plist="$WORK/$name.plist"
    pkgbuild --analyze --root "$root" "$plist"
    local n
    n=$(/usr/libexec/PlistBuddy -c "Print" "$plist" | grep -c "BundleIsRelocatable" || true)
    for ((i = 0; i < n; i++)); do
        /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$plist"
    done
    local extra=()
    if [ -n "$scripts" ]; then extra=(--scripts "$scripts"); fi
    pkgbuild --root "$root" --component-plist "$plist" --identifier "$id" --version "$VERSION" \
             --install-location "$location" ${extra[@]+"${extra[@]}"} "$WORK/pkgs/$name.pkg"
}

make_pkg com.voxfx.pkg.vst3 "$WORK/root/vst3" "/Library/Audio/Plug-Ins/VST3"       vst3
make_pkg com.voxfx.pkg.au   "$WORK/root/au"   "/Library/Audio/Plug-Ins/Components" au "$HERE/scripts"
make_pkg com.voxfx.pkg.app  "$WORK/root/app"  "/Applications"                      app

sed "s/@VERSION@/$VERSION/g" "$HERE/distribution.xml" > "$WORK/distribution.xml"
mkdir -p "$WORK/resources"
cp "$HERE/welcome.html" "$WORK/resources/welcome.html"

productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK/pkgs" \
             --resources "$WORK/resources" "$OUT/VoxFX-$VERSION-macOS-Installer.pkg"

echo "Built $OUT/VoxFX-$VERSION-macOS-Installer.pkg"
pkgutil --payload-files "$OUT/VoxFX-$VERSION-macOS-Installer.pkg" | grep -E "\.(vst3|component|app)$" || true
