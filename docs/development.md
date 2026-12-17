# 개발과 검증 · Development · 開発と検証

[한국어 사용 안내](../README.md) · [User guide](../README.en.md) · [日本語ガイド](../README.ja.md)

일반 빌드와 아래 시험은 실제 센서를 열지 않습니다. `setup/`의 첫 페어링 도구는 별도로 빌드합니다. 배포물에 제조사 자료나 등록 데이터를 넣지 마세요.

以下のテストは実機にアクセスしません。初回ペアリング用の `setup/` は別ビルドです。配布物にメーカーのファイルや登録データを含めないでください。

## Architecture

- `src/tod-geneva.c` registers a TOD driver with Ubuntu's stock libfprint. It keeps the `geneva` identifier and the previous template format. There is no replacement libfprint or kernel module.
- `src/device.c` checks the platform before using spidev and the GPIO v2 interface. `src/compat.c` restricts runtime commands. `src/sensor.c` authenticates with the TPM-protected credential, uploads volatile configuration and captures frames. The SPI session uses OpenSSL in memory, with the sensor's TLS 1.2 PSK suite. The runtime does not need a network connection.
- `src/match.cpp` and `src/sigfm/` extract and compare features on the host. The enrollment data contains feature templates. Test images are generated mathematically in `tests/ridges.h`.
- `setup/` contains the standalone TPM registration and first-use tools. The standard package build explicitly turns this target off. Only `setup/prepare.py --download` fetches a vendor file. No package hook runs it.

## TPM-only pairing since 0.4.0

The [TPM tool](tpm2.en.md) pipes 32 bytes of randomness directly into
`systemd-creds --with-key=tpm2` inside a service with swap and core dumps
disabled. It tests delivery before publishing the ciphertext with an exclusive
hard link and checks again afterwards. No tool persists plaintext, imports a key, reads a legacy file or replaces
an existing registration. The old 0.3.0 migration marker
is no longer needed. A remaining legacy key blocks setup and package installation.

The package embeds the read-only [TPM checks](../packaging/tpm-guard.sh)
into its pre-install script. The installed service, diagnostic and first-use
units all require the same absolute `LoadCredentialEncrypted=` path. The
credential reader accepts only those unit directories. It checks the
[systemd v259 credential format ID](https://github.com/systemd/systemd/blob/v259/src/shared/creds-util.h)
for `CRED_AES256_GCM_BY_TPM2_HMAC`. PID 1 verifies the authenticated envelope
and releases the key. Unknown formats fail closed. This policy assumes
trusted root and systemd. See the [security limits](../SECURITY.md#en).

## Offline verification

Install the [Ubuntu build dependencies](../README.en.md#build) first. Run the following without elevated privileges. No device access or existing pairing is required.

```bash
./build-package.sh
./setup/build.sh
python3 tests/check-docs.py
dpkg-deb --contents ./dist/*.deb
apt-get --simulate --no-remove install ./dist/*.deb
```

The runtime build runs protocol, OpenSSL, matcher, compatibility and simulated libfprint session tests. Mbed TLS 3.6 adds an independent client test. The build checks udev syntax, ELF exports and linkage, the extracted package contents and actual TOD type registration. The loader test never opens a sensor. The simulated session exercises enrollment, serialization, verification, identification, cancellation and failure paths.

The separate setup build checks synthetic key-wrapping vectors and key matching. Runtime tests cover credential formats, permissions, invalid keys, service paths and refusal before device access. For the complete transfer simulation, prepare the verified files as described in [first use](first-use.en.md) and run the following commands without `sudo`.

```bash
assets="$HOME/.cache/lg-gram-fp-17zd990/20011"
./build-setup/setup/mock-pair "$assets/firmware.bin"
LGFP_TEST_CONFIG="$assets/sensor-config.bin" LGFP_TEST_BLOBS="$assets" ./build-package.sh
```

The mock uses an in-memory sensor and a fixed synthetic key. It checks the verified image, wrong version and operation mode, rejected keys, interrupted transfer, recovery, idempotence and the final transfer checksum. The optional environment variables add a positive configuration test and compare extracted package files against both local vendor blobs.

## Before publishing

Review the staged file list, license notices and all history. Keep device data, build directories, distribution packages, local captures and vendor downloads out of Git. A local checksum verifies a build against its own manifest. It does not authenticate a publisher. For source releases, test a fresh clone and export the reviewed commit with `git archive`. See [security and disclosure](../SECURITY.md#en).
