#!/bin/bash
# Local unprivileged build. Never installs into /usr or binds a device.
set -euo pipefail
if (( EUID == 0 )); then
    echo 'Run this build as an ordinary user.' >&2
    exit 1
fi
umask 022
cd "$(dirname "$0")"
[[ $(dpkg --print-architecture) == amd64 ]] || { echo 'Ubuntu amd64 required.' >&2; exit 1; }
export OPENBLAS_NUM_THREADS=1 LC_ALL=C.UTF-8
ulimit -c 0
mkdir -p dist
python3 tests/check-docs.py
args=(--prefix=/usr --libdir=lib/x86_64-linux-gnu --wrap-mode=nodownload -Dtests=true -Ddriver=true -Dsetup=false)
if [[ -d build/meson-private ]]; then args+=(--reconfigure); fi
meson setup build "${args[@]}"
meson compile -C build -j "${JOBS:-4}"
meson test -C build --print-errorlogs
udevadm verify data/60-lg-gram-fingerprint.rules
tmp=$(mktemp -d "$PWD/.stage.XXXXXXXX")
trap 'rm -rf -- "$tmp"' EXIT
pkg="$tmp/pkg"
name=lg-gram-fp-17zd990-compat
version=$(meson introspect --projectinfo build | python3 -c 'import json,sys; print(json.load(sys.stdin)["version"])')
mkdir -p "$pkg/DEBIAN" "$pkg/usr/share/doc/$name"
meson install -C build --destdir "$pkg" --strip --no-rebuild
install -m 644 NOTICE LICENSE LICENSES/goodix-fp-dump-MIT.txt "$pkg/usr/share/doc/$name/"
test ! -e "$pkg/usr/share/pam-configs"
test ! -e "$pkg/usr/lib/modprobe.d"
test ! -e "$pkg/var"
driverdir=/usr/lib/x86_64-linux-gnu/libfprint-2/tod-1
plugin=libfprint-2-tod-lg-gram-fingerprint.so
test -s "$pkg$driverdir/$plugin"
nm "build/$plugin" build/lg-gram-fp-compat > "$tmp/symbols"
if grep -E 'gv_provision|gv_wrap_key|gv_key_prepare|gv_flash|gv_sensor_command|gv_sensor_reset|__wrap_|test_session|server_psk|client_psk' "$tmp/symbols"; then exit 1; fi
nm -D --defined-only "$pkg$driverdir/$plugin" | awk '{print $NF}' > "$tmp/exports"
[[ "$(cat "$tmp/exports")" = fpi_tod_shared_driver_get_type ]]
for f in "$pkg/usr/bin/lg-gram-fp-compat" "$pkg$driverdir/$plugin"; do
    readelf -d "$f" > "$tmp/elf"
    if grep -E 'RUNPATH|RPATH|mbedtls' "$tmp/elf"; then exit 1; fi
    grep -q BIND_NOW "$tmp/elf"
    ldd -r "$f" > "$tmp/dependencies"
    if grep -E 'not found|undefined symbol' "$tmp/dependencies"; then exit 1; fi
done
cat > "$pkg/DEBIAN/control" <<END
Package: $name
Version: $version
Architecture: amd64
Section: libs
Priority: optional
Maintainer: Local build <root@localhost>
Depends: libfprint-2-tod1 (>= 1:1.95.1+tod1), libfprint-2-2 (>= 1:1.95.1+tod1), fprintd, libglib2.0-0t64, libssl3t64, libopencv-features2d410, libopencv-imgproc410, libopencv-core410, libstdc++6, libc6, libgcc-s1, kmod, udev, systemd (>= 259), diffutils
Conflicts: lg-gram-fingerprint, lg-gram-fp-17zd990
Description: Experimental Goodix SPI driver for LG 17ZD990-VX5BK
 Restricted to BIOS W1ZD1210 X64. Requires a registered TPM 2.0
 systemd credential and a separate verified configuration.
 Contains no firmware, provisioning, enrollment scripts or PAM edits.
END
# Pre-install runs before the package files exist. Embed the read-only checks.
sed '/^# INCLUDE_TPM_GUARD$/r packaging/tpm-guard.sh' packaging/preinst > "$pkg/DEBIAN/preinst"
grep -q '^lgfp_require_tpm()' "$pkg/DEBIAN/preinst"
sh -n "$pkg/DEBIAN/preinst"
chmod 0755 "$pkg/DEBIAN/preinst"
for script in packaging/{postinst,prerm,postrm}; do
    sh -n "$script"
    install -m 755 "$script" "$pkg/DEBIAN/"
done
sh -n "$pkg/usr/lib/$name/bind"
chmod -R go-w "$pkg"
find "$pkg" -type d -exec chmod 755 {} +
out="$tmp/${name}_${version}_amd64.deb"
dpkg-deb --root-owner-group --build "$pkg" "$out"
dpkg-deb --raw-extract "$out" "$tmp/unpack"
python3 tests/package-audit.py "$tmp/unpack"
FP_TOD_DRIVERS_DIR="$tmp/unpack$driverdir" build/tests/load-tod
base=$(basename "$out")
(cd "$tmp" && sha256sum "$base" > SHA256SUMS)
mv -f -- "$out" "$tmp/SHA256SUMS" dist/
(cd dist && sha256sum -c SHA256SUMS)
echo "Built dist/$base. No system or sensor changes."
