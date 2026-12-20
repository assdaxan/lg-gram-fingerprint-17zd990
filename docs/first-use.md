# 처음 페어링하는 경우

[메인 안내](../README.md) · **한국어 (KR)** · [English (EN)](first-use.en.md) · [日本語 (JP)](first-use.ja.md) · [TPM 2.0](tpm2.md)

**먼저 [TPM 2.0 등록 및 확인](tpm2.md)을 완료하세요.** `check`가 실패하면 중단하세요. 이 도구는 TPM 자격 증명을 생성하거나 교체하지 않으며 등록한 자격 증명이 없으면 센서를 열지 않습니다.

드라이버 설치와 첫 페어링은 별개입니다. 이 페이지는 **본인이 관리하는 17ZD990-VX5BK에서 센서 페어링을 바꾸기로 결정한 경우**에만 필요합니다. 이미 드라이버가 작동하면 이 절차를 건너뛰세요.

> [!CAUTION]
> 첫 페어링은 현재 센서 앱을 지우고, TPM으로 보호한 키를 센서에 등록한 뒤 동일한 `20011` 앱을 다시 씁니다. 현재 Windows 키를 백업하거나 복원하지 않습니다. Windows Hello가 중단되거나 Windows에서 센서를 사용할 때 Linux 페어링이 바뀔 수 있습니다. 반복적인 OS 전환은 검증되지 않았습니다. 중단되면 센서를 사용하지 못할 수 있습니다. 제조사 지원을 통한 복구가 필요할 수도 있습니다.

## 1. 준비 및 상태 조회

- 먼저 [호환성 검사와 패키지 준비](../README.md#build)를 마치고 첫 페어링 도구의 빌드 의존성을 설치하세요. 모든 명령은 저장소 최상위에서 실행하세요.
- 비밀번호만으로 Ubuntu에 로그인할 수 있는지 확인하세요. 듀얼 부팅이라면 Windows에도 다른 로그인 방법을 확보하세요.
- 기록하려면 배터리 잔량이 충전기 연결 시 30% 이상, 배터리 사용 시 50% 이상이어야 합니다. 전원 연결을 권장합니다. 덮개를 열어 두고 예약 종료나 재부팅이 없는지 확인하세요.
- 관리자 권한으로 실행할 코드를 직접 검토하세요. 특히 [첫 설치 스크립트](../setup/first-use.sh)와 [확인 절차](../setup/main.c)를 확인하세요. 빌드에는 `sudo`를 쓰지 않습니다.

```bash
sudo apt install --no-install-recommends cabextract curl ca-certificates kmod systemd util-linux diffutils
./setup/build.sh
sudo ./setup/first-use.sh status
```

`status`는 필요한 경우 SPI 드라이버를 임시로 연결하고 센서를 리셋해 상태를 읽습니다. 지문을 채취하거나 키와 펌웨어를 기록하지 않습니다. 읽는 동안 지문 설정 창을 닫고 센서에서 손을 떼세요.

| 출력 | 판단 |
| --- | --- |
| `firmware=GF3268_GM168SEC_APP_20011`, `matching_tpm_key=no` | 등록한 TPM 키와 센서가 일치하지 않습니다. 위험을 수용할 때만 아래로 진행하세요. |
| 같은 앱 버전, `matching_tpm_key=yes` | TPM 키가 일치합니다. 기존 설정이 있다면 바로 [패키지 설치](../README.md#install)로 이동하세요. 설정 파일만 없다면 아래 절차에서 센서 쓰기를 건너뛰고 설정을 복사합니다. |
| `firmware=MILAN_GM168SEC_IAP_20003` | 일반 설치를 중단하세요. [중단된 작업](#recovery)을 확인하세요. |
| 다른 버전, 알 수 없는 모델, 권한 오류, 응답 없음 | 중단하세요. 모델 제한이나 해시 검사를 제거하지 마세요. |

## 2. 제조사 파일 검증 및 모의 시험

제조사 프로그램과 펌웨어는 Git과 `.deb`에 포함되지 않습니다. 이용 조건을 확인하고, 사용 권한이 있는 [Microsoft Update의 Goodix 3.1.100.320](https://www.catalog.update.microsoft.com/Search.aspx?q=ACPI%5CGXFP5A8B) 패키지를 준비하세요. 아래 두 방법 중 **하나만** 사용합니다.

```bash
./setup/prepare.py --download
```

이미 동일한 CAB 파일이 있다면 대신 다음 명령을 사용합니다. 파일명을 실제 경로에 맞게 바꾸세요.

```bash
./setup/prepare.py --cab "$HOME/Downloads/goodix.cab"
```

도구는 [고정된 다운로드 위치와 SHA-256](../setup/prepare.py)로 CAB, `Wbdi.dll`, 설정, 앱을 확인합니다. DLL은 실행하지 않습니다. 두 파일만 사용자 전용 캐시에 남깁니다. 검증 실패 시 다른 펌웨어를 사용하거나 해시를 수정하지 마세요.

```bash
./build-setup/setup/mock-pair "$HOME/.cache/lg-gram-fp-17zd990/20011/firmware.bin"
```

`PASS mock` 출력을 확인하세요. 모의 장치로 통신 순서와 오류 처리를 검사하며, 물리적인 기록 성공을 보증하지 않습니다. 여기까지는 센서의 영구 상태가 바뀌지 않습니다.

## 3. 센서에 적용

> [!WARNING]
> 다음 단계는 센서의 페어링과 앱을 바꿀 수 있습니다. 현재 키를 유지해야 한다면 멈추세요. 연결한 전원을 유지하고 작업 중에는 덮개를 닫거나 종료하지 마세요.

```bash
sudo ./setup/first-use.sh pair "$HOME/.cache/lg-gram-fp-17zd990/20011"
```

변경이 필요하면 경고문이 나옵니다. **Enter만 누르면 취소**됩니다. 계속하려면 화면에 표시된 확인 문구를 직접 입력합니다. 센서 키가 일치하면 쓰기를 건너뜁니다. TPM 자격 증명을 전달받지 못하면 센서에 쓰지 않습니다.

`session=authenticated`가 나오면 [README의 4단계](../README.md#install)부터 이어서 설치하고 지문을 등록하세요. 이 메시지는 센서 통신 확인 결과이며 사용자 지문 등록은 별도입니다. 첫 설치가 끝나면 캐시의 `firmware.bin`과 `sensor-config.bin`은 지워도 됩니다. **TPM 암호문과 `/var/lib/lg-gram-fingerprint`의 파일은 유지하세요.**

<a id="recovery"></a>

## 중단된 작업

1. **TPM 암호문과 검증된 두 파일을 보존하세요.** 전원을 유지하고 자동 재시도를 하지 마세요.
2. `sudo ./setup/first-use.sh status`를 한 번 실행합니다. 앱이 `20011`이고 키가 일치하면 재기록하지 말고 설정·패키지·세션 오류를 진단하세요.
3. **이 도구로 방금 시작한 작업이 중단**됐고 `MILAN_GM168SEC_IAP_20003`이 확인되며 같은 TPM 자격 증명이 그대로 있는 경우에만 아래 복구 모드를 검토하세요. 복구 모드도 키와 앱을 씁니다. 새 키를 생성하지 않으며, 원래 Windows 상태를 복원하는 기능은 없습니다.

```bash
sudo ./setup/first-use.sh resume "$HOME/.cache/lg-gram-fp-17zd990/20011"
```

센서가 응답하지 않거나 파일이 사라졌거나 이력에 확신이 없다면 중단하고 제조사에 문의하세요. 복구 경로는 모의 장치에서 시험했습니다. 제보 시 [보안 안내](../SECURITY.md)를 따라 주세요.
