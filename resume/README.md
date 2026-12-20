# Rebuild the optional fprintd resume package

This is the source for `fprintd-resume-fix_1.94.5-4+resume1_amd64.deb`.
The Ubuntu `fprintd` daemon sometimes leaves the device open when the client
goes away during suspend. The [patch](../patches/fprintd-deferred-close.patch)
to `src/device.c` defers a rejected close while the device is still open.
It retries after resume or before the next authorized claim. A second claim
cannot take a reserved session. A successful close precedes a fresh open.
This change preserves the matching algorithm and the PAM module.

## Build on Ubuntu 26.04 amd64

Install the build and virtual test dependencies. The Debian keyring lets
`dpkg-source` verify the maintainer signature on the Debian source descriptor.

```bash
sudo apt install --no-install-recommends build-essential dpkg-dev debian-keyring \
  patch curl xz-utils bzip2 meson ninja-build pkg-config gettext \
  libfprint-2-dev libglib2.0-dev libpolkit-gobject-1-dev libsystemd-dev \
  dbus-daemon python3 python3-gi python3-cairo python3-dbus python3-dbusmock \
  gir1.2-fprint-2.0 libxml2-utils
```

Run the following as a regular user from the project root or the top level
of the extracted `fprintd-resume-fix-source.tar.xz` release asset.

```bash
./resume/build.sh
```

The release archive includes the three Ubuntu source files under `source/`.
A Git checkout downloads them over HTTPS from the Ubuntu archive. Pass a
local directory as the only argument to use a separate offline copy.
The build checks [SHA-256 hashes](source.sha256) before unpacking, applies
the patch without fuzz and stages a stripped daemon. It builds the package
in a temporary directory and tests the extracted binary on a private D-Bus
with synthetic enrollments and a virtual reader. It also runs the upstream
daemon and utility suites against the build tree. The PAM module and its
tests are excluded. No system service is started or stopped.

The result appears under `dist/` after all tests pass. Toolchain and build
path differences can affect the ELF build ID and the package checksum.
The release manifest covers the published files only.

## Packaging and license

[make-deb.sh](make-deb.sh) creates a systemd drop-in and a launcher for
Ubuntu's `fprintd 1.94.5-4`. The launcher checks the Ubuntu executable,
the original unit and the private executable. A mismatch selects the
Ubuntu daemon. Maintainer scripts reload the unit metadata and leave
running authentication alone. No other package is built by this script.

The local patch, scripts and recovery tests are GPL-2.0-or-later.
See [COPYING](COPYING) and [upstream copyright and license details](copyright).
The source package contains the original source, Debian changes and notices.
