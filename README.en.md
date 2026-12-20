# LG gram 17ZD990 fingerprint driver

[한국어 (KR)](README.md) · **English (EN)** · [日本語 (JP)](README.ja.md)

[First pairing](docs/first-use.en.md) · [Troubleshooting and login settings](docs/troubleshooting.en.md) · [Security and reports](SECURITY.md#en) · [TPM 2.0](docs/tpm2.en.md) · [Optional pairing repair at boot](docs/autopair.en.md)

An experimental `libfprint` TOD plugin for the built-in Goodix SPI reader on the LG gram **17ZD990-VX5BK**. It lets you enroll fingerprints with Ubuntu's `fprintd` and unlock a GNOME session. This is an independent community project.

> [!NOTE]
> If the reader stops responding after sleep, see [recovery after suspend](docs/resume.en.md). The `v0.5.1` fix ships separately as `fprintd-resume-fix`. It preserves the existing pairing and enrolled prints.

> [!WARNING]
> **Read before installing.** **TPM 2.0 registration is required.** The sensor must match the TPM-protected key. Initial pairing replaces the existing sensor key and **erases and rewrites the same version of the sensor application**. Windows Hello may stop working, and an interrupted write may leave the reader unusable. The tool cannot restore the original key. If you need to preserve the current pairing, stop after the platform check and build. The runtime `.deb` has no key or firmware programming code.

## 1. Check compatibility

| Component | Required or tested value |
| --- | --- |
| Product / board | `17ZD990-VX5BK` / `17Z990` |
| BIOS | `W1ZD1210 X64` |
| Sensor / GPIO | `GXFP5A8B` (SPI 0.0) / `INT34BB:00` |
| Sensor application | `GF3268_GM168SEC_APP_20011` |
| OS | Ubuntu 26.04 LTS amd64 with GNOME. Tested on 26.04.1 with kernel `7.0.0-48-generic` |
| Fingerprint stack | Ubuntu `libfprint 1.95.1+tod1`, `fprintd 1.94.5` |
| Key protection | TPM 2.0, `/dev/tpmrm0` and systemd 259 with TPM support |

Get the `v0.5.1` source below. If you already have the source, run the platform check from the directory containing `README.md`.

```bash
git clone https://github.com/assdaxan/lg-gram-fingerprint-17zd990.git
cd lg-gram-fingerprint-17zd990
git checkout --detach v0.5.1
```

This check reads system information without opening the sensor.

```bash
./check-system.sh
```

Continue only if you see `Platform matches`. **Firmware and pairing are checked separately.** Stop on other models, BIOS versions or USB readers. Machines with the same ACPI ID may use different GPIO wiring.

<a id="build"></a>

## 2. Build as an ordinary user

```bash
sudo apt update
sudo apt install --no-install-recommends build-essential meson ninja-build pkg-config \
  python3 libglib2.0-dev libssl-dev libopencv-dev libfprint-2-dev \
  libfprint-2-tod-dev libmbedtls-dev udev
./build-package.sh
(cd dist && sha256sum -c SHA256SUMS)
```

The build uses synthetic patterns and simulated devices. Look for `TOD registration verified` and `.deb: OK`. The generated `dist/SHA256SUMS` checks your local build output.

## 3. Choose your installation path

| Situation | What to do |
| --- | --- |
| Already using a TPM-protected pairing | Run `sudo ./setup/tpm2.sh check`. If successful, go to **step 4**. Keep the existing pairing. |
| Older driver using a plaintext key | **Stop before upgrading.** Follow the [legacy migration guide](docs/tpm2.en.md#legacy) first. |
| First use on this sensor | [Register a TPM credential](docs/tpm2.en.md), then follow [first pairing](docs/first-use.en.md). Return to **step 4** after `session=authenticated`. |
| You reinstalled Ubuntu, the reader stopped working after Windows, or you are unsure about pairing | [Check the key status](docs/troubleshooting.en.md) first. Enrolling a finger again cannot resolve a key mismatch. |

<a id="install"></a>

## 4. Install and check the driver

If `autopair` is already installed, [upgrade both packages together](docs/resume.en.md#upgrade).

```bash
sudo apt install --no-remove ./dist/lg-gram-fp-17zd990-compat_0.5.1_amd64.deb
fprintd-list "$USER"
```

Look for `Goodix GXFP5A8B fingerprint sensor`. An empty list of enrolled fingers is normal on a new installation. See [troubleshooting](docs/troubleshooting.en.md) for `No devices available`.

The package installs the TOD module, a diagnostic tool, udev rules and an `fprintd` service override. It leaves PAM, GDM and `sudo` policies unchanged. Stop if your package manager wants to remove other packages.

## 5. Enroll and verify

Run the commands **as the logged-in user**. This example uses the right index finger. Use the same finger name in both commands. To keep an existing enrollment, skip enrollment and go straight to verification.

```bash
fprintd-enroll -f right-index-finger
```

Start with your finger off the reader. Touch it with the pad of your finger, lift fully after each prompt and vary the position slightly. The driver enrolls 12 samples. A separate duplicate check may appear. After `enroll-completed`, run the following commands.

```bash
fprintd-list "$USER"
fprintd-verify -f right-index-finger
```

Check for `verify-match`. Run verification again and confirm that an unregistered finger is rejected.

GNOME screen unlock also needs Ubuntu’s `libpam-fprintd` module. Run the following only if it is missing. Installing the module can invoke Ubuntu’s PAM configuration manager.

```bash
sudo apt install --no-remove libpam-fprintd
```

**Make sure your account password works** before testing the lock screen with `Super+L`.

GNOME also supports enrollment under **Settings → System → Users → Fingerprint Login**. If a password prompt appears after you sign in, see [password at login and fingerprint on unlock](docs/troubleshooting.en.md#gnome).

## Required TPM 2.0 registration

Starting with `0.4.0`, the driver cannot create or read a persistent plaintext key. Registration stores only an encrypted credential protected by this laptop’s TPM. The package never generates or replaces a key. There is no separate recovery copy. Clearing the TPM, replacing the board, reinstalling the OS or losing the ciphertext can make the pairing unusable.

[TPM registration and checks](docs/tpm2.en.md)

## Optional pairing repair at boot

If the sensor pairing changes after using Windows, see the [optional package](docs/autopair.en.md). It is off by default. Once enabled, two identical mismatches at boot trigger a rewrite of the same app using your existing TPM key. This can disrupt Windows Hello. Writes require at least 30% battery on AC or 50% on battery power.

## Uninstall

If you opted in, [disable automatic repair](docs/autopair.en.md) first.

```bash
sudo apt remove lg-gram-fp-17zd990-compat
```

Removal preserves the sensor key and application, the TPM-encrypted credential, configuration and enrolled prints. It cannot restore Windows pairing. To delete your prints, use GNOME's fingerprint settings **before removing the driver**. Losing the encrypted credential may require another pairing.

## Test coverage and credits

On one laptop the sensor pairing no longer matched the Ubuntu TPM credential after the reader was used in Windows. Manual re-pairing in `0.4.0` with the same TPM key and app version restored authentication with the existing enrollment. The exact cause and timing of the change in Windows remain unknown.

In `0.5.0` we enabled the optional service and started it directly on that laptop. It reported a match with zero sensor writes, the encrypted credential was unchanged, and the existing print verified. Automatic writes and interrupted recovery were simulated. We have not tested a cold boot on this version, repeated Windows switching, other models, false acceptance rates or spoof resistance.

Based on [Viet Ngo's LG gram project](https://github.com/vietnqw/lg-gram-fingerprint-linux/tree/d4fe9345d3e7c3efc9892413d34b150db3a74380). [Development and tests](docs/development.md) · [Changes and credits](NOTICE) · [LGPL-2.1-or-later](LICENSE) · [MIT notice](LICENSES/goodix-fp-dump-MIT.txt)
