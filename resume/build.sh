#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Build and exercise the separate Ubuntu fprintd package without using a sensor.
set -euo pipefail
if (( EUID == 0 || $# > 1 )) || [[ $(dpkg --print-architecture) != amd64 ]]; then
    echo 'Run ./resume/build.sh [source-directory] as an ordinary user on Ubuntu amd64.' >&2
    exit 2
fi
umask 022
ulimit -c 0
here=$(cd "$(dirname "$0")" && pwd)
root=$(dirname "$here")
source_dir=${1:-"$root/source"}
if (( $# )) || [[ -d "$source_dir" ]]; then
    source_dir=$(cd "$source_dir" && pwd)
else
    source_dir=
fi

# Private, short paths for the temporary D-Bus and virtual device sockets.
RV=$(mktemp -d /tmp/fprintd-buildx.XXXXXXXX)
trap 'rm -rf -- "$RV"' EXIT
cd "$RV"
mkdir -m700 -p src source package logs isolated/{home,tmp,run,empty}
export RV LC_ALL=C.UTF-8 HOME="$RV/isolated/home" XDG_RUNTIME_DIR="$RV/isolated/run"
export TMPDIR="$RV/isolated/tmp" FP_TOD_DRIVERS_DIR="$RV/isolated/empty"
export FP_DRIVERS_ALLOWLIST=virtual_device_storage EXPECT_OLD_BUG=0
export DBUS_SYSTEM_BUS_ADDRESS="unix:path=$RV/isolated/NO_SYSTEM_BUS"
export PYTHONDONTWRITEBYTECODE=1 PYTHONPATH="$RV/src/fprintd/tests${PYTHONPATH:+:$PYTHONPATH}"
unset DBUS_SESSION_BUS_ADDRESS DBUS_STARTER_ADDRESS DBUS_STARTER_BUS_TYPE DISPLAY WAYLAND_DISPLAY

while read -r _ name; do
    if [[ -n "$source_dir" ]]; then
        cp "$source_dir/$name" "source/$name"
    else
        curl --fail --location --silent --show-error --proto '=https' --retry 2 --connect-timeout 15 \
            "https://archive.ubuntu.com/ubuntu/pool/main/f/fprintd/$name" -o "source/$name"
    fi
done < "$here/source.sha256"
(cd source && sha256sum --check "$here/source.sha256")
dpkg-source -x source/fprintd_1.94.5-4.dsc src/fprintd
cp "$root/patches/fprintd-deferred-close.patch" package/
patch --fuzz=0 -p1 -d src/fprintd <package/fprintd-deferred-close.patch

export DEB_BUILD_MAINT_OPTIONS='hardening=+all'
export SOURCE_DATE_EPOCH=1797724800
CFLAGS="$(cd src/fprintd && dpkg-buildflags --get CFLAGS) $(cd src/fprintd && dpkg-buildflags --get CPPFLAGS)"
LDFLAGS=$(cd src/fprintd && dpkg-buildflags --get LDFLAGS)
export CFLAGS="$CFLAGS -ffile-prefix-map=$RV=. -Werror=implicit-function-declaration"
export LDFLAGS="$LDFLAGS -Wl,-z,relro,-z,now"
meson setup build src/fprintd --prefix=/usr --sysconfdir=/etc --localstatedir=/var \
    --libdir=lib/x86_64-linux-gnu --libexecdir=libexec --buildtype=plain \
    -Dsystemd_system_unit_dir=/usr/lib/systemd/system -Dpam=false -Dman=false \
    -Dtests=true --wrap-mode=nodownload
ninja -j3 -C build
meson install -C build --no-rebuild --destdir="$RV/stage" --strip >logs/staging.txt \
    || { tail -30 logs/staging.txt; exit 1; }
readelf -d stage/usr/libexec/fprintd >logs/elf.txt
strings stage/usr/libexec/fprintd >logs/strings.txt
if grep -E 'RPATH|RUNPATH' logs/elf.txt || grep -F "$RV" logs/strings.txt; then exit 1; fi
bash "$here/make-deb.sh"

# Exercise the installed-format binary, including the race with a new client.
dpkg-deb -R package/*.deb extracted
(cd extracted && md5sum -c DEBIAN/md5sums)
export FPRINT_BUILD_DIR="$RV/extracted/usr/libexec/fprintd-resume-fix"
cmp "$FPRINT_BUILD_DIR/fprintd" stage/usr/libexec/fprintd
for test in overlap power_events; do
    timeout -k 3s 90s python3 -u "$here/tests/$test.py" >"logs/$test.txt" 2>&1 \
        || { tail -80 "logs/$test.txt"; exit 1; }
    expected=15
    if [[ $test == power_events ]]; then expected=4; fi
    grep -E "^Ran $expected tests " "logs/$test.txt"
    grep -Fx OK "logs/$test.txt"
done
grep -Fx TEN_CONSECUTIVE_CYCLES_OK logs/overlap.txt
unset FPRINT_BUILD_DIR
for suite in daemon test_fprintd_utils; do
    meson test -C build --suite "$suite" --num-processes 3 --maxfail 3 \
        --no-rebuild --logbase "$suite" -q --print-errorlogs
done

mkdir -p "$root/dist"
install -m0644 package/*.deb "$root/dist/"
sha256sum "$root"/dist/fprintd-resume-fix_1.94.5-4+resume1_amd64.deb
