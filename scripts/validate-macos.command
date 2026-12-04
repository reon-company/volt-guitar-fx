#!/bin/bash
set -euo pipefail
if [[ "$(uname -s)" != Darwin ]]; then
    echo "Run Audio Unit validation on macOS after installing VOLT Guitar FX."
    exit 1
fi
for bundle in \
    "$HOME/Library/Audio/Plug-Ins/VST3/VOLT Guitar FX.vst3" \
    "$HOME/Library/Audio/Plug-Ins/Components/VOLT Guitar FX.component" \
    "$HOME/Applications/VOLT Guitar FX.app"; do
    if [[ ! -d "$bundle" ]]; then
        echo "Missing installed bundle: $bundle"
        exit 1
    fi
    codesign --verify --deep --strict "$bundle"
    lipo -info "$bundle/Contents/MacOS/VOLT Guitar FX"
done
/usr/bin/auval -v aufx Vgfx Volt

