#!/bin/bash
# Packs one built plug-in into <Name>-<version>-<mac|win|linux>.zip for the Aeth catalog.
# The zip holds the plug-in files at its top level (Name.vst3, Name.component, Name.app / Name.exe).
#   tools/package_plugin.sh <Name> <version> <build dir> <output dir>
set -euo pipefail
NAME="$1"; VERSION="$2"; BUILD="$3"; OUT="$4"
ART="$BUILD/${NAME}_artefacts/Release"
STAGE="$(mktemp -d)"
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"

case "$(uname -s)" in
    Darwin)
        for p in "$ART/VST3/$NAME.vst3" "$ART/AU/$NAME.component" "$ART/Standalone/$NAME.app"; do
            codesign --force --deep -s - "$p"
            ditto "$p" "$STAGE/$(basename "$p")"
        done
        ZIP="$OUT/$NAME-$VERSION-mac.zip"
        rm -f "$ZIP"
        ditto -c -k "$STAGE" "$ZIP" ;;
    MINGW*|MSYS*|CYGWIN*)
        cp -R "$ART/VST3/$NAME.vst3" "$STAGE/"
        cp "$ART/Standalone/$NAME.exe" "$STAGE/"
        ZIP="$OUT/$NAME-$VERSION-win.zip"
        rm -f "$ZIP"
        (cd "$STAGE" && 7z a -tzip "$(cygpath -w "$ZIP")" . > /dev/null) ;;
    *)
        cp -R "$ART/VST3/$NAME.vst3" "$STAGE/"
        cp "$ART/Standalone/$NAME" "$STAGE/"
        ZIP="$OUT/$NAME-$VERSION-linux.zip"
        rm -f "$ZIP"
        (cd "$STAGE" && zip -qry "$ZIP" .) ;;
esac
echo "Packed $ZIP"
