# LG gram 17ZD990 지문 인식 드라이버

**한국어 (KR)** · [English (EN)](README.en.md) · [日本語 (JP)](README.ja.md)

[첫 페어링](docs/first-use.md) · [문제 해결과 로그인 설정](docs/troubleshooting.md) · [보안 및 제보](SECURITY.md) · [TPM 2.0](docs/tpm2.md) · [부팅 시 자동 재페어링](docs/autopair.md)

LG gram **17ZD990-VX5BK** 내장 Goodix SPI 센서를 Ubuntu의 `fprintd`에서 쓰기 위한 실험용 `libfprint` TOD 플러그인입니다. GNOME에서 지문을 등록하고 잠금 화면을 해제할 수 있습니다. LG·Goodix의 공식 제품은 아닙니다.

> [!NOTE]
> **[v0.5.2](https://github.com/assdaxan/lg-gram-fingerprint-17zd990/releases/tag/v0.5.2)에서는 덮개를 연 뒤 센서가 더 빨리 준비됩니다.** 센서가 정상적으로 응답하면 리셋을 생략합니다. 제시간에 응답하지 않으면 한 번 리셋한 뒤 다시 시도합니다. 기존 페어링과 등록 지문을 유지합니다.
>
> 절전 복귀 후 센서가 아예 응답하지 않는 증상에는 [별도 수정 패키지 `fprintd-resume-fix`](docs/resume.md)를 사용하세요. `v0.5.1`에서 설치한 수정본은 그대로 쓸 수 있습니다.

> [!WARNING]
> **처음 사용하기 전에 읽어 주세요.** **TPM 2.0 등록이 필수입니다.** 센서와 TPM으로 보호한 키가 일치해야 합니다. 첫 페어링은 기존 센서 키를 교체하고 **같은 버전의 센서 앱을 지웠다가 다시 씁니다.** Windows Hello가 동작하지 않거나 센서를 복구해야 할 수 있습니다. 기존 키로 돌아가는 기능은 없습니다. 이 위험을 감수할 수 없으면 빌드와 호환성 확인까지만 진행하세요. 평소 사용하는 `.deb`에는 키 변경이나 펌웨어 기록 기능이 없습니다.

## 1. 지원 대상 확인

| 항목 | 지원 또는 확인한 값 |
| --- | --- |
| 제품 / 메인보드 | `17ZD990-VX5BK` / `17Z990` |
| BIOS | `W1ZD1210 X64` |
| 센서 / GPIO | `GXFP5A8B` (SPI 0.0) / `INT34BB:00` |
| 센서 앱 | `GF3268_GM168SEC_APP_20011` |
| 운영체제 | Ubuntu 26.04 LTS amd64, GNOME. 실기기는 26.04.1, 커널 `7.0.0-48-generic` |
| 지문 서비스 | Ubuntu `libfprint 1.95.1+tod1`, `fprintd 1.94.5` |
| 키 보호 | TPM 2.0, `/dev/tpmrm0`, TPM 지원 systemd 259 |

`v0.5.2` 소스에 있는 도구로 호환성을 확인하고 설치를 준비합니다. 이미 같은 버전의 소스가 있다면 저장소 최상위에서 `./check-system.sh`부터 실행하세요.

```bash
git clone https://github.com/assdaxan/lg-gram-fingerprint-17zd990.git
cd lg-gram-fingerprint-17zd990
git checkout --detach v0.5.2
```

다음 검사는 시스템 정보를 읽기만 하며 센서를 열지 않습니다.

```bash
./check-system.sh
```

`Platform matches`가 나오면 다음으로 이동하세요. **센서 앱 버전과 페어링 상태는 별도로 확인**합니다. 다른 그램, BIOS, USB 센서에서는 중단하세요. 같은 ACPI ID를 쓰더라도 GPIO 배선이 다를 수 있습니다.

<a id="build"></a>

## 2. 드라이버 패키지 준비

### 미리 빌드한 패키지 사용

[v0.5.2 릴리스](https://github.com/assdaxan/lg-gram-fingerprint-17zd990/releases/tag/v0.5.2)에서 기본 드라이버 `lg-gram-fp-17zd990-compat_0.5.2_amd64.deb`와 `SHA256SUMS`를 받아 소스 폴더에 `dist/`를 만들고 그 안에 넣으세요. `autopair`가 이미 설치되어 있다면 `lg-gram-fp-17zd990-autopair_0.5.2_amd64.deb`도 함께 받으세요.

```bash
(cd dist && test -f lg-gram-fp-17zd990-compat_0.5.2_amd64.deb && sha256sum --check --ignore-missing SHA256SUMS)
```

**설치할 파일마다 `OK`가 표시돼야 합니다.** `--ignore-missing`은 내려받지 않은 파일을 건너뜁니다. 기존 페어링이 정상이라면 빌드 도구 설치를 건너뛰고 **3단계**로 이동하세요.

### 빌드 도구 설치

[첫 페어링 도구](docs/first-use.md)나 드라이버를 직접 빌드할 때 필요합니다. 처음 설치하면서 미리 빌드한 드라이버를 받았다면 아래 의존성만 설치한 뒤 **3단계**로 이동하세요.

```bash
sudo apt update
sudo apt install --no-install-recommends build-essential meson ninja-build pkg-config \
  python3 libglib2.0-dev libssl-dev libopencv-dev libfprint-2-dev \
  libfprint-2-tod-dev libmbedtls-dev udev
```

### 일반 사용자로 드라이버 직접 빌드

```bash
./build-package.sh
(cd dist && sha256sum -c SHA256SUMS)
```

빌드는 센서나 지문 없이 합성 데이터로 시험합니다. `TOD registration verified`와 `.deb: OK`를 확인하세요. `dist/SHA256SUMS`는 로컬 빌드 결과를 다시 확인하는 용도입니다.

`autopair`도 소스에서 업데이트하려면 `./setup/build-autopair.sh`를 실행하세요. 두 패키지의 버전이 같아야 합니다.

## 3. 내 상황에 맞는 절차 선택

| 현재 상태 | 다음 단계 |
| --- | --- |
| 이 센서에 처음 설치하는 경우 | [TPM 등록](docs/tpm2.md) 후 [첫 페어링](docs/first-use.md)을 진행합니다. `session=authenticated`를 확인하고 **4단계**로 돌아오세요. |
| TPM 등록과 센서 페어링을 이미 마친 경우 | `sudo ./setup/tpm2.sh check`에 성공하면 재등록이나 재페어링 없이 **4단계**로 이동하세요. |
| Ubuntu 재설치나 Windows 사용 후 인증이 안 되거나 페어링 상태가 불분명한 경우 | [진단 안내](docs/troubleshooting.md)에서 키 일치 여부를 먼저 확인하세요. 지문 재등록만으로 키 불일치를 해결할 수 없습니다. |
| 구버전의 평문 키를 사용 중이거나 `Legacy key found`가 표시되는 경우 | **업데이트를 중단**하고 [기존 키 전환 절차](docs/tpm2.md#legacy)를 먼저 확인하세요. |

TPM 등록 확인에 실패하면 설치를 중단하고 [TPM 안내](docs/tpm2.md)를 따르세요. 기존 키 파일은 그대로 두세요.

<a id="install"></a>

## 4. 드라이버 설치 및 확인

진행 중인 지문 인증이나 등록을 마친 뒤 **설치 명령 하나만** 선택하세요. 기본 드라이버만 사용하는 경우 다음 명령을 실행합니다.

```bash
sudo apt install --no-remove ./dist/lg-gram-fp-17zd990-compat_0.5.2_amd64.deb
```

`autopair`가 이미 설치되어 있다면 두 패키지를 **함께** 업데이트하세요. 속도 개선을 위해 이 선택 기능을 새로 설치하거나 활성화할 필요는 없습니다.

```bash
sudo apt install --no-remove ./dist/lg-gram-fp-17zd990-compat_0.5.2_amd64.deb \
  ./dist/lg-gram-fp-17zd990-autopair_0.5.2_amd64.deb
```

설치 후 로그인한 사용자로 확인하세요.

```bash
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

## TPM 2.0 필수 등록과 키 보관

등록 도구는 이 노트북의 TPM 2.0으로 페어링 키를 보호하고 디스크에는 암호문만 저장합니다. 드라이버는 `systemd`에서 키를 받아 사용하며 직접 키를 만들거나 교체하지 않습니다.

별도 복구본은 없습니다. TPM을 초기화하거나 메인보드를 교체하면 기존 페어링을 잃을 수 있습니다. OS 재설치 등으로 암호문이 사라져도 마찬가지입니다.

[TPM 등록 및 확인 방법](docs/tpm2.md)

## 부팅 시 자동 재페어링

Windows 사용 후 키가 자주 달라지면 [선택 패키지 안내](docs/autopair.md)를 확인하세요. 기본값은 꺼짐입니다. 직접 켜면 부팅 때 키가 두 번 연속 같은 값으로 불일치할 경우 기존 TPM 키를 센서에 적용하고 같은 앱을 다시 씁니다. Windows Hello에 영향이 있을 수 있습니다. 충전기 연결 시 배터리 30% 이상, 배터리 사용 시 50% 이상이 필요합니다.

## 제거

이 기능을 사용 중이면 먼저 [자동 재페어링 끄기](docs/autopair.md)를 따르세요.

```bash
sudo apt remove lg-gram-fp-17zd990-compat
```

제거해도 센서 키와 앱, TPM 암호문과 설정, 등록 지문은 유지됩니다. Windows 페어링 상태도 자동 복원되지 않습니다. 등록 지문까지 지우려면 **드라이버를 제거하기 전에** GNOME의 지문 관리 화면에서 삭제하세요. 암호문을 지우면 다시 페어링해야 할 수 있습니다.

<a id="timing"></a>

## 검증 범위와 출처

17ZD990-VX5BK 한 대에서 `0.5.0`과 `v0.5.2` 시험판의 **센서 준비 시간**을 비교했습니다. 시험판과 배포본의 드라이버 코드는 같습니다. 아래는 조건별 중앙값입니다. `fprintd`가 장치 사용 요청(`Claim`)을 완료할 때까지 측정했으며, 손가락을 대거나 지문을 대조하고 화면 잠금을 푸는 시간은 제외했습니다.

| 측정 조건 | 0.5.0 | 0.5.2 시험판 | 단축률 |
| --- | ---: | ---: | ---: |
| 서비스 시작과 첫 장치 열기 (각 3회) | 2.362초 | 1.156초 | 51.1% |
| 서비스 실행 중 다시 열기 (각 6회) | 1.066초 | 0.348초 | 67.4% |

`0.5.0`에서는 노트북 한 대에서 자동 재페어링을 켜고 부팅 서비스를 수동으로 실행했습니다. 센서 키와 TPM으로 보호한 키가 일치해 센서에는 아무것도 쓰지 않았습니다. TPM 암호문은 그대로였고 기존에 등록한 지문으로 인증에 성공했습니다.

Windows 사용 후 Ubuntu의 TPM 키와 센서 키가 일치하지 않는 현상을 확인했습니다. 키가 바뀐 시점과 원인은 확인하지 못했습니다. [진단 안내](docs/troubleshooting.md)를 참고하세요.

자동 재기록과 중단 후 복구는 모의 센서로만 시험했습니다. 전원을 껐다 켠 뒤의 동작, Windows와의 반복 전환, 다른 기종, 오인식률과 위조 지문 방어 성능은 검증하지 않았습니다.

[Viet Ngo의 LG gram 프로젝트](https://github.com/vietnqw/lg-gram-fingerprint-linux/tree/d4fe9345d3e7c3efc9892413d34b150db3a74380)를 기반으로 했습니다. [개발과 검증](docs/development.md) · [저작권 고지](NOTICE) · [LGPL-2.1-or-later](LICENSE) · [MIT 고지](LICENSES/goodix-fp-dump-MIT.txt)
