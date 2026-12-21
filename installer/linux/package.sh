#!/usr/bin/env bash
# Builds the Linux .deb and .tar.gz from a finished Release build.
#   installer/linux/package.sh <build dir> <version> <output dir>
set -euo pipefail

build=$(realpath "$1")
version=$2
out=$(realpath -m "$3")
here=$(dirname "$(realpath "$0")")
arts="$build"
gen="$arts/SampleFocusForFL_artefacts/Release/VST3/SampleFocus for FL.vst3"
fx="$arts/SampleFocusForFLFX_artefacts/Release/VST3/SampleFocus for FL FX.vst3"
app="$arts/SampleFocusForFL_artefacts/Release/Standalone/SampleFocus for FL"

mkdir -p "$out"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# ---- .deb (system-wide: /usr/lib/vst3, /opt, /usr/bin) ----
deb="$work/deb"
mkdir -p "$deb/DEBIAN" "$deb/usr/lib/vst3" "$deb/opt/samplefocus-for-fl" "$deb/usr/bin" "$deb/usr/share/applications"
cp -r "$gen" "$fx" "$deb/usr/lib/vst3/"
install -m 755 "$app" "$deb/opt/samplefocus-for-fl/samplefocus-for-fl"
ln -s /opt/samplefocus-for-fl/samplefocus-for-fl "$deb/usr/bin/samplefocus-for-fl"
sed "s|@EXEC@|/usr/bin/samplefocus-for-fl|" "$here/samplefocus-for-fl.desktop" > "$deb/usr/share/applications/samplefocus-for-fl.desktop"
size=$(du -sk "$deb" | cut -f1)
cat > "$deb/DEBIAN/control" <<CONTROL
Package: samplefocus-for-fl
Version: $version
Section: sound
Priority: optional
Architecture: amd64
Maintainer: doesvic <noreply@users.noreply.github.com>
Installed-Size: $size
Depends: libasound2 | libasound2t64, libcurl4 | libcurl4t64, libfreetype6, libfontconfig1, libx11-6, libxext6, libxrandr2, libxinerama1, libxcursor1
Description: Sample Focus browser plugin (VST3) and standalone app
 Search Sample Focus, preview sounds and download them with your own
 account. VST3 generator and effect plus a standalone app.
 Unofficial, not made by Sample Focus.
CONTROL
dpkg-deb --root-owner-group --build "$deb" "$out/samplefocus-for-fl_${version}_amd64.deb" > /dev/null

# ---- .tar.gz with install.sh (per user: ~/.vst3, ~/.local) ----
name="SampleFocus-for-FL-${version}-linux-x86_64"
tgz="$work/$name"
mkdir -p "$tgz"
cp -r "$gen" "$fx" "$tgz/"
install -m 755 "$app" "$tgz/samplefocus-for-fl"
install -m 755 "$here/install.sh" "$here/uninstall.sh" "$tgz/"
cp "$here/samplefocus-for-fl.desktop" "$tgz/"
cp "$here/../../README.md" "$tgz/" 2>/dev/null || true
tar -C "$work" -czf "$out/$name.tar.gz" "$name"

echo "$out/samplefocus-for-fl_${version}_amd64.deb"
echo "$out/$name.tar.gz"
