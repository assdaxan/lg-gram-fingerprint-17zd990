#!/bin/bash
# Build the optional tools separately. They have no install target.
set -euo pipefail
(( EUID != 0 )) || { echo "Build as an ordinary user." >&2; exit 1; }
cd "$(dirname "$0")/.."
ulimit -c 0
args=(--wrap-mode=nodownload -Dsetup=true -Ddriver=false -Dtests=true)
if [[ -d build-setup/meson-private ]]; then args+=(--reconfigure); fi
meson setup build-setup "${args[@]}"
meson compile -C build-setup -j "${JOBS:-4}" lg-gram-fp-setup lg-gram-fp-autopair test-key test-power mock-pair
meson test -C build-setup --suite setup --print-errorlogs
