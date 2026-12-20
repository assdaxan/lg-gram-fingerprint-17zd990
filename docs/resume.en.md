# Fingerprint recovery after suspend

[Main guide](../README.en.md) · [한국어 (KR)](resume.md) · **English (EN)** · [日本語 (JP)](resume.ja.md)

Use this fix if the reader normally works but stops responding or reports `already been opened` after you close the lid during authentication. If a busy device could not close during suspend, the patched `fprintd` checks that the previous client has released it and retries the close on resume or at the next claim. A new request then opens the device afresh.

The **driver** in `v0.5.2` makes the reader ready sooner. The separate **`fprintd-resume-fix`** package handles a device that cannot reopen after interrupted authentication. It is identical to the package in `v0.5.1`. If already installed, keep it along with your pairing and enrolled prints. For a key mismatch after Windows use, follow [diagnostics](troubleshooting.en.md).

## Install and verify

This package targets Ubuntu 26.04 amd64 with `fprintd 1.94.5-4`. All fingerprint readers on the system share this service. Check that you can sign in with your password and finish any authentication or enrollment first. Stop if the architecture or package version differs.

```bash
dpkg --print-architecture
dpkg-query -W fprintd
```

Download `fprintd-resume-fix_1.94.5-4+resume1_amd64.deb` and `SHA256SUMS` from the [release](https://github.com/assdaxan/lg-gram-fingerprint-17zd990/releases/tag/v0.5.2) into one directory. Run the following in that directory and check for **`OK` beside the fix package** before installing.

```bash
sha256sum --check --ignore-missing SHA256SUMS
```

```bash
sudo apt install --no-remove ./fprintd-resume-fix_1.94.5-4+resume1_amd64.deb
sha256sum --check /usr/libexec/fprintd-resume-fix/files.sha256
```

All three files must match. The change takes effect at the next service start. Close fingerprint settings and wait about 30 seconds for the idle service to exit before checking.

```bash
fprintd-list "$USER"
ps -p "$(systemctl show fprintd.service -p MainPID --value)" -o args=
```

Look for `/usr/libexec/fprintd-resume-fix/fprintd`. After waking the laptop, check that your enrolled finger unlocks it. Changes to Ubuntu’s daemon executable, its base service unit or the patched binary cause a fallback to Ubuntu’s daemon on the next start. Leave the checksum file intact and check compatibility with the new version.

## Remove

```bash
sudo apt remove fprintd-resume-fix
```

Ubuntu’s daemon takes over at the next service start. The driver and enrolled prints stay in place.

<a id="upgrade"></a>

## Upgrading the driver too

You can use the fix alone with driver `0.5.0`. Only if `autopair` is already installed, update it and the runtime together. Download the matching packages from the [release](https://github.com/assdaxan/lg-gram-fingerprint-17zd990/releases/tag/v0.5.2), then verify **both files** as above before running this command. If you do not use `autopair`, follow the [runtime installation guide](../README.en.md#install).

```bash
sudo apt install --no-remove ./lg-gram-fp-17zd990-compat_0.5.2_amd64.deb \
  ./lg-gram-fp-17zd990-autopair_0.5.2_amd64.deb
```

## Test scope

We verified fingerprint authentication and screen unlock after resume on one 17ZD990-VX5BK with the fix and driver `0.5.0`. We also measured [reader startup time](../README.en.md#timing) on the same machine with the 0.5.2 driver code.

When a simulated external reader was unplugged during sleep, both daemons still listed it three seconds after wake and refused to claim it. [Source and tests](development.md#resume)
