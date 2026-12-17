#!/bin/bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Host-side migration only. No provisioning commands and no plaintext recovery copy.
set -euo pipefail
export PATH=/usr/sbin:/usr/bin LC_ALL=C
umask 077
ulimit -c 0
cd /
fail() { printf 'TPM migration stopped: %s\n' "$*" >&2; exit 1; }
[[ $# = 1 && ( $1 == probe || $1 == migrate || $1 == check ) ]] ||
    fail 'Expected probe, migrate or check. Read the TPM guide before migrating.'
(( EUID == 0 )) || fail 'Requires administrator privileges.'
id=lg-gram-fp-pairing
store=/etc/credstore.encrypted
cred=$store/$id
base=/var/lib/lg-gram-fingerprint
dir=$base/private
key=$dir/pairing.bin
flag=$dir/tpm2
diag=/usr/bin/lg-gram-fp-compat
unit=fprintd.service
stage=''
scratch=''
published=0
marked=0
commit=0
restore=0
exists() { [[ -e $1 || -L $1 ]]; }
safe_dir() { [[ -d $1 && ! -L $1 && $(stat -c %u:%g:%a "$1") == 0:0:700 ]]; }
safe_file() { [[ -f $1 && ! -L $1 && $(stat -c %u:%g:%a:%h "$1") == 0:0:600:1 ]]; }
cleanup() {
    local rc=$?
    trap - EXIT HUP INT TERM
    set +e
    if (( rc != 0 && !commit && published )); then
        systemctl stop "$unit"
        if (( marked )); then unlink "$flag"; fi
        unlink "$cred"
        echo 'The original on-disk key was retained.' >&2
    fi
    if [[ -n $stage ]]; then
        if [[ -f $stage/$id ]]; then unlink "$stage/$id"; fi
        rmdir "$stage"
    fi
    if [[ -n $scratch ]]; then
        if [[ -f $scratch/$id ]]; then unlink "$scratch/$id"; fi
        if [[ -f $scratch/sample ]]; then unlink "$scratch/sample"; fi
        rmdir "$scratch"
    fi
    if (( restore )); then
        systemctl reset-failed "$unit" 2>/dev/null || true
        systemctl start "$unit" || rc=1
    fi
    exit "$rc"
}
trap cleanup EXIT
trap 'exit 125' HUP INT TERM

# The encryption algorithm is explicit. Never fall back to a host-only or null key.
seal() {
    systemd-creds --with-key=tpm2 --tpm2-device=/dev/tpmrm0 --tpm2-pcrs= \
        --name="$id" encrypt "$1" "$2"
    chmod 0600 "$2"
    safe_file "$2" || fail 'Unexpected credential file permissions.'
}
# Compare through a new system service. No key, digest or ciphertext on stdout.
compare() {
    local transient="lg-gram-fp-compare-$$-$RANDOM.service"
    systemd-run --system --quiet --wait --pipe --collect --no-ask-password \
        --unit="$transient" --property=LimitCORE=0 --property=MemorySwapMax=0 \
        --property=NoNewPrivileges=yes --property=ProtectSystem=strict \
        --property="LoadCredentialEncrypted=$id:$1" \
        /usr/bin/cmp -s -- "$2" "/run/credentials/$transient/$id"
}
probe() {
    local pk
    for pk in /etc/systemd /run/systemd /usr/lib/systemd; do
        if exists "$pk/tpm2-pcr-public-key.pem"; then
            fail 'A local signed PCR policy exists. Review the policy before migrating.'
        fi
    done
    scratch=$(mktemp -d /run/lg-gram-fp-probe.XXXXXXXX)
    head -c 32 /dev/urandom > "$scratch/sample"
    seal "$scratch/sample" "$scratch/$id"
    compare "$scratch/$id" "$scratch/sample" || fail 'TPM round trip failed for the test data.'
    echo 'TPM2 sample encryption and systemd credential delivery verified.'
}
session() {
    local result
    systemctl stop "$unit"
    result=$("$diag" session)
    grep -qx 'matching_local_key=yes' <<< "$result" || fail 'The sensor pairing does not match.'
    grep -qx 'public_key_detected=no' <<< "$result" || fail 'Unexpected sensor credential.'
    grep -qx 'session=authenticated' <<< "$result" || fail 'Sensor session did not authenticate.'
    echo 'Matching sensor key and authenticated TLS session verified.'
}
daemon_check() {
    local response node name
    systemctl start "$unit"
    response=$(busctl --system --no-pager call net.reactivated.Fprint \
        /net/reactivated/Fprint/Manager net.reactivated.Fprint.Manager GetDefaultDevice)
    [[ $response =~ ^o\ \"(/net/reactivated/Fprint/Device/[0-9]+)\"$ ]] ||
        fail 'No default fingerprint reader.'
    node=${BASH_REMATCH[1]}
    name=$(busctl --system --no-pager get-property net.reactivated.Fprint \
        "$node" net.reactivated.Fprint.Device name)
    [[ $name == 's "Goodix GXFP5A8B fingerprint sensor"' ]] || fail 'Unexpected default reader.'
    [[ $(systemctl show "$unit" -p MemorySwapMax --value) == 0 ]] || fail 'Swap protection missing.'
    echo 'fprintd enumerated the Goodix reader using the protected service.'
}
verify() {
    safe_file "$cred" || fail 'The encrypted credential is missing or unsafe.'
    session
    daemon_check
}
exec 9>/run/lg-gram-fp-setup.lock
flock -n 9 || fail 'Another maintenance task is running.'
systemd-analyze has-tpm2 >/dev/null || fail 'This machine does not have a usable TPM 2.0.'
[[ -c /dev/tpmrm0 ]] || fail 'No TPM resource manager.'
if [[ $1 == probe ]]; then probe; exit 0; fi
[[ -x $diag ]] || fail 'Install the TPM-capable runtime package first.'
dpkg --compare-versions "$(dpkg-query -W -f='${Version}' lg-gram-fp-17zd990-compat)" ge 0.3.0 ||
    fail 'Update the runtime driver before migrating.'
safe_dir "$base" || fail 'Unsafe base directory.'
safe_dir "$dir" || fail 'Unsafe local key directory.'
if ! exists "$store"; then
    [[ $1 == migrate ]] || fail 'No credential store.'
    install -d -m 0700 "$store"
fi
safe_dir "$store" || fail 'Expected a private, root-owned credential store.'
if [[ $1 == check ]]; then
    safe_file "$flag" || fail 'TPM migration is incomplete.'
    if exists "$key"; then fail 'The original plaintext key path still exists.'; fi
    restore=1
    verify
    echo 'TPM-only mode verified. No legacy key file.'
    exit 0
fi
if exists "$flag" || exists "$cred"; then
    fail 'TPM state already exists. Run check. Existing files were not overwritten.'
fi
safe_file "$key" && [[ $(stat -c %s "$key") == 32 ]] || fail 'Expected a protected 32-byte key.'
for location in /etc/credstore /run/credstore /usr/lib/credstore /run/credstore.encrypted /usr/lib/credstore.encrypted; do
    if exists "$location/$id"; then fail 'A credential with the same name already exists.'; fi
done
probe
restore=1
session
stage=$(mktemp -d "$store/.lg-gram-fp.XXXXXXXX")
seal "$key" "$stage/$id"
compare "$stage/$id" "$key" || fail 'Unsealed credential differs from existing key.'
echo 'Existing key verified through the TPM. No replacement key was generated.'
# Publish the verified encrypted file atomically and durably, without overwriting.
ln -- "$stage/$id" "$cred"
published=1
unlink "$stage/$id"
sync -f "$store"
verify
compare "$cred" "$key" || fail 'Final key comparison failed.'
safe_file "$key" && [[ $(stat -c %s "$key") == 32 ]] || fail 'Key metadata changed.'
# Refuse downgrade even if the encrypted file is later lost.
(set -o noclobber; printf 'systemd-tpm2\n' > "$flag")
marked=1
sync -f "$dir"
# From here the encrypted credential is the recovery path. Never remove it on error.
commit=1
dd if=/dev/zero of="$key" bs=32 count=1 conv=notrunc,fsync oflag=nofollow status=none
unlink "$key"
sync -f "$dir"
echo 'Original plaintext file removed. No separate backup was created.'
verify
echo 'TPM-only migration completed and verified after a full service restart.'
