# SPDX-License-Identifier: LGPL-2.1-or-later
# Sourced only by the installed root commands. No secrets are passed to the shell.
base=/var/lib/lg-gram-fingerprint
state=$base/autopair
cred=/etc/credstore.encrypted/lg-gram-fp-pairing
unit=lg-gram-fp-autopair.service
lock=/run/lg-gram-fp-setup.lock
runtime=/run/lg-gram-fp-autopair
lib=/usr/lib/lg-gram-fp-17zd990-autopair
firmware_sha=226f0173ba2c61ba6df92f3d1ee15d3e2096646e78752c1a2d3314ccbda0c92f
config_sha=1d661034be3adda17e7c017389ec4fb12a574f52e2f16dc36a234e3fd0b4bda5
fail() { printf 'Autopair stopped: %s\n' "$*" >&2; exit 1; }
exists() { [[ -e $1 || -L $1 ]]; }
safe_dir() { [[ -d $1 && ! -L $1 && $(stat -c %u:%g:%a -- "$1") == 0:0:700 ]]; }
safe_file() { [[ -f $1 && ! -L $1 && $(stat -c %u:%g:%a:%h -- "$1") == 0:0:600:1 ]]; }
verify_file() {
    safe_file "$1" && [[ $(stat -c %s -- "$1") == "$2" ]] &&
        printf '%s  %s\n' "$3" "$1" | sha256sum -c --status
}
acquire_lock() {
    safe_file "$lock" || fail 'Missing or unsafe setup lock.'
    exec 9<"$lock"
    flock -n 9 || fail 'A maintenance operation is already running.'
}
validate_installation() {
    safe_dir "$base" && safe_dir /etc/credstore.encrypted && safe_file "$cred" ||
        fail 'Existing TPM registration required.'
    if exists "$base/private"; then
        safe_dir "$base/private" || fail 'Unsafe old state directory.'
        if exists "$base/private/pairing.bin"; then fail 'Legacy key found.'; fi
    fi
    verify_file "$base/sensor-config.bin" 256 "$config_sha" || fail 'Unexpected sensor configuration.'
}
# Only the digest of the encrypted systemd file is pinned. Nothing about the
# actual pairing key or its sensor-side identifier is recorded or printed.
seal_stamp() { sha256sum < "$cred" | cut -d ' ' -f 1; }
authorization_matches() {
    safe_dir "$state" && safe_file "$state/authorized" &&
        seal_stamp | cmp -s - "$state/authorized"
}
idle_sensor() {
    local active
    active=$(systemctl show -p ActiveState --value fprintd.service) || return 1
    [[ $active == inactive || $active == failed ]]
}
