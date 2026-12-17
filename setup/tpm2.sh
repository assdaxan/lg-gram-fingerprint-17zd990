#!/bin/bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Register a new TPM-only pairing credential. No firmware or SPI operations.
set -euo pipefail
export PATH=/usr/sbin:/usr/bin LC_ALL=C
umask 077
ulimit -c 0
fail() { printf 'TPM setup stopped: %s\n' "$*" >&2; exit 1; }
[[ $# == 1 && ( $1 == probe || $1 == register || $1 == check ) ]] ||
    fail 'Expected probe, register or check.'
(( EUID == 0 )) || fail 'Administrator privileges required.'
cd "$(dirname "$0")/.."
source packaging/tpm-guard.sh
./check-system.sh
exec 9>/run/lg-gram-fp-setup.lock
flock -n 9 || fail 'Another maintenance operation is running.'
if [[ $1 == check ]]; then
    lgfp_require_tpm
    echo 'TPM-only credential verified. No sensor access.'
    exit 0
fi

lgfp_platform_tpm
for dir in /etc/systemd /run/systemd /usr/lib/systemd; do
    if lgfp_exists "$dir/tpm2-pcr-public-key.pem"; then
        fail 'A signed PCR policy is configured. Review it before registering.'
    fi
done

stage=''
cleanup() {
    local rc=$?
    trap - EXIT HUP INT TERM
    if [[ -n $stage ]]; then
        if [[ -f $stage/$lgfp_id ]]; then unlink "$stage/$lgfp_id" || rc=1; fi
        rmdir "$stage" || rc=1
    fi
    exit "$rc"
}
trap cleanup EXIT
trap 'exit 125' HUP INT TERM

if [[ $1 == register ]]; then
    lgfp_no_legacy_key
    if lgfp_exists "$lgfp_base" || lgfp_exists "$lgfp_cred"; then
        fail 'Existing state or credential detected. Use check. Never replace a pairing.'
    fi
    for dir in /etc/credstore /run/credstore /usr/lib/credstore /run/credstore.encrypted /usr/lib/credstore.encrypted; do
        if lgfp_exists "$dir/$lgfp_id"; then fail 'Conflicting credential name.'; fi
    done
    if ! lgfp_exists "$lgfp_store"; then
        install -d -o root -g root -m 0700 "$lgfp_store"
    fi
    lgfp_private_dir "$lgfp_store" || fail 'Unsafe system credential store.'
    stage=$(mktemp -d "$lgfp_store/.lg-gram-fp.XXXXXXXX")
else
    # A throwaway random value tests the same path without touching the real credential.
    stage=$(mktemp -d /run/lg-gram-fp-test.XXXXXXXX)
fi

# Both processes run inside the protected unit. Only ciphertext is written.
# The anonymous pipe contents never enter a shell variable or argument.
# shellcheck disable=SC2016 # Evaluated by the service shell.
systemd-run --system --quiet --wait --pipe --collect --no-ask-password \
    --expand-environment=no --property=LimitCORE=0 --property=MemorySwapMax=0 \
    --property=UMask=0077 --property=NoNewPrivileges=yes --property=ProtectHome=yes \
    --property=ProtectSystem=strict --property="ReadWritePaths=$stage" \
    /bin/bash -euo pipefail -c '
        /usr/bin/head -c 32 /dev/urandom |
            /usr/bin/systemd-creds --with-key=tpm2 --tpm2-device=/dev/tpmrm0 \
            --tpm2-pcrs= --name=lg-gram-fp-pairing encrypt - "$1"
    ' lg-gram-fp-register "$stage/$lgfp_id"
chmod 0600 "$stage/$lgfp_id"
lgfp_test_delivery "$stage/$lgfp_id"
if [[ $1 == probe ]]; then
    echo 'TPM-only test passed. No pairing credential was registered.'
    exit 0
fi

# Publish on the same file system, without following or replacing any existing path.
# On failure after publication never delete a potentially live credential.
ln -T -- "$stage/$lgfp_id" "$lgfp_cred"
unlink "$stage/$lgfp_id"
sync -f "$lgfp_store"
lgfp_require_tpm
echo 'TPM-only credential registered and verified. No sensor access.'
