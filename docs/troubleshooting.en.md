# Diagnostics and login settings

[Main guide](../README.en.md) · [First pairing](first-use.en.md) · [한국어 (KR)](troubleshooting.md) · **English (EN)** · [日本語 (JP)](troubleshooting.ja.md)

## Troubleshooting

[TPM registration and checks](tpm2.en.md)

Start with `fprintd-list "$USER"` in your own account. The service can exit when idle and start again on demand.

| Symptom | What to check |
| --- | --- |
| The reader stops responding after sleep or reports `already been opened` | See [recovery after suspend](resume.en.md). Keep the existing pairing. |
| No `Platform matches` | Check product, BIOS, GPIO and SPI paths. Stop on a different machine. |
| Missing `libfprint-2-tod-1` or `opencv4` during the build | Install the [build dependencies](../README.en.md#build) for Ubuntu 26.04 amd64, especially `libfprint-2-tod-dev` and `libopencv-dev`. |
| `A verified TPM 2.0 credential is mandatory` or service fails to start | Run `sudo ./setup/tpm2.sh check`. Read the [TPM guide](tpm2.en.md). Preserve existing keys and ciphertext. |
| `No devices available` | Close fingerprint settings and run the diagnostics below. Avoid installing a second TOD implementation for this device. |
| `spidev buffer too small` | Save your work and reboot. If another service loads the module first with a small buffer, the problem can recur. Do not force-unload an active module. |
| `Device was already claimed` or `in use` | Close GNOME's fingerprint settings and other fingerprint tools. Retry. |
| `enroll-retry-scan` or frequent failures | Clean the reader. Start with your finger off it, cover the center with your fingertip and lift fully after each touch. |
| `verify-match` succeeds but unlock fails | Check that `libpam-fprintd` is installed and GNOME fingerprint login is enabled. Run `gsettings get org.gnome.login-screen enable-fingerprint-authentication` as the logged-in user. Respect local policy when changing this setting. |

### Check the installed reader

These commands temporarily stop `fprintd` and reset the reader. Avoid running them during login, enrollment or verification. The last command starts the service again. Neither diagnostic enrolls fingers or changes sensor keys or firmware.

```bash
sudo systemctl stop fprintd.service
sudo lg-gram-fp-compat check
sudo lg-gram-fp-compat session
sudo systemctl start fprintd.service
```

- `final_status=ok` confirms that the status query completed. Also check for `matching_tpm_key=yes` and `session=authenticated`.
- `matching_tpm_key=no` indicates a mismatch between the sensor and the TPM-protected key. `public_key_detected=yes` indicates a public default that the driver rejects. Loosening permissions or enrolling again will not fix it.
- If the key matches but the session fails, check the configuration and sensor version. Avoid rewriting a device with an unexpected version or an unexplained failure.
- Review `journalctl -b -u fprintd.service --no-pager -n 30` locally. Post only a [sanitized error summary](../SECURITY.md#en) in public issues.

If the sensor pairing changes after using Windows, see [optional boot repair](autopair.en.md). Restore a working pairing manually before enabling it for the first time.

<a id="gnome"></a>

## Use a password for login and a fingerprint for unlock

A fingerprint sign-in does not supply PAM with the password for the [GNOME login keyring](https://wiki.gnome.org/Projects/GnomeKeyring/Pam). You may see another password prompt after reaching the desktop.

With Ubuntu 26.04 and GDM you can optionally **disable fingerprint authentication on the login screen only**. This affects new logins after boot or logout. The lock screen inside an existing session uses separate settings. Check local policy on managed devices.

1. Open `sudoedit /etc/gdm3/greeter.dconf-defaults`. Record the current values or save a copy.
2. In the existing `[org/gnome/login-screen]` section, add or update the following keys. Avoid duplicate sections or keys. Other authentication methods such as smart cards remain unchanged.

```ini
[org/gnome/login-screen]
enable-password-authentication=true
enable-fingerprint-authentication=false
```

3. Save your work and reboot normally. GDM reads the configuration at startup. Forcing a GDM restart may terminate your open session.
4. Sign in with the password, then test `Super+L` with a fingerprint. To undo, restore the previous values and reboot.

There is no need to empty the keyring password or edit `/etc/pam.d/common-auth`. [TPM protection of the sensor key](tpm2.en.md) leaves GNOME keyring and `sudo` authentication policies unchanged. [GNOME fingerprint login help](https://help.gnome.org/gnome-help/session-fingerprint.html)
