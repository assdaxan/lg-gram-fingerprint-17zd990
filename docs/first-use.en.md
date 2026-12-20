# First pairing

[Main guide](../README.en.md) · [한국어 (KR)](first-use.md) · **English (EN)** · [日本語 (JP)](first-use.ja.md) · [TPM 2.0](tpm2.en.md)

**Complete [TPM 2.0 registration and checks](tpm2.en.md) first.** Stop if `check` fails. The tool uses the existing TPM credential. It cannot generate or replace it, and it refuses to open the sensor without it.

Use this procedure only if you administer the 17ZD990-VX5BK and have decided to change its sensor pairing. Skip it when the driver already works.

> [!CAUTION]
> Pairing erases the sensor application, registers the TPM-protected key on the sensor, then reinstalls the same `20011` application. It cannot back up or restore your original Windows key. Windows Hello may stop working. Using the reader in Windows may change its pairing again. Repeated switching between operating systems remains untested. An interrupted write may disable the sensor and require manufacturer support.

## 1. Prepare and check status

- Complete the [platform check and package preparation](../README.en.md#build) and install the build dependencies for the first pairing tool. Run all commands from the repository root.
- Check that you can log in with your Ubuntu password. For dual boot, also have an alternative way to log in to Windows.
- A write requires at least 30% battery on AC or 50% on battery power. AC power is recommended. Keep the lid open and ensure there is no scheduled shutdown or restart.
- Review anything you will run as root, especially the [wrapper](../setup/first-use.sh) and [confirmation logic](../setup/main.c). Build without `sudo`.

```bash
sudo apt install --no-install-recommends cabextract curl ca-certificates kmod systemd util-linux diffutils
./setup/build.sh
sudo ./setup/first-use.sh status
```

`status` temporarily binds the SPI driver if necessary, resets the sensor and reads its status. It does not sample a finger, change the key or write firmware. Close fingerprint settings and keep your finger off the sensor.

| Output | Next step |
| --- | --- |
| `firmware=GF3268_GM168SEC_APP_20011`, `matching_tpm_key=no` | The registered TPM key does not match the sensor. Continue only if you accept the risks. |
| Same application, `matching_tpm_key=yes` | If the configuration is present, go to [package installation](../README.en.md#install). If only the configuration is missing, the procedure below copies it and skips sensor writes. |
| `firmware=MILAN_GM168SEC_IAP_20003` | Stop ordinary setup. See [interrupted setup](#recovery). |
| Other firmware, unsupported machine, permission error or no response | Stop. Keep the platform and checksum guards in place. |

## 2. Verify vendor files and run a simulation

The Git repository and `.deb` exclude proprietary binaries and firmware. Review the terms for [Goodix 3.1.100.320 on Microsoft Update](https://www.catalog.update.microsoft.com/Search.aspx?q=ACPI%5CGXFP5A8B) and use a copy you are authorized to use. Choose **one** of the following two methods.

```bash
./setup/prepare.py --download
```

If you already have the identical CAB, use this command instead, adjusting the path.

```bash
./setup/prepare.py --cab "$HOME/Downloads/goodix.cab"
```

The tool checks the CAB, `Wbdi.dll`, configuration and application against [pinned SHA-256 values](../setup/prepare.py). It never runs the DLL. It saves just two files in your private cache. If verification fails, stop. Do not substitute a different image or edit the checksums.

```bash
./build-setup/setup/mock-pair "$HOME/.cache/lg-gram-fp-17zd990/20011/firmware.bin"
```

Look for `PASS mock`. This simulation tests the transaction sequence and error handling. It cannot guarantee a successful hardware write. No persistent sensor changes have been made so far.

## 3. Apply the pairing

> [!WARNING]
> The next step can change the pairing and sensor application. Stop if you need to keep the existing key. Keep AC connected and the lid open. Do not shut down during the operation.

```bash
sudo ./setup/first-use.sh pair "$HOME/.cache/lg-gram-fp-17zd990/20011"
```

If a change is needed, a warning appears. **Press Enter to cancel.** To proceed, type the exact confirmation phrase shown in the terminal. Setup skips sensor writes when the pairing matches and stops if the TPM credential cannot be delivered.

After `session=authenticated`, return to [step 4](../README.en.md#install) to install the driver and enroll. This message confirms the sensor session. Fingerprint enrollment is separate. After setup, you may remove the cached `firmware.bin` and `sensor-config.bin`. **Keep the encrypted TPM credential and the files under `/var/lib/lg-gram-fingerprint`.**

<a id="recovery"></a>

## Interrupted setup

1. **Keep the encrypted TPM credential and both verified files.** Maintain power and avoid automatic retries.
2. Run `sudo ./setup/first-use.sh status` once. If the application is `20011` and the key matches, investigate configuration, package or session errors without rewriting the sensor.
3. Only consider the recovery command below after **an interrupted operation with this tool**, if the sensor reports `MILAN_GM168SEC_IAP_20003` and the original TPM credential from that attempt is intact. Recovery also writes the key and application. It neither creates a fresh key nor restores the old Windows pairing.

```bash
sudo ./setup/first-use.sh resume "$HOME/.cache/lg-gram-fp-17zd990/20011"
```

If the sensor is unresponsive, a file is missing or the device history is unclear, stop and ask the manufacturer for help. Recovery has been tested on a simulated sensor. Read the [reporting guidelines](../SECURITY.md#en) before opening an issue.
