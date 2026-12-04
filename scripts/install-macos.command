#!/bin/bash
set -euo pipefail

if [[ "$(uname -s)" != Darwin ]]; then
    echo "Run this installer on macOS."
    exit 1
fi

script_dir="$(cd "$(dirname "$0")" && pwd -P)"
if [[ $# -gt 0 ]]; then
    package_dir="$1"
elif [[ -d "$script_dir/VOLT Guitar FX.vst3" ]]; then
    package_dir="$script_dir"
else
    package_dir="$script_dir/../dist/VOLT-Guitar-FX-macOS"
fi

for bundle in "VOLT Guitar FX.vst3" "VOLT Guitar FX.component" "VOLT Guitar FX.app"; do
    if [[ ! -d "$package_dir/$bundle" ]]; then
        echo "Missing bundle: $package_dir/$bundle"
        echo "First run scripts/build-macos.command, or provide the complete package directory."
        exit 1
    fi
    codesign --verify --deep --strict "$package_dir/$bundle"
done

backup_dir="$HOME/Library/Application Support/VOLT Guitar FX/Install Backups/$(date +%Y%m%d-%H%M%S)-$$"
did_backup=0

install_bundle() {
    local name="$1"
    local parent_dir="$2"
    local destination="$parent_dir/$name"
    local temporary="$parent_dir/.$name.install-$$"
    mkdir -p "$parent_dir"
    ditto "$package_dir/$name" "$temporary"
    if ! codesign --verify --deep --strict "$temporary"; then
        rm -rf "$temporary"
        echo "Signature verification failed; existing installation was preserved."
        return 1
    fi
    if [[ -e "$destination" ]]; then
        mkdir -p "$backup_dir"
        mv "$destination" "$backup_dir/$name"
        did_backup=1
    fi
    if ! mv "$temporary" "$destination"; then
        if [[ -e "$backup_dir/$name" ]]; then mv "$backup_dir/$name" "$destination"; fi
        echo "Installation failed for $name; the previous bundle was restored where available."
        return 1
    fi
    echo "Installed: $destination"
}

install_bundle "VOLT Guitar FX.vst3" "$HOME/Library/Audio/Plug-Ins/VST3"
install_bundle "VOLT Guitar FX.component" "$HOME/Library/Audio/Plug-Ins/Components"
install_bundle "VOLT Guitar FX.app" "$HOME/Applications"

# Refresh this user's Audio Unit registry after installing the new component.
# Restarting the registrar leaves installed plug-ins and their caches intact.
touch "$HOME/Library/Audio/Plug-Ins/Components"
/usr/bin/killall -9 -u "$(id -un)" AudioComponentRegistrar 2>/dev/null || true

if [[ "$did_backup" == 1 ]]; then echo "Previous version backup: $backup_dir"; fi
echo
echo "Restart your DAW and rescan plug-ins."
echo "Logic Pro / GarageBand: AU > VOLT Audio > VOLT Guitar FX"
echo "VST3 hosts: VOLT Audio > VOLT Guitar FX"
echo "Standalone: $HOME/Applications/VOLT Guitar FX.app"
echo "To validate the installed AU: /usr/bin/auval -v aufx Vgfx Volt"

