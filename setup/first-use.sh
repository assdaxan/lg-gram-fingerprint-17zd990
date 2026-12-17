#!/bin/bash
# For a trusted, locally built checkout only. Never invoked at install or boot.
set -euo pipefail
export PATH=/usr/sbin:/usr/bin
umask 077
ulimit -c 0
die() { printf '%s\n' "$*" >&2; exit 1; }
case "${1:-}:$#" in
    status:1) ;;
    pair:2|resume:2) [[ $2 = /* ]] || die 'The prepared directory must be an absolute path.' ;;
    *) die 'See the first-use guide. Expected status, pair DIRECTORY or resume DIRECTORY.' ;;
esac
(( EUID == 0 )) || die 'Root privileges required for hardware access.'
cd "$(dirname "$0")/.."
source packaging/tpm-guard.sh
./check-system.sh
tool="$PWD/build-setup/setup/lg-gram-fp-setup"
diag="$PWD/build/lg-gram-fp-compat"
[[ -x $tool && -x $diag ]] || die 'Build the runtime and the separate setup tools first.'
base=$lgfp_base
dev=spi-GXFP5A8B:00
p=/sys/bus/spi/devices/$dev
exec 9>/run/lg-gram-fp-setup.lock
flock -n 9 || die 'Another setup is running.'
# Test actual TPM delivery before stopping fprintd, binding SPI or creating state.
lgfp_require_tpm
bound=0
restart=0
stage=$(mktemp -d /run/lg-gram-fp.XXXXXXXX)
bin=
cleanup() {
    local rc=$?
    trap - EXIT
    set +e
    if (( bound )) && [[ $(cat "$p/driver_override") == spidev ]]; then
        if [[ $(readlink -f "$p/driver") == /sys/bus/spi/drivers/spidev ]]; then
            echo "$dev" > /sys/bus/spi/drivers/spidev/unbind || rc=1
        fi
        if [[ ! -L $p/driver ]]; then echo > "$p/driver_override" || rc=1; fi
        udevadm settle --timeout=10 || rc=1
    fi
    rm -rf -- "$stage"
    if [[ -n $bin ]]; then rm -rf -- "$bin"; fi
    if (( restart )); then systemctl start fprintd.service || rc=1; fi
    exit "$rc"
}
trap cleanup EXIT
# /run may be mounted noexec. Run only root-owned snapshots of the reviewed tools.
bin=$(mktemp -d /var/lib/lg-gram-fp-tools.XXXXXXXX)
install -m 0700 -o root -g root -- "$tool" "$bin/setup"
install -m 0700 -o root -g root -- "$diag" "$bin/diagnostic"
run_protected() {
    local unit=$1
    shift
    # --pipe forwards the original terminal descriptors, including the confirmation.
    systemd-run --system --quiet --wait --pipe --collect --no-ask-password \
        --expand-environment=no --unit="$unit" --property=LimitCORE=0 \
        --property=MemorySwapMax=0 --property=NoNewPrivileges=yes \
        --property=ProtectHome=yes --property=ProtectSystem=strict \
        --property="LoadCredentialEncrypted=$lgfp_id:$lgfp_cred" "$@"
}
if [[ $1 != status ]]; then
    [[ -t 0 && -t 2 ]] || die 'A local interactive terminal is required.'
    for file in sensor-config.bin firmware.bin; do
        [[ -f $2/$file && ! -L $2/$file ]] || die "Missing prepared $file"
        install -m 0600 -- "$2/$file" "$stage/$file"
    done
    (cd "$stage" && sha256sum -c - <<'SUMS'
1d661034be3adda17e7c017389ec4fb12a574f52e2f16dc36a234e3fd0b4bda5  sensor-config.bin
226f0173ba2c61ba6df92f3d1ee15d3e2096646e78752c1a2d3314ccbda0c92f  firmware.bin
SUMS
    )
    if [[ ! -e $base && ! -L $base && $1 == pair ]]; then
        install -d -o root -g root -m 0700 "$base"
    fi
    [[ -d $base && ! -L $base && $(stat -c %u:%g:%a "$base") == 0:0:700 ]] ||
        die 'Missing or unsafe state directory. Do not delete an existing pairing.'
    cfg=$base/sensor-config.bin
    if [[ -e $cfg || -L $cfg ]]; then
        [[ -f $cfg && ! -L $cfg && $(stat -c %u:%g:%a:%h "$cfg") == 0:0:600:1 ]] ||
            die 'Unsafe existing configuration.'
        cmp -s "$stage/sensor-config.bin" "$cfg" || die 'Unexpected existing configuration.'
    fi
fi
if systemctl is-active --quiet fprintd.service; then
    restart=1
    systemctl stop fprintd.service
fi
if [[ ! -L $p/driver ]]; then
    [[ -z $(cat "$p/driver_override") ]] || die 'An SPI driver override already exists.'
    modprobe spidev bufsiz=65536
    [[ $(cat /sys/module/spidev/parameters/bufsiz) -ge 20000 ]] || die 'spidev buffer too small.'
    bound=1
    echo spidev > "$p/driver_override"
    echo "$dev" > /sys/bus/spi/drivers_probe
    udevadm settle --timeout=10
fi
[[ $(readlink -f "$p/driver") == /sys/bus/spi/drivers/spidev &&
   -d $p/spidev/spidev0.0 && -c /dev/spidev0.0 && ! -L /dev/spidev0.0 &&
   $(stat -c %u:%g:%a /dev/spidev0.0) == 0:0:600 ]] || die 'Expected root-only spidev0.0.'
if [[ $1 == status ]]; then
    run_protected lg-gram-fp-setup.service "$bin/setup" status
else
    run_protected lg-gram-fp-setup.service /usr/bin/systemd-inhibit \
        --what=sleep:shutdown:idle:handle-lid-switch --mode=block \
        --who=lg-gram-fp --why='LG gram 17ZD990 sensor setup' "$bin/setup" "$1" "$stage"
    if [[ ! -e $cfg ]]; then
        install -o root -g root -m 0600 "$stage/sensor-config.bin" "$cfg"
    fi
    run_protected lg-gram-fp-compat.service "$bin/diagnostic" session
fi
