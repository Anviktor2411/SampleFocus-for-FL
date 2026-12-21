#!/usr/bin/env bash
# Installs for the current user only: plugins to ~/.vst3, the app to ~/.local.
set -euo pipefail
here=$(dirname "$(realpath "$0")")

mkdir -p "$HOME/.vst3" "$HOME/.local/bin" "$HOME/.local/share/applications"
for p in "SampleFocus for FL.vst3" "SampleFocus for FL FX.vst3"; do
    rm -rf "$HOME/.vst3/$p"
    cp -r "$here/$p" "$HOME/.vst3/"
    echo "Installed ~/.vst3/$p"
done
install -m 755 "$here/samplefocus-for-fl" "$HOME/.local/bin/samplefocus-for-fl"
sed "s|@EXEC@|$HOME/.local/bin/samplefocus-for-fl|" "$here/samplefocus-for-fl.desktop" \
    > "$HOME/.local/share/applications/samplefocus-for-fl.desktop"
echo "Installed ~/.local/bin/samplefocus-for-fl"
echo
echo "Rescan plugins in your DAW. The app is in your menu as SampleFocus for FL."
