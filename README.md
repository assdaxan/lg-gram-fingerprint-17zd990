# LG gram 17ZD990 지문 인식 드라이버

**한국어 (KR)** · [English (EN)](README.en.md) · [日本語 (JP)](README.ja.md)

[첫 페어링](docs/first-use.md) · [문제 해결과 로그인 설정](docs/troubleshooting.md) · [보안 및 제보](SECURITY.md) · [TPM 2.0](docs/tpm2.md)

LG gram **17ZD990-VX5BK** 내장 Goodix SPI 센서를 Ubuntu의 `fprintd`에서 쓰기 위한 실험용 `libfprint` TOD 플러그인입니다. GNOME에서 지문을 등록하고 잠금 화면을 해제할 수 있습니다. LG·Goodix의 공식 제품은 아닙니다.

> [!WARNING]
> **처음 사용하기 전에 읽어 주세요.** 이 프로젝트의 로컬 키와 센서가 일치해야 합니다. 첫 페어링은 기존 센서 키를 교체하고 **같은 버전의 센서 앱을 지웠다가 다시 씁니다.** Windows Hello가 동작하지 않거나 센서를 복구해야 할 수 있습니다. 기존 키로 돌아가는 기능은 없습니다. 이 위험을 감수할 수 없으면 빌드와 호환성 확인까지만 진행하세요. 평소 사용하는 `.deb`에는 키 변경이나 펌웨어 기록 기능이 없습니다.

## 1. 지원 대상 확인

| 항목 | 지원 또는 확인한 값 |
| --- | --- |
| 제품 / 메인보드 | `17ZD990-VX5BK` / `17Z990` |
| BIOS | `W1ZD1210 X64` |
| 센서 / GPIO | `GXFP5A8B` (SPI 0.0) / `INT34BB:00` |
| 센서 앱 | `GF3268_GM168SEC_APP_20011` |
| 운영체제 | Ubuntu 26.04 LTS amd64, GNOME. 실기기는 26.04.1, 커널 `7.0.0-48-generic` |
| 지문 서비스 | Ubuntu `libfprint 1.95.1+tod1`, `fprintd 1.94.5` |

저장소를 클론하거나 소스 압축을 풀고, `README.md`가 있는 폴더에서 실행하세요. 아래 명령은 시스템 정보를 읽기만 하며 센서를 열지 않습니다.

```bash
./check-system.sh
```

`Platform matches`가 나오면 다음으로 이동하세요. **센서 앱 버전과 페어링 상태는 별도로 확인**합니다. 다른 그램, BIOS, USB 센서에서는 중단하세요. 같은 ACPI ID를 쓰더라도 GPIO 배선이 다를 수 있습니다.

<a id="build"></a>

## 2. 일반 사용자로 빌드

```bash
sudo apt update
sudo apt install --no-install-recommends build-essential meson ninja-build pkg-config \
  python3 libglib2.0-dev libssl-dev libopencv-dev libfprint-2-dev \
  libfprint-2-tod-dev libmbedtls-dev udev
./build-package.sh
(cd dist && sha256sum -c SHA256SUMS)
```

빌드는 센서나 지문 없이 합성 데이터로 시험합니다. `TOD registration verified`와 `.deb: OK`를 확인하세요. `dist/SHA256SUMS`는 로컬 빌드 결과를 다시 확인하는 용도입니다.

## 3. 내 상황에 맞는 절차 선택

| 현재 상태 | 다음 단계 |
| --- | --- |
| 이 프로젝트로 이미 지문을 사용 중이며 업그레이드하려는 경우 | **4단계**로 이동합니다. 첫 페어링을 반복할 필요가 없습니다. |
| 처음 설치하거나 Ubuntu를 새로 설치한 경우 | [첫 설치 안내](docs/first-use.md)를 먼저 진행합니다. `session=authenticated`를 확인하고 **4단계**로 돌아오세요. |
| Windows 사용 후 인증이 안 되거나 페어링 상태가 불분명한 경우 | [진단 안내](docs/troubleshooting.md)에서 키 일치 여부를 먼저 확인하세요. 지문 재등록만으로 키 불일치를 해결할 수 없습니다. |

<a id="install"></a>

## 4. 드라이버 설치 및 확인

```bash
sudo apt install --no-remove ./dist/lg-gram-fp-17zd990-compat_0.3.0_amd64.deb
fprintd-list "$USER"
```

`Goodix GXFP5A8B fingerprint sensor`가 보이면 드라이버가 로드된 것입니다. 처음에는 등록된 지문이 없어도 정상입니다. `No devices available`이 나오면 [문제 해결](docs/troubleshooting.md)을 참고하세요.

패키지가 TOD 플러그인, 진단 명령, udev 규칙과 `fprintd` 서비스 설정을 설치합니다. PAM, GDM, `sudo` 정책은 직접 편집하지 않습니다. 다른 패키지 제거를 요구하면 설치를 중단하세요.

## 5. 지문 등록과 확인

**로그인한 사용자로** 실행하세요. 아래 예시는 오른손 검지입니다. 손가락을 바꾸면 두 명령의 이름을 함께 바꾸세요. 기존 지문을 유지하려면 등록을 건너뛰고 확인만 진행합니다.

```bash
fprintd-enroll -f right-index-finger
```

손가락을 떼고 시작한 뒤 안내에 따라 손끝의 넓은 부분을 대고 매번 완전히 뗍니다. 조금씩 위치를 바꾸세요. 드라이버는 12회분을 등록하며, 중복 확인이 추가로 표시될 수 있습니다. `enroll-completed`가 나오면 다음을 실행합니다.

```bash
fprintd-list "$USER"
fprintd-verify -f right-index-finger
```

`verify-match`를 확인하세요. 다시 실행해 등록하지 않은 손가락은 거부되는지도 확인합니다.

GNOME에서 화면 잠금 해제를 사용하려면 Ubuntu의 `libpam-fprintd` 모듈도 필요합니다. 설치되어 있지 않은 경우에만 다음을 실행하세요. 이 모듈은 배포판의 PAM 설정 관리 도구를 실행할 수 있습니다.

```bash
sudo apt install --no-remove libpam-fprintd
```

**계정 비밀번호로 로그인할 수 있는 상태에서** `Super+L`로 화면을 잠그고 시험하세요.

GNOME의 **설정 → 시스템 → 사용자 → 지문 로그인**에서도 등록할 수 있습니다. 부팅 후 비밀번호를 다시 묻는다면 [첫 로그인은 비밀번호로, 잠금 해제는 지문으로 설정하기](docs/troubleshooting.md#gnome)를 참고하세요.

## TPM 2.0으로 기존 키 보호

선택 사항입니다. 드라이버 설치와 지문 인증을 확인한 다음, 기존 페어링 키를 이 노트북의 TPM으로 보호할 수 있습니다. 센서에 다시 기록하지 않습니다. 성공하면 디스크의 평문 키가 삭제되고 별도 복구본은 생성되지 않습니다. TPM 초기화나 메인보드 교체 전에 주의사항을 읽어 주세요.

[TPM 전환 및 확인 방법](docs/tpm2.md)

## 제거

```bash
sudo apt remove lg-gram-fp-17zd990-compat
```

제거해도 센서 키와 앱, 로컬 키와 설정, 등록 지문은 유지됩니다. Windows 페어링 상태도 자동 복원되지 않습니다. 등록 지문까지 지우려면 **드라이버를 제거하기 전에** GNOME의 지문 관리 화면에서 삭제하세요. 장치별 키를 지우면 다시 페어링해야 할 수 있습니다.

## 검증 범위와 출처

한 대에서 기존 `0.2.0`의 지문 등록·일치·다른 손가락 거부·잠금 해제·재부팅 후 사용을 확인했습니다. `0.3.0`으로 업그레이드한 뒤 TPM 전환, 평문 파일 제거, 서비스 재시작, 센서 TLS 인증 및 기존 등록 지문의 일치를 실기기에서 확인했습니다. TPM 전환 이후 재부팅 시험은 별도로 진행하지 않았습니다. 다른 기종, Windows와의 반복 전환, 절전 복귀, 오인식률과 위조 지문 방어 성능은 미검증입니다.

[Viet Ngo의 LG gram 프로젝트](https://github.com/vietnqw/lg-gram-fingerprint-linux/tree/d4fe9345d3e7c3efc9892413d34b150db3a74380)를 기반으로 했습니다. [개발과 검증](docs/development.md) · [변경 내역과 저작권](NOTICE) · [LGPL-2.1-or-later](LICENSE) · [MIT 고지](LICENSES/goodix-fp-dump-MIT.txt)
