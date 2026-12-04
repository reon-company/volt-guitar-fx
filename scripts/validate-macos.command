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
    /usr/bin/file "$bundle/Contents/MacOS/VOLT Guitar FX"
done

# Registration is asynchronous after a fresh install. Wait for discovery only;
# a real validation failure below is never retried or ignored.
component_found=0
for attempt in {1..10}; do
    if registered_units=$(/usr/bin/auval -a 2>&1) &&
        /usr/bin/grep -Eq '(^|[[:space:]])aufx[[:space:]]+Vgfx[[:space:]]+Volt([[:space:]]|$)' <<< "$registered_units"; then
        component_found=1
        break
    fi
    sleep 1
done
if [[ "$component_found" != 1 ]]; then
    echo "VOLT Guitar FX is installed but has not appeared in the Audio Unit registry."
    printf '%s\n' "$registered_units"
    /usr/bin/plutil -p "$HOME/Library/Audio/Plug-Ins/Components/VOLT Guitar FX.component/Contents/Info.plist"
    exit 1
fi
/usr/bin/auval -v aufx Vgfx Volt

