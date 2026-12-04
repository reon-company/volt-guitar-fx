#!/bin/bash
set -euo pipefail

project_dir="$(cd "$(dirname "$0")/.." && pwd -P)"
build_dir="$project_dir/build/macos"
dist_dir="$project_dir/dist"
package_dir="$dist_dir/VOLT-Guitar-FX-macOS"

if [[ "$(uname -s)" != Darwin ]]; then
    echo "This script builds macOS VST3, AU and app bundles. Run it on macOS."
    exit 1
fi

if ! command -v cmake >/dev/null 2>&1; then
    echo "CMake 3.22 or newer is required."
    echo "If Homebrew is installed: brew install cmake"
    exit 1
fi
if ! xcrun --find clang++ >/dev/null 2>&1; then
    echo "Apple Command Line Tools are required. Run: xcode-select --install"
    exit 1
fi

architectures="${VOLT_ARCHS:-arm64;x86_64}"
IFS=';' read -r -a requested_architectures <<< "$architectures"
parallel_jobs="${VOLT_JOBS:-4}"
cmake_args=(-S "$project_dir" -B "$build_dir"
    -DCMAKE_BUILD_TYPE=Release
    "-DCMAKE_OSX_ARCHITECTURES=$architectures"
    -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
    -DVOLT_BUILD_PLUGIN=ON -DVOLT_BUILD_TESTS=ON
    "-DVOLT_BUILD_INTEGRATION_TESTS=${VOLT_INTEGRATION_TESTS:-OFF}")
if [[ -n "${VOLT_JUCE_PATH:-}" ]]; then
    cmake_args+=("-DVOLT_JUCE_PATH=$VOLT_JUCE_PATH")
fi

echo "Building VOLT Guitar FX for: $architectures"
cmake "${cmake_args[@]}"
cmake --build "$build_dir" --config Release --parallel "$parallel_jobs"
ctest --test-dir "$build_dir" --build-config Release --output-on-failure

mkdir -p "$dist_dir"
staging_dir="$(mktemp -d "$dist_dir/.volt-package.XXXXXX")"
trap 'if [[ -n "${staging_dir:-}" && -d "$staging_dir" ]]; then rm -rf "$staging_dir"; fi' EXIT
artifact_dir="$build_dir/VoltGuitarFX_artefacts/Release"

for spec in "VST3:VOLT Guitar FX.vst3" "AU:VOLT Guitar FX.component" "Standalone:VOLT Guitar FX.app"; do
    format="${spec%%:*}"
    bundle="${spec#*:}"
    source_bundle="$artifact_dir/$format/$bundle"
    if [[ ! -d "$source_bundle" ]]; then
        echo "Build output missing: $source_bundle"
        exit 1
    fi
    ditto "$source_bundle" "$staging_dir/$bundle"
    codesign --force --sign - --timestamp=none "$staging_dir/$bundle"
    codesign --verify --deep --strict "$staging_dir/$bundle"
    lipo "$staging_dir/$bundle/Contents/MacOS/VOLT Guitar FX" -verify_arch "${requested_architectures[@]}"
    lipo -info "$staging_dir/$bundle/Contents/MacOS/VOLT Guitar FX"
done

cp "$project_dir/scripts/install-macos.command" "$staging_dir/Install.command"
cp "$project_dir/scripts/validate-macos.command" "$staging_dir/Validate.command"
cp "$project_dir/docs/BUILD_MACOS.md" "$staging_dir/BUILD_MACOS.md"
if [[ -f "$project_dir/docs/INSTALL_MACOS.md" ]]; then
    cp "$project_dir/docs/INSTALL_MACOS.md" "$staging_dir/INSTALL_MACOS.md"
fi
if [[ -f "$project_dir/README.md" ]]; then
    cp "$project_dir/README.md" "$staging_dir/README.md"
fi
if [[ -f "$project_dir/LICENSE" ]]; then
    cp "$project_dir/LICENSE" "$staging_dir/LICENSE"
fi
if [[ -f "$project_dir/THIRD_PARTY_NOTICES.md" ]]; then
    cp "$project_dir/THIRD_PARTY_NOTICES.md" "$staging_dir/THIRD_PARTY_NOTICES.md"
fi
chmod +x "$staging_dir/Install.command" "$staging_dir/Validate.command"

# Only replace this script's generated package. Existing user installations are untouched.
if [[ -d "$package_dir" ]]; then
    previous_dir="$dist_dir/VOLT-Guitar-FX-macOS-previous-$(date +%Y%m%d-%H%M%S)-$$"
    mv "$package_dir" "$previous_dir"
fi
mv "$staging_dir" "$package_dir"
staging_dir=""
archive_path="$dist_dir/VOLT-Guitar-FX-macOS.zip"
if [[ -f "$archive_path" ]]; then rm "$archive_path"; fi
ditto -c -k --sequesterRsrc --keepParent "$package_dir" "$archive_path"

# The app-only distribution is installed by dragging the app into Applications.
# Preserve the already-signed app bundle; no plug-in installation is required.
app_package_dir="$dist_dir/VOLT-Guitar-FX-App"
staging_dir="$(mktemp -d "$dist_dir/.volt-app.XXXXXX")"
ditto "$package_dir/VOLT Guitar FX.app" "$staging_dir/VOLT Guitar FX.app"
codesign --verify --deep --strict "$staging_dir/VOLT Guitar FX.app"
cp "$project_dir/docs/STANDALONE_MACOS.md" "$staging_dir/START_HERE_KO.md"
cp "$project_dir/THIRD_PARTY_NOTICES.md" "$staging_dir/THIRD_PARTY_NOTICES.md"
if [[ -f "$project_dir/LICENSE" ]]; then
    cp "$project_dir/LICENSE" "$staging_dir/LICENSE"
fi
if [[ -d "$app_package_dir" ]]; then
    mv "$app_package_dir" "$dist_dir/VOLT-Guitar-FX-App-previous-$(date +%Y%m%d-%H%M%S)-$$"
fi
mv "$staging_dir" "$app_package_dir"
staging_dir=""
app_archive_path="$dist_dir/VOLT-Guitar-FX-App-macOS-Universal.zip"
if [[ -f "$app_archive_path" ]]; then rm "$app_archive_path"; fi
ditto -c -k --sequesterRsrc --keepParent "$app_package_dir" "$app_archive_path"

echo
echo "Build and DSP/tuner tests completed."
echo "Package: $package_dir"
echo "ZIP: $archive_path"
echo "App-only ZIP: $app_archive_path"
echo "Install: bash \"$package_dir/Install.command\""
echo "These local builds are ad-hoc signed; they are not Apple-notarized releases."

