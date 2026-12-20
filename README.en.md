# LG gram 17ZD990 fingerprint driver

[한국어 (KR)](README.md) · **English (EN)** · [日本語 (JP)](README.ja.md)

[First pairing](docs/first-use.en.md) · [Troubleshooting and login settings](docs/troubleshooting.en.md) · [Security and reports](SECURITY.md#en) · [TPM 2.0](docs/tpm2.en.md) · [Optional pairing repair at boot](docs/autopair.en.md)

An experimental `libfprint` TOD plugin for the built-in Goodix SPI reader on the LG gram **17ZD990-VX5BK**. It lets you enroll fingerprints with Ubuntu's `fprintd` and unlock a GNOME session. This is an independent community project.

> [!NOTE]
> **[v0.5.2](https://github.com/assdaxan/lg-gram-fingerprint-17zd990/releases/tag/v0.5.2) gets the reader ready sooner after you open the lid.** The driver skips unnecessary resets when the sensor responds and retries once with a reset on timeout. Existing pairing and enrolled fingerprints are preserved.
>
> If the reader stops responding after suspend, see the [separate `fprintd-resume-fix` package](docs/resume.en.md). If you installed it with `v0.5.1`, keep that version.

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

Use the compatibility check and setup tools from the `v0.5.2` source. If you already have that version, start with `./check-system.sh` in the repository root.

```bash
git clone https://github.com/assdaxan/lg-gram-fingerprint-17zd990.git
cd lg-gram-fingerprint-17zd990
git checkout --detach v0.5.2
```

This check reads system information without opening the sensor.

```bash
./check-system.sh
```

Continue only if you see `Platform matches`. **Firmware and pairing are checked separately.** Stop on other models, BIOS versions or USB readers. Machines with the same ACPI ID may use different GPIO wiring.

<a id="build"></a>

## 2. Get the driver package

### Use the prebuilt package

Download the driver `lg-gram-fp-17zd990-compat_0.5.2_amd64.deb` and `SHA256SUMS` from the [v0.5.2 release](https://github.com/assdaxan/lg-gram-fingerprint-17zd990/releases/tag/v0.5.2). Create `dist/` in the source directory and put both files there. If `autopair` is already installed, download `lg-gram-fp-17zd990-autopair_0.5.2_amd64.deb` there too.

```bash
(cd dist && test -f lg-gram-fp-17zd990-compat_0.5.2_amd64.deb && sha256sum --check --ignore-missing SHA256SUMS)
```

**Check for `OK` next to every package you intend to install.** `--ignore-missing` skips files you did not download. If your pairing already works, skip the build tools and go to **step 3**.

### Install build dependencies

Install these dependencies to build the [first pairing tool](docs/first-use.en.md) or the driver. For a first installation with a prebuilt driver, install the dependencies and go to **step 3**.

```bash
sudo apt update
sudo apt install --no-install-recommends build-essential meson ninja-build pkg-config \
  python3 libglib2.0-dev libssl-dev libopencv-dev libfprint-2-dev \
  libfprint-2-tod-dev libmbedtls-dev udev
```

### Build the driver from source as an ordinary user

```bash
./build-package.sh
(cd dist && sha256sum -c SHA256SUMS)
```

The build uses synthetic patterns and simulated devices. Look for `TOD registration verified` and `.deb: OK`. The generated `dist/SHA256SUMS` checks your local build output.

To update an existing `autopair` installation from source, also run `./setup/build-autopair.sh`. Both package versions must match.

## 3. Choose your installation path

| Situation | What to do |
| --- | --- |
| First use on this sensor | [Register a TPM credential](docs/tpm2.en.md), then follow [first pairing](docs/first-use.en.md). Return to **step 4** after `session=authenticated`. |
| You have already registered a TPM credential and paired the sensor | Run `sudo ./setup/tpm2.sh check`. If it succeeds, go to **step 4** without repeating registration or pairing. |
| You reinstalled Ubuntu, the reader stopped working after Windows, or you are unsure about pairing | [Check the key status](docs/troubleshooting.en.md) first. Enrolling a finger again cannot resolve a key mismatch. |
| You use a legacy plaintext key or see `Legacy key found` | **Stop the upgrade** and read the [migration guide](docs/tpm2.en.md#legacy) first. |

If the TPM check fails, stop the installation and follow the [TPM guide](docs/tpm2.en.md). Leave existing key files in place.

<a id="install"></a>

## 4. Install and check the driver

Finish any fingerprint authentication or enrollment. **Choose one install command.** For the driver alone, run the following.

```bash
sudo apt install --no-remove ./dist/lg-gram-fp-17zd990-compat_0.5.2_amd64.deb
```

If `autopair` is already installed, update **both packages together**. Faster startup does not require installing or enabling this optional feature.

```bash
sudo apt install --no-remove ./dist/lg-gram-fp-17zd990-compat_0.5.2_amd64.deb \
  ./dist/lg-gram-fp-17zd990-autopair_0.5.2_amd64.deb
```

After installation, check the reader as the logged-in user.

```bash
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

The registration tool protects the pairing key with this laptop’s TPM 2.0 and saves only the encrypted credential to disk. The driver receives the key from `systemd` and never generates or replaces it.

There is no separate recovery copy. Clearing the TPM or replacing the motherboard can make the pairing unusable. The same applies if you delete the encrypted credential or lose it when reinstalling the OS.

[TPM registration and checks](docs/tpm2.en.md)

## Optional pairing repair at boot

If the sensor pairing changes after using Windows, see the [optional package](docs/autopair.en.md). It is off by default. Once enabled, two identical mismatches at boot trigger a rewrite of the same app using your existing TPM key. This can disrupt Windows Hello. Writes require at least 30% battery on AC or 50% on battery power.

## Uninstall

If you opted in, [disable automatic repair](docs/autopair.en.md) first.

```bash
sudo apt remove lg-gram-fp-17zd990-compat
```

Removal preserves the sensor key and application, the TPM-encrypted credential, configuration and enrolled prints. It cannot restore Windows pairing. To delete your prints, use GNOME's fingerprint settings **before removing the driver**. Losing the encrypted credential may require another pairing.

<a id="timing"></a>

## Test coverage and credits

We compared **reader startup time** on one 17ZD990-VX5BK using `0.5.0` and a pre-release build of the driver code shipped in `v0.5.2`. The medians below end when `fprintd` returns from `Claim`. They exclude finger placement, matching and screen unlock.

| Scenario | 0.5.0 | 0.5.2 pre-release | Reduction |
| --- | ---: | ---: | ---: |
| Start the service and open the reader (3 runs each) | 2.362 s | 1.156 s | 51.1% |
| Reopen with the service running (6 runs each) | 1.066 s | 0.348 s | 67.4% |

With `0.5.0`, we enabled automatic repair on one laptop and started the boot service manually. The sensor key matched the TPM-protected key, so the service wrote nothing to the sensor. The encrypted credential was unchanged, and we successfully verified a previously enrolled fingerprint.

On one laptop, the sensor and Ubuntu TPM credential no longer matched after Windows use. We could not establish when or why the pairing changed. See [diagnostics](docs/troubleshooting.en.md).

We tested automatic writes and recovery after an interrupted write only with a simulated sensor. We have not tested cold boots, repeated switching between Windows and Ubuntu, other models, false acceptance rates or spoof resistance.

Based on [Viet Ngo's LG gram project](https://github.com/vietnqw/lg-gram-fingerprint-linux/tree/d4fe9345d3e7c3efc9892413d34b150db3a74380). [Development and tests](docs/development.md) · [Copyright notices](NOTICE) · [LGPL-2.1-or-later](LICENSE) · [MIT notice](LICENSES/goodix-fp-dump-MIT.txt)
