#!/usr/bin/env bash
# Removes what install.sh put in place. Settings and downloaded samples stay.
set -euo pipefail
rm -rf "$HOME/.vst3/SampleFocus for FL.vst3" "$HOME/.vst3/SampleFocus for FL FX.vst3"
rm -f "$HOME/.local/bin/samplefocus-for-fl" "$HOME/.local/share/applications/samplefocus-for-fl.desktop"
echo "Removed. Settings and samples were kept."
