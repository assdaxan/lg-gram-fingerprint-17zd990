# Protect an existing pairing key with TPM 2.0

[User guide](../README.en.md) · [한국어 (KR)](tpm2.md) · **English (EN)** · [日本語 (JP)](tpm2.ja.md)

This optional feature requires Ubuntu 26.04 and driver `0.3.0` or later. It changes how the host stores the existing 32-byte pairing key. The sensor key, sensor application and enrollments stay intact. **A package upgrade alone does not migrate the key.**

> [!WARNING]
> A successful migration overwrites and unlinks the original plaintext file. **No separate recovery copy is created.** Clearing the TPM, replacing the motherboard or losing the encrypted file can make the key unrecoverable. Pairing again may be necessary. Overwriting a file does not guarantee removal of residual SSD blocks or older backups.

## Before migrating

Complete the [normal installation](../README.en.md#install) and confirm that the reader works. Keep password login available. Finish any fingerprint operations and close GNOME fingerprint settings. Review the [migration code](../setup/migrate-tpm2.sh) in a trusted checkout and run commands from its root.

```bash
systemd-analyze has-tpm2
sudo ./setup/migrate-tpm2.sh probe
```

`probe` generates temporary random data, encrypts it with the TPM and verifies decryption by a separate system service. Only proceed if this succeeds.

## Migrate once

```bash
sudo ./setup/migrate-tpm2.sh migrate
```

The tool authenticates to the sensor with the original key and creates a TPM-protected credential. It compares the decrypted key with the original in a separate service, checks sensor authentication through the new path and verifies device discovery. It then removes the original, restarts the service and checks again. Look for `TPM-only migration completed`.

## Check after migration or reboot

```bash
sudo ./setup/migrate-tpm2.sh check
fprintd-list "$USER"
fprintd-verify
```

`check` verifies the absence of the plaintext file and briefly stops the fingerprint service to test the sensor. After `TPM-only mode verified`, use an enrolled finger to confirm `verify-match`. Do not repeat `migrate` or initial pairing after migration. In case of errors, use password login, preserve the encrypted credential and mode file, and avoid clearing the TPM.

## Protection and limits

- The credential created with `systemd-creds --with-key=tpm2` resides at `/etc/credstore.encrypted/lg-gram-fp-pairing`. The mode marker is `/var/lib/lg-gram-fingerprint/private/tpm2`. Package removal preserves both files and `sensor-config.bin`.
- `fprintd` receives a decrypted key at runtime via [systemd credentials](https://systemd.io/CREDENTIALS/). The service restricts swapping and core dumps. TPM mode disables automatic fallback to `pairing.bin` and blocks first-use pairing.
- The credential is not bound to [boot measurements (PCRs)](https://www.freedesktop.org/software/systemd/man/latest/systemd-creds.html). This limits exposure when the drive is removed. An administrator or someone booting another OS on the same machine may still obtain the key. Disk encryption is recommended.
- Fingerprint templates, the GNOME login keyring and Windows pairing remain separate. [Security notes](../SECURITY.md#en)
