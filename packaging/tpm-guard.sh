# SPDX-License-Identifier: LGPL-2.1-or-later
# Shared with the first-use tools. The build embeds this in preinst because
# package files are not unpacked yet. All checks are read-only.
lgfp_store=/etc/credstore.encrypted
lgfp_id=lg-gram-fp-pairing
lgfp_cred=$lgfp_store/$lgfp_id
lgfp_base=/var/lib/lg-gram-fingerprint

lgfp_exists() { [ -e "$1" ] || [ -L "$1" ]; }
lgfp_private_dir() {
    [ -d "$1" ] && [ ! -L "$1" ] && [ "$(stat -c %u:%g:%a "$1")" = 0:0:700 ]
}

lgfp_platform_tpm() {
    if [ ! -c /dev/tpmrm0 ] || [ -L /dev/tpmrm0 ] ||
        ! systemd-analyze has-tpm2 >/dev/null; then
        echo 'A usable TPM 2.0 and systemd TPM support are required.' >&2
        return 1
    fi
}

lgfp_no_legacy_key() {
    if lgfp_exists "$lgfp_base"; then
        lgfp_private_dir "$lgfp_base" || { echo 'Unsafe state directory.' >&2; return 1; }
        if lgfp_exists "$lgfp_base/private"; then
            lgfp_private_dir "$lgfp_base/private" ||
                { echo 'Unsafe legacy directory.' >&2; return 1; }
            # Presence check only. Never open, migrate, replace or delete the old key.
            if lgfp_exists "$lgfp_base/private/pairing.bin"; then
                echo 'Legacy key found. Complete TPM migration on v0.3.0 before upgrading.' >&2
                return 1
            fi
        fi
    fi
}

lgfp_tpm_envelope() {
    [ -f "$1" ] && [ ! -L "$1" ] && [ "$(stat -c %u:%g:%a:%h "$1")" = 0:0:600:1 ] ||
        return 1
    lgfp_size=$(stat -c %s "$1") || return 1
    [ "$lgfp_size" -gt 32 ] && [ "$lgfp_size" -le 65536 ] || return 1
    # The first 16 decoded bytes identify systemd's TPM2-only format.
    # This is just a type check. PID 1 must authenticate the complete envelope.
    lgfp_format=$(head -c 24 -- "$1" | base64 -d | od -An -tx1 -N16 | tr -d ' \n') || return 1
    [ "$lgfp_format" = 0c7cc07b117645919c4b0bea08bc20fe ]
}

lgfp_test_delivery() {
    lgfp_tpm_envelope "$1" || {
        echo 'Missing, unsafe or non-TPM credential. See the TPM 2.0 guide.' >&2
        return 1
    }
    # Validate in a fresh unit. Do not pass the secret to the calling shell.
    # shellcheck disable=SC2016 # Evaluated by the service shell.
    systemd-run --system --quiet --wait --pipe --collect --no-ask-password \
        --expand-environment=no --property=LimitCORE=0 --property=MemorySwapMax=0 \
        --property=NoNewPrivileges=yes --property=ProtectSystem=strict \
        --property=ProtectHome=yes --property="LoadCredentialEncrypted=$lgfp_id:$1" \
        /bin/sh -ec '
            file=$CREDENTIALS_DIRECTORY/lg-gram-fp-pairing
            [ -f "$file" ] && [ ! -L "$file" ] || exit 1
            [ "$(stat -c %u:%g:%a:%s:%h "$file")" = 0:0:400:32:1 ] || exit 1
            rc=0
            cmp -s -n 32 -- "$file" /dev/zero || rc=$?
            [ "$rc" -eq 1 ]
        ' || { echo 'TPM credential delivery failed.' >&2; return 1; }
}

lgfp_require_tpm() {
    lgfp_platform_tpm || return 1
    lgfp_no_legacy_key || return 1
    lgfp_private_dir "$lgfp_store" || {
        echo 'Missing or unsafe credential store. See the TPM 2.0 guide.' >&2
        return 1
    }
    lgfp_test_delivery "$lgfp_cred"
}
