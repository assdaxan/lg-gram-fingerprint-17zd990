#!/bin/bash
# SPDX-License-Identifier: LGPL-2.1-or-later
# Exercise the exact shell guard as an ordinary user with synthetic files only.
set -euo pipefail
umask 077
cd "$(dirname "$0")/.."
source packaging/tpm-guard.sh
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
lgfp_store=$scratch/store
lgfp_cred=$lgfp_store/$lgfp_id
lgfp_base=$scratch/state
export CREDENTIALS_DIRECTORY=$scratch/unit
mkdir -m 0700 "$lgfp_store" "$lgfp_base" "$CREDENTIALS_DIRECTORY" "$scratch/bin"
export PATH="$scratch/bin:/usr/bin:/bin"

# Simulate root ownership only. Keep real modes, link counts, sizes and file types.
cat > "$scratch/bin/stat" <<'SCRIPT'
#!/bin/sh
set -eu
case "$2" in
    %u:%g:*) exec /usr/bin/stat -c "0:0:${2#%u:%g:}" -- "$3" ;;
    *) exec /usr/bin/stat "$@" ;;
esac
SCRIPT
cat > "$scratch/bin/systemd-run" <<'SCRIPT'
#!/bin/sh
set -eu
case " $* " in
    *" --property=LoadCredentialEncrypted=lg-gram-fp-pairing:$TEST_CIPHERTEXT "*) ;;
    *) exit 1 ;;
esac
[ "$TEST_DELIVERY" = yes ] || exit 1
while [ "$#" -gt 0 ] && [ "$1" != /bin/sh ]; do shift; done
[ "$#" -eq 3 ] && [ "$2" = -ec ] || exit 1
exec "$@"
SCRIPT
chmod 0700 "$scratch/bin/"*
export TEST_CIPHERTEXT=$lgfp_cred TEST_DELIVERY=yes
have_tpm=yes
# shellcheck disable=SC2329 # Called from the sourced guard.
lgfp_platform_tpm() { [[ $have_tpm == yes ]]; }
reject() {
    if lgfp_require_tpm 2>/dev/null; then
        echo "Unexpected success for $1" >&2
        exit 1
    fi
}

live=$CREDENTIALS_DIRECTORY/$lgfp_id
reject 'missing ciphertext'
printf '%s\n' Whxqht+dQJax1aZeCGLxmgAAAAAAAAAAAAAAAAAAAAAAAAAA > "$lgfp_cred"
printf '%032d' 1 > "$live"
chmod 0400 "$live"
reject 'host-only format'
printf '%s\n' DHzAexF2RZGcSwvqCLwg/gAAAAAAAAAAAAAAAAAAAAAAAAAA > "$lgfp_cred"
lgfp_require_tpm
have_tpm=no
reject 'missing TPM'
have_tpm=yes
TEST_DELIVERY=no
reject 'failed decryption'
TEST_DELIVERY=yes
chmod 0644 "$lgfp_cred"
reject 'loose permissions'
chmod 0600 "$lgfp_cred"
ln "$lgfp_cred" "$scratch/extra"
reject 'hardlink'
unlink "$scratch/extra"
mkdir -m 0700 "$lgfp_base/private"
ln -s "$scratch/missing" "$lgfp_base/private/pairing.bin"
reject 'legacy symlink'
unlink "$lgfp_base/private/pairing.bin"
touch "$lgfp_base/private/pairing.bin"
reject 'legacy file'
unlink "$lgfp_base/private/pairing.bin"
lgfp_require_tpm
unlink "$live"
reject 'missing delivery'
head -c 32 /dev/zero > "$live"
chmod 0400 "$live"
reject 'zero value'
unlink "$live"
printf 'short' > "$live"
chmod 0400 "$live"
reject 'wrong size'
echo 'PASS: encrypted credential policy and simulated systemd delivery'
