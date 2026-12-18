#!/bin/bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Build only the separate opt-in package. No vendor binaries are installed here.
set -euo pipefail
(( EUID != 0 )) || { echo 'Use an ordinary user account.' >&2; exit 1; }
umask 022
export LC_ALL=C.UTF-8
ulimit -c 0
cd "$(dirname "$0")/.."
[[ $(dpkg --print-architecture) == amd64 ]] || exit 1
mkdir -p dist
name=lg-gram-fp-17zd990-autopair
dir=build-autopair
args=(--prefix=/usr --wrap-mode=nodownload -Ddriver=false -Dsetup=true -Dtests=true -Dautopair=true)
if [[ -d $dir/meson-private ]]; then args+=(--reconfigure); fi
meson setup "$dir" "${args[@]}"
meson compile -C "$dir" -j "${JOBS:-4}" lg-gram-fp-autopair test-power test-key mock-pair
meson test -C "$dir" --suite setup --print-errorlogs
if [[ -n ${LGFP_TEST_BLOBS:-} ]]; then
    "$dir/setup/mock-pair" "$LGFP_TEST_BLOBS/firmware.bin"
fi
version=$(meson introspect --projectinfo "$dir" | python3 -c 'import json,sys; print(json.load(sys.stdin)["version"])')
tmp=$(mktemp -d "$PWD/.stage.XXXXXXXX")
trap 'rm -r -- "$tmp"' EXIT
pkg="$tmp/pkg"
lib="$pkg/usr/lib/$name"
mkdir -p "$pkg/DEBIAN" "$pkg/usr/share/doc/$name"
meson install -C "$dir" --destdir "$pkg" --tags autopair --strip --no-rebuild
mv "$lib/lg-gram-fp-autopair" "$lib/worker"
install -m 0644 autopair/common.sh "$lib/"
install -m 0755 autopair/run "$lib/"
install -Dm 0755 autopair/control "$pkg/usr/sbin/lg-gram-fp-autopair"
install -Dm 0644 autopair/lock.conf "$pkg/usr/lib/tmpfiles.d/lg-gram-fp-autopair.conf"
install -Dm 0644 autopair/lg-gram-fp-autopair.service "$pkg/usr/lib/systemd/system/lg-gram-fp-autopair.service"
install -m 0644 NOTICE LICENSE LICENSES/goodix-fp-dump-MIT.txt "$pkg/usr/share/doc/$name/"
for script in autopair/{postinst,prerm,postrm}; do
    sh -n "$script"
    install -m 0755 "$script" "$pkg/DEBIAN/"
done
for script in autopair/{control,run,common.sh}; do bash -n "$script"; done
systemd-analyze verify "$pkg/usr/lib/systemd/system/lg-gram-fp-autopair.service"
cat > "$pkg/DEBIAN/control" <<END
Package: $name
Version: $version
Architecture: amd64
Section: admin
Priority: optional
Maintainer: Local build <root@localhost>
Depends: lg-gram-fp-17zd990-compat (= $version), libglib2.0-0t64, libssl3t64, libc6, util-linux, systemd (>= 259), diffutils, bash
Description: Opt-in TPM pairing repair at boot for LG 17ZD990-VX5BK
 Disabled on first installation. Requires a working TPM-protected pairing
 and a separately verified sensor app. Repair overwrites the sensor pairing
 and application. Windows Hello may stop working. No firmware is included.
END
chmod -R go-w "$pkg"
find "$pkg" -type d -exec chmod 0755 {} +
readelf -d "$lib/worker" > "$tmp/elf"
if grep -E 'RUNPATH|RPATH|mbedtls' "$tmp/elf"; then exit 1; fi
grep -q BIND_NOW "$tmp/elf"
ldd -r "$lib/worker" > "$tmp/dependencies"
if grep -E 'not found|undefined symbol' "$tmp/dependencies"; then exit 1; fi
nm "$dir/setup/lg-gram-fp-autopair" > "$tmp/symbols"
if grep -E '__wrap_|gv_sensor_capture|gv_sensor_start|gv_sensor_offer|gv_features|gv_key_prepare' "$tmp/symbols"; then exit 1; fi
out="$tmp/${name}_${version}_amd64.deb"
dpkg-deb --root-owner-group --build "$pkg" "$out"
dpkg-deb --raw-extract "$out" "$tmp/unpack"
python3 tests/autopair-audit.py "$tmp/unpack"
base=$(basename "$out")
(cd "$tmp" && sha256sum "$base" > SHA256SUMS.autopair)
mv -f -- "$out" "$tmp/SHA256SUMS.autopair" dist/
(cd dist && sha256sum -c SHA256SUMS.autopair)
echo "Built dist/$base. No changes to the host or sensor."
