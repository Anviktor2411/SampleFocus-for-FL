#!/usr/bin/env bash
# Builds the macOS installer (.pkg) from a finished Release build.
#   installer/mac/package.sh <build dir> <version> <output dir>
# Installs VST3 and AU plugins into /Library/Audio/Plug-Ins and the app into /Applications.
set -euo pipefail

build=$(cd "$1" && pwd)
version=$2
mkdir -p "$3"
out=$(cd "$3" && pwd)
here=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

gen="$build/SampleFocusForFL_artefacts/Release"
fx="$build/SampleFocusForFLFX_artefacts/Release"

mkdir -p "$work/vst3" "$work/au" "$work/app"
cp -R "$gen/VST3/SampleFocus for FL.vst3" "$fx/VST3/SampleFocus for FL FX.vst3" "$work/vst3/"
cp -R "$gen/AU/SampleFocus for FL.component" "$fx/AU/SampleFocus for FL FX.component" "$work/au/"
cp -R "$gen/Standalone/SampleFocus for FL.app" "$work/app/"

# No Apple developer certificate here, so sign ad hoc (needed to run on Apple Silicon at all).
for b in "$work"/vst3/* "$work"/au/* "$work"/app/*; do
    codesign --force --deep --sign - "$b"
done

component () {   # <root> <install location> <id>
    local plist="$work/$3.plist"
    pkgbuild --analyze --root "$1" "$plist" > /dev/null
    # keep bundles where we put them, even if an older copy was moved elsewhere
    local n
    n=$(/usr/libexec/PlistBuddy -c "Print" "$plist" | grep -c "BundleIsRelocatable" || true)
    for ((i = 0; i < n; i++)); do
        /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$plist"
    done
    pkgbuild --root "$1" --component-plist "$plist" --install-location "$2" \
             --identifier "com.doesvic.samplefocusfl.$3" --version "$version" "$work/$3.pkg" > /dev/null
}

component "$work/vst3" "/Library/Audio/Plug-Ins/VST3"       vst3
component "$work/au"   "/Library/Audio/Plug-Ins/Components" au
component "$work/app"  "/Applications"                      app

sed "s/@VERSION@/$version/g" "$here/distribution.xml" > "$work/distribution.xml"
productbuild --distribution "$work/distribution.xml" --resources "$here/resources" \
             --package-path "$work" "$out/SampleFocus-for-FL-$version.pkg"
echo "$out/SampleFocus-for-FL-$version.pkg"
