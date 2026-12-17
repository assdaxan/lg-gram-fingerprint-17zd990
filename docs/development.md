# 개발과 검증 · Development · 開発と検証

[한국어 사용 안내](../README.md) · [User guide](../README.en.md) · [日本語ガイド](../README.ja.md)

일반 빌드와 아래 시험은 실제 센서를 열지 않습니다. 처음 설치할 때만 필요한 `setup/`은 별도 빌드로 분리돼 있습니다. 배포물에 제조사 자료나 등록 데이터를 넣지 마세요.

以下のテストは実機にアクセスしません。初回ペアリング用の `setup/` は別ビルドです。配布物にメーカーのファイルや登録データを含めないでください。

## Architecture

- `src/tod-geneva.c` registers a TOD driver with Ubuntu's stock libfprint. It keeps the `geneva` identifier and the previous template format. There is no replacement libfprint or kernel module.
- `src/device.c` checks the platform before using spidev and the GPIO v2 interface. `src/compat.c` restricts runtime commands. `src/sensor.c` authenticates using the local key, uploads volatile configuration and captures frames. The SPI session uses OpenSSL in memory, with the sensor's TLS 1.2 PSK suite. The runtime does not need a network connection.
- `src/match.cpp` and `src/sigfm/` extract and compare features on the host. The enrollment data contains feature templates. Test images are generated mathematically in `tests/ridges.h`.
- `setup/` contains the optional, uninstalled maintenance code. The standard package build explicitly turns this target off. Only `setup/prepare.py --download` fetches a vendor file. No package hook runs it.

## TPM mode

Starting with 0.3.0, the host can migrate an existing key with the [TPM tool](tpm2.en.md).
The package itself never performs migration. A systemd credential is delivered to
`fprintd.service` and a transient diagnostic unit. These two services read a
root-only 32-byte credential from the systemd credentials directory. A missing
or inaccessible credential in TPM mode stops authentication. The setup tool
refuses to generate a new key in that state. Test migration only on a working,
authorized system. Offline tests cover the read-only credential format and
refusal paths using generated test values.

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

The separate setup build checks synthetic key-wrapping vectors, exclusive file creation, permissions, reuse and rejection of invalid keys. For the complete transfer simulation, prepare the verified files as described in [first use](first-use.en.md) and run the following commands without `sudo`.

```bash
assets="$HOME/.cache/lg-gram-fp-17zd990/20011"
./build-setup/setup/mock-pair "$assets/firmware.bin"
LGFP_TEST_CONFIG="$assets/sensor-config.bin" LGFP_TEST_BLOBS="$assets" ./build-package.sh
```

The mock uses an in-memory sensor and a fixed synthetic key. It checks the verified image, wrong version and operation mode, rejected keys, interrupted transfer, recovery, idempotence and the final transfer checksum. The optional environment variables add a positive configuration test and compare extracted package files against both local vendor blobs.

## Before publishing

Review the staged file list, license notices and all history. Keep device data, build directories, distribution packages, local captures and vendor downloads out of Git. A local checksum verifies a build against its own manifest. It does not authenticate a publisher. For source releases, test a fresh clone and export the reviewed commit with `git archive`. See [security and disclosure](../SECURITY.md#en).
