#!/bin/sh
# Read platform identification only. No SPI/GPIO transactions or credential access.
set -eu
export PATH=/usr/sbin:/usr/bin
[ "$#" -eq 0 ] || { echo 'Usage: ./check-system.sh' >&2; exit 2; }
fail() { printf 'Unsupported or unavailable: %s\n' "$1" >&2; exit 1; }
expect() {
    value=$(cat "$1" 2>/dev/null) || fail "$1"
    [ "$value" = "$2" ] || fail "$1 (requires $2)"
    printf 'OK  %s\n' "$2"
}
. /etc/os-release
[ "$ID" = ubuntu ] && [ "$VERSION_ID" = 26.04 ] || fail 'Ubuntu 26.04 required'
[ "$(dpkg --print-architecture)" = amd64 ] || fail 'amd64 required'
expect /sys/class/dmi/id/product_name 17ZD990-VX5BK
expect /sys/class/dmi/id/board_name 17Z990
expect /sys/class/dmi/id/bios_version 'W1ZD1210 X64'
expect /sys/class/gpio/chip0/label INT34BB:00
dev=spi-GXFP5A8B:00
p=/sys/bus/spi/devices/$dev
expect "$p/firmware_node/hid" GXFP5A8B
case "$(readlink -f "$p")" in */spi_master/spi0/$dev) ;; *) fail 'SPI controller' ;; esac
if [ -L "$p/driver" ]; then
    [ "$(readlink -f "$p/driver")" = /sys/bus/spi/drivers/spidev ] || fail 'another SPI driver is active'
fi
if [ -e /sys/module/spidev/parameters/bufsiz ]; then
    [ "$(cat /sys/module/spidev/parameters/bufsiz)" -ge 20000 ] || fail 'spidev buffer below 20000 bytes'
fi
[ -c /dev/tpmrm0 ] && [ ! -L /dev/tpmrm0 ] || fail 'TPM 2.0 resource manager'
systemd-analyze has-tpm2 >/dev/null || fail 'systemd TPM 2.0 support'
command -v systemd-creds >/dev/null || fail 'systemd-creds'
echo 'OK  TPM 2.0'
echo 'Platform matches. Sensor firmware and pairing have not been checked.'
