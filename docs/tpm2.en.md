# TPM 2.0 registration and checks

[User guide](../README.en.md) · [한국어 (KR)](tpm2.md) · **English (EN)** · [日本語 (JP)](tpm2.ja.md)

TPM 2.0 registration is required since `0.4.0`. It protects the Ubuntu pairing key without modifying the sensor, writing firmware or enrolling fingerprints. Keep a working password login. Review the [registration tool](../setup/tpm2.sh) and [checks](../packaging/tpm-guard.sh) before running them from the repository root.

> [!WARNING]
> **There is no separate recovery copy.** Clearing the TPM or replacing the motherboard can make the key inaccessible even if you keep the ciphertext. Reinstalling the OS can erase the ciphertext. If you have used this driver before, check the existing registration first.

## Existing TPM users and checks after reboot

```bash
sudo ./setup/tpm2.sh check
```

`TPM-only credential verified` confirms registration. If fingerprint authentication already worked, [upgrade the driver](../README.en.md#install). Skip registration and pairing. The check verifies the envelope format, permissions, TPM decryption and delivery of a 32-byte credential to a service. Use [diagnostics](troubleshooting.en.md) to check the match with the sensor.

<a id="legacy"></a>

## Upgrading from a plaintext key

If you see `Legacy key found`, stop the upgrade. **Keep the old file in place.** With the old driver and fingerprint authentication working, follow the [v0.3.0 migration guide](https://github.com/assdaxan/lg-gram-fingerprint-17zd990/blob/v0.3.0/docs/tpm2.en.md) using that version’s tool. Then run `check` from this version before upgrading. If both forms exist or the previous state is unclear, stop and investigate.

## First use on this sensor

Complete the [platform check and package preparation](../README.en.md#build) first. `probe` encrypts a disposable random sample, tests decryption in a fresh service and removes the temporary ciphertext. Stop on failure.

```bash
systemd-analyze has-tpm2
sudo ./setup/tpm2.sh probe
```

Run registration once, only on a new installation. `register` generates 32 random bytes in memory and passes them to the encryption tool over an anonymous pipe. After verification, it publishes the encrypted credential without overwriting existing files. It refuses to generate a key when an existing credential or driver state is detected.

```bash
sudo ./setup/tpm2.sh register
sudo ./setup/tpm2.sh check
```

After a successful check, continue to [first pairing](first-use.en.md). If interrupted, run `check` first. Do not delete files or clear the TPM to troubleshoot a failure.

## Protection and limits

- `systemd-creds --with-key=tpm2` produces the **ciphertext** at `/etc/credstore.encrypted/lg-gram-fp-pairing`. The driver never persists the plaintext pairing key. `/var/lib/lg-gram-fingerprint/sensor-config.bin` contains separate sensor settings. Both files survive package removal.
- [systemd credentials](https://systemd.io/CREDENTIALS/) deliver the decrypted key to the service. The key exists in memory during use. Swap and core dumps are restricted. Missing TPM support never selects a plaintext file or host-only key.
- To keep compatibility with existing TPM enrollments, the driver uses no [PCR binding](https://www.freedesktop.org/software/systemd/man/latest/systemd-creds.html). An administrator or someone able to boot another OS on the same machine may be able to access the key. Review disk encryption and boot security. Fingerprint templates and the GNOME keyring are separate. [Security guide](../SECURITY.md#en)
