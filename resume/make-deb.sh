#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-or-later
set -euo pipefail
umask 022
export LC_ALL=C.UTF-8
root="$PWD/package/tree"
lib=/usr/libexec/fprintd-resume-fix
unit=/usr/lib/systemd/system/fprintd.service.d/60-resume-fix.conf
doc=/usr/share/doc/fprintd-resume-fix
deb=fprintd-resume-fix_1.94.5-4+resume1_amd64.deb
mkdir -p "$root/DEBIAN" "$root$lib" "$root$doc" "$(dirname "$root$unit")"
cat >"$root/DEBIAN/control" <<'END'
Package: fprintd-resume-fix
Version: 1.94.5-4+resume1
Architecture: amd64
Section: admin
Priority: optional
Maintainer: Local system administrator <root@localhost>
Depends: fprintd (>= 1.94.5-4), libfprint-2-2 (>= 1:1.94.9), libglib2.0-0t64 (>= 2.64), libpolkit-gobject-1-0 (>= 0.99), libc6 (>= 2.34), systemd
Description: Recover fingerprint reader after interrupted authentication on resume
 Retry a deferred close for a released device. Preserve the distribution
 binaries and use the vendor daemon if the covered base files change.
END
cat >"$root/DEBIAN/postinst" <<'END'
#!/bin/sh
set -eu
if [ "$1" = configure ] && [ -d /run/systemd/system ]; then
    /usr/bin/systemctl daemon-reload
fi
END
cat >"$root/DEBIAN/postrm" <<'END'
#!/bin/sh
set -eu
case "$1" in
    remove|purge|abort-install|disappear)
        if [ -d /run/systemd/system ]; then
            /usr/bin/systemctl daemon-reload
        fi
        ;;
esac
END
chmod 0755 "$root/DEBIAN/postinst" "$root/DEBIAN/postrm"
install -m0755 stage/usr/libexec/fprintd "$root$lib/fprintd"
cat > "$root$lib/select-daemon" <<'END'
#!/bin/sh
# Use the vendor daemon after a base update or if our private copy is missing.
set -u
if [ -x /usr/libexec/fprintd-resume-fix/fprintd ] &&
   /usr/bin/sha256sum --check --status /usr/libexec/fprintd-resume-fix/files.sha256; then
    exec /usr/libexec/fprintd-resume-fix/fprintd "$@"
fi
echo "fprintd-resume-fix: base or local files changed, using Ubuntu fprintd" >&2
exec /usr/libexec/fprintd "$@"
END
chmod 0755 "$root$lib/select-daemon"
{
  printf '%s  %s\n' '42303b7e2435a4d797c8dceb5861b40fb5d3d51a16455372b9a9f3c2561dfaec' '/usr/libexec/fprintd'
  printf '%s  %s\n' 'da6722b0404c3a8e4ab3b3a6247be0bf9f0e8bf10f99e9f9457004f8a202c050' '/usr/lib/systemd/system/fprintd.service'
  printf '%s  %s\n' "$(sha256sum "$root$lib/fprintd" | cut -d ' ' -f1)" "$lib/fprintd"
} >"$root$lib/files.sha256"
cat >"$root$unit" <<'END'
# Keep the Ubuntu unit, device access policy, credential and all sandbox settings.
[Service]
ExecStart=
ExecStart=/usr/libexec/fprintd-resume-fix/select-daemon
END
install -m0644 src/fprintd/debian/copyright "$root$doc/copyright"
gzip -n -9 <package/fprintd-deferred-close.patch >"$root$doc/fprintd-deferred-close.patch.gz"
gzip -n -9 >"$root$doc/changelog.Debian.gz" <<'END'
fprintd-resume-fix (1.94.5-4+resume1) local; urgency=medium

  * Retry BUSY close on the released device after resume or on next claim.
  * Handle a claim that races the recovery and allow one close at a time.
  * Preserve Ubuntu's original daemon, D-Bus and PAM configuration.

 -- Local system administrator <root@localhost>  Sun, 20 Dec 2026 16:00:00 +0900
END
cat >"$root$doc/README" <<'END'
Local fprintd resume fix for Ubuntu 26.04, fprintd 1.94.5-4 (amd64).
The Ubuntu service is unchanged except for its executable. The drop-in does
not modify authentication rules, enrolled fingers, firmware or pairing.
The launcher uses the original Ubuntu daemon if the original binary, base
unit, or local daemon no longer matches the tested build. A version change
therefore requires review before continuing to use this local patch.
Remove the fprintd-resume-fix package to return to the original unit.
Daemon reloads take effect upon the next D-Bus activation. The package does
not interrupt a running authentication.
END
(cd "$root" && find usr -type f -print0 | LC_ALL=C sort -z | xargs -0 md5sum > DEBIAN/md5sums)
du -sk "$root/usr" | awk '{print "Installed-Size: "$1}' >> "$root/DEBIAN/control"
find "$root" -type d -exec chmod 0755 {} +
export SOURCE_DATE_EPOCH=1797750000
dpkg-deb --root-owner-group --build "$root" "package/$deb"
dpkg-deb --info "package/$deb" | head -18
dpkg-deb --contents "package/$deb" | grep -v '/$'
