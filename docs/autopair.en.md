# Optional pairing repair at boot

[User guide](../README.en.md) · [한국어 (KR)](autopair.md) · **English (EN)** · [日本語 (JP)](autopair.ja.md)

Use this option if the sensor stops matching the Ubuntu TPM credential after using the reader in Windows. The regular driver cannot program a key or firmware. Boot checks require a separate package and explicit activation.

> [!WARNING]
> If two reads return the same pairing identifier and both disagree with Ubuntu, the service replaces the sensor pairing and erases and rewrites the same `20011` app without further prompts. Windows Hello may stop working. If Windows changes the pairing again on each visit, switching systems adds flash writes. Power loss can disable the sensor. Keep a working password or PIN for both systems.

## Install and enable

First [install the 0.5.2 runtime](../README.en.md#install) and verify your enrolled finger in Ubuntu. If the pairing already differs, start with [diagnostics](troubleshooting.en.md) and [manual pairing](first-use.en.md). Keep your existing TPM registration.

Install `cabextract` and `curl` as described in [first use](first-use.en.md). Skip the download line if both files are ready. You may also use a matching local CAB.

```bash
./setup/prepare.py --download
```

If you downloaded `lg-gram-fp-17zd990-autopair_0.5.2_amd64.deb` and `SHA256SUMS` from the [release](https://github.com/assdaxan/lg-gram-fingerprint-17zd990/releases/tag/v0.5.2) into `dist/`, verify them below. Once you see `OK` next to the `autopair` file, skip the build.

```bash
(cd dist && test -f lg-gram-fp-17zd990-autopair_0.5.2_amd64.deb && sha256sum --check --ignore-missing SHA256SUMS)
```

Only for a source build, install the [build dependencies](../README.en.md#build) and run the following.

```bash
assets="$HOME/.cache/lg-gram-fp-17zd990/20011"
LGFP_TEST_BLOBS="$assets" ./setup/build-autopair.sh
(cd dist && sha256sum -c SHA256SUMS.autopair)
```

Install the package. Activation is a separate step.

```bash
sudo apt install --no-remove ./dist/lg-gram-fp-17zd990-autopair_0.5.2_amd64.deb
```

Close the fingerprint settings window and allow about 30 seconds for `fprintd` to exit. The next command tests an authenticated sensor session before authorizing future repairs. It never writes to the sensor during activation.

```bash
sudo lg-gram-fp-autopair enable "$HOME/.cache/lg-gram-fp-17zd990/20011"
sudo lg-gram-fp-autopair status
```

Check for `boot=enabled`, `authorization=current`, `image=verified` and `pending=no`. The verified app and a digest of the **encrypted** systemd credential are kept in the root-only directory `/var/lib/lg-gram-fingerprint/autopair/`. The helper cannot register or store a plaintext key. Boot checks run offline.

## Check the next boot

The service runs once before `fprintd`, then exits. Substitute your enrolled finger for the example. Keep diagnostic logs local.

```bash
sudo journalctl -b -u lg-gram-fp-autopair.service --no-pager -n 20
fprintd-list "$USER"
fprintd-verify -f right-index-finger
```

| Result | Meaning and action |
| --- | --- |
| `autopair=matched` | Existing pairing matches. No sensor writes. |
| `autopair=repaired` | The app was rewritten and sensor authentication succeeded. Test your existing print. |
| `autopair=deferred` | Battery capacity must be at least 30% on AC or 50% on battery. Unreadable power status also defers writes. Restore adequate power and check the next boot. |
| `pending=yes` or an error | Start with [diagnostics](troubleshooting.en.md). An interrupted write or failed authentication after writing blocks further attempts across boots. Follow [manual recovery](first-use.en.md#recovery) and re-enable only after a working session is confirmed. |

Failed fingerprint matches, communication errors, TPM errors, unknown app versions and bootloader mode never trigger a repair. A maximum of one repair can start per boot. The service inhibits normal sleep, shutdown and lid actions during maintenance. Forced shutdown and loss of power remain possible. Use AC power when available.

## Disable or uninstall

The first command turns off automatic repair. The second removes the optional package.

```bash
sudo lg-gram-fp-autopair disable
sudo apt remove lg-gram-fp-17zd990-autopair
```

Disabling removes the staged app and authorization while preserving any pending marker. The TPM registration, installed sensor app and fingerprints remain in place. The previous Windows key cannot be restored. For upgrades, install matching versions of both packages together.
