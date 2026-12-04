#!/bin/bash
set -euo pipefail
project_dir="$(cd "$(dirname "$0")" && pwd -P)"
bash "$project_dir/scripts/build-macos.command"
bash "$project_dir/scripts/install-macos.command"
echo
echo "VOLT Guitar FX is built and installed. Restart your DAW to scan the new plug-ins."
echo "Standalone app: $HOME/Applications/VOLT Guitar FX.app"

