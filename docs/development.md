# 개발과 검증 · Development · 開発と検証

[한국어 사용 안내](../README.md) · [User guide](../README.en.md) · [日本語ガイド](../README.ja.md)

일반 빌드와 아래 시험은 실제 센서를 열지 않습니다. `setup/`의 첫 페어링 도구는 별도로 빌드합니다. 배포물에 제조사 자료나 등록 데이터를 넣지 마세요.

以下のテストは実機にアクセスしません。初回ペアリング用の `setup/` は別ビルドです。配布物にメーカーのファイルや登録データを含めないでください。

## Repository history

The initial 17ZD990 port (`28ffab4`) started from Viet Ngo’s [original driver](https://github.com/vietnqw/lg-gram-fingerprint-linux/tree/d4fe9345d3e7c3efc9892413d34b150db3a74380). The release history started separately at `1935f72`. Both histories are now available on `main`. Use `git log --first-parent main` to follow the releases or `git show 28ffab4` to inspect the early port.

Build from the repository root with [build-package.sh](../build-package.sh). The [packaging scripts](../packaging/postinst) and [first-use tools](../setup/build.sh) supersede the prototype’s Debian packaging and local key files. See [NOTICE](../NOTICE) for attribution.

## Architecture

- `src/tod-geneva.c` registers a TOD driver with Ubuntu's stock libfprint. It keeps the `geneva` identifier and the previous template format. There is no replacement libfprint or kernel module.
- `src/device.c` checks the platform before using spidev and the GPIO v2 interface. `src/compat.c` restricts runtime commands. `src/sensor.c` authenticates with the TPM-protected credential, uploads volatile configuration and captures frames. The SPI session uses OpenSSL in memory, with the sensor's TLS 1.2 PSK suite. The runtime does not need a network connection.
- `src/match.cpp` and `src/sigfm/` extract and compare features on the host. The enrollment data contains feature templates. Test images are generated mathematically in `tests/ridges.h`.
- `setup/` contains TPM registration, interactive first-use tools and the boot worker. The standard package build turns this target off. Only `setup/prepare.py --download` fetches a vendor file. No package hook runs it.
- The separate [boot package](autopair.en.md) contains the worker and a systemd unit. It has no firmware, first-use command, recovery mode or fingerprint enrollment tools. Its version must match the runtime. The [activation command](../autopair/control) requires an authenticated session and pins a digest of the encrypted credential.

## Sensor startup in 0.5.2

The TOD driver first asks the sensor for its firmware and pairing status.
A responsive sensor can skip the 430 ms GPIO reset at probe and again at
open. Each open checks the device afresh, negotiates a new TLS session and
uploads its configuration. No session or background frame survives close.

During this first attempt, the driver polls every 6 ms. An unchanged reply
needs a fresh acknowledgement for that command. A timeout triggers one full
reset with the original deadlines. Cancellation, mismatched firmware and
pairing errors stop startup immediately. Diagnostics, setup, capture retries
and the wait for a finger keep their usual timing.

The [session tests](../tests/test-session.c) count resets and handshakes
and simulate stale, delayed and missing replies. For measurements on the
target laptop, time service activation and device claim separately. A
successful claim precedes finger detection, matching and screen unlock.

The [startup measurements](../README.en.md#timing) compare 0.5.0 with
a local build of the same runtime code as 0.5.2 on one 17ZD990-VX5BK.
Each series started with `fprintd` inactive. Time from the first D-Bus
request through `GetDefaultDevice` and the first successful `Claim`,
then release the reader. Time two further `Claim` calls with the service
running, releasing after each. Let the service exit on its own between
series. The reported medians cover three series per build. This check
does not request a fingerprint scan.

<a id="resume"></a>

## Recovery after suspend in 0.5.1

The [separate daemon fix](resume.en.md) targets Ubuntu `fprintd 1.94.5-4`.
The new `/session/suspend-identify` test uses the TOD callbacks and an
in-memory transport. It reproduces a busy close during suspend and verifies
that closing the old handle on resume allows a fresh open, a match and a
rejection. The 0.5.1 release left the driver runtime unchanged.

Follow the [daemon build instructions](../resume/README.md) to build from
the Git checkout or the self-contained source bundle. The private bus tests
cover interrupted authentication and enrollment, overlapping claims,
consecutive cycles, removal during recovery and repeated sleep signals.

## Boot repair since 0.5.0

After explicit activation, the [oneshot service](../autopair/lg-gram-fp-autopair.service) runs before `fprintd`. It shares the setup lock, waits briefly for the two device nodes, and runs inside a [systemd inhibitor](https://www.freedesktop.org/software/systemd/man/latest/systemd-inhibit.html). The runtime cannot trigger repair on an authentication failure.

The [boot decision](../setup/autopair.c) and [provisioning routine](../setup/provision.c) each reset the sensor and sample the pairing status. The second read must confirm the same nonmatching identifier. An invalid response, failed digest calculation or changed identifier prevents erasure. The identifier never goes to disk or the journal.

The last gate checks the [power thresholds](../setup/policy.c) and reserves an empty file for the current boot and a durable pending marker. If a write fails or the new session cannot authenticate, the pending marker remains across reboots. Only the [service wrapper](../autopair/run) after successful sensor authentication or explicit reactivation with a working session clears it. There is no automatic recovery from bootloader mode.

## TPM-only pairing since 0.4.0

The [TPM tool](tpm2.en.md) pipes 32 bytes of randomness directly into
`systemd-creds --with-key=tpm2` inside a service with swap and core dumps
disabled. It tests delivery before publishing the ciphertext with an exclusive
hard link and checks again afterwards. No tool persists plaintext, imports a key, reads a legacy file or replaces
an existing registration. The old 0.3.0 migration marker
is no longer needed. A remaining legacy key blocks setup and package installation.

The package embeds the read-only [TPM checks](../packaging/tpm-guard.sh)
into its pre-install script. The runtime, diagnostic, optional boot and first-use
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
./setup/build-autopair.sh
for pkg in ./dist/*_0.5.2_amd64.deb; do dpkg-deb --contents "$pkg"; done
apt-get --simulate --no-remove install ./dist/*_0.5.2_amd64.deb
```

The runtime build runs protocol, OpenSSL, matcher, compatibility and simulated libfprint session tests. Mbed TLS 3.6 adds an independent client test. The build checks udev syntax, ELF exports and linkage, the extracted package contents and actual TOD type registration. The loader test never opens a sensor. The simulated session exercises enrollment, serialization, verification, identification, cancellation and failure paths.

The separate setup build checks synthetic key-wrapping vectors and key matching. Runtime tests cover credential formats, permissions, invalid keys, service paths and refusal before device access. For the complete transfer simulation, prepare the verified files as described in [first use](first-use.en.md) and run the following commands without `sudo`.

```bash
assets="$HOME/.cache/lg-gram-fp-17zd990/20011"
./build-setup/setup/mock-pair "$assets/firmware.bin"
LGFP_TEST_CONFIG="$assets/sensor-config.bin" LGFP_TEST_BLOBS="$assets" ./build-package.sh
LGFP_TEST_BLOBS="$assets" ./setup/build-autopair.sh
```

The mock uses an in-memory sensor and a fixed synthetic key. It checks the verified image, wrong version and operation mode, rejected keys, interrupted transfer, recovery, idempotence and the final transfer checksum. The optional environment variables add a positive configuration test and compare extracted package files against both local vendor blobs.

The setup suite also exercises all integer battery percentages on and off AC, missing readings, and the [activation and boot scripts](../tests/test-autopair.py) with temporary state and simulated devices. The mock tests a stable mismatch, inconsistent samples, loss of power before writing, the one-attempt limit and interrupted recovery across simulated boots. The [optional package audit](../tests/autopair-audit.py) checks its exact file list, installation hook and inhibitor.

## Before publishing

Review the staged file list, license notices and all history. Keep device data, build directories, distribution packages, local captures and vendor downloads out of Git. A local checksum verifies a build against its own manifest. It does not authenticate a publisher. For source releases, test a fresh clone and export the reviewed commit with `git archive`. See [security and disclosure](../SECURITY.md#en).
