# 진단과 로그인 설정

[사용 방법](../README.md) · [첫 설치](first-use.md) · **한국어 (KR)** · [English (EN)](troubleshooting.en.md) · [日本語 (JP)](troubleshooting.ja.md)

## 문제가 생기면

[TPM 등록 및 확인 방법](tpm2.md)

먼저 현재 계정에서 `fprintd-list "$USER"`를 실행하세요. 서비스가 유휴 상태에서 종료되고 요청할 때 다시 시작하는 것은 정상입니다.

| 증상 | 확인할 내용 |
| --- | --- |
| 절전 복귀 후에만 센서가 응답하지 않거나 `already been opened`가 표시됨 | [절전 복귀 수정과 확인 방법](resume.md)을 참고하세요. 재페어링은 필요 없습니다. |
| `Platform matches`가 나오지 않음 | 제품명, BIOS, GPIO와 SPI 경로를 확인하세요. 다른 기기에서는 중단합니다. |
| 빌드에서 `libfprint-2-tod-1` 또는 `opencv4`를 찾지 못함 | Ubuntu 26.04 amd64의 `libfprint-2-tod-dev`와 `libopencv-dev` 등 [빌드 패키지](../README.md#build)를 확인하세요. |
| `A verified TPM 2.0 credential is mandatory` 또는 서비스 시작 실패 | `sudo ./setup/tpm2.sh check`를 실행하세요. [TPM 안내](tpm2.md)를 확인하고 기존 키와 암호문은 그대로 두세요. |
| `No devices available` | 지문 설정 창을 닫고 아래 진단을 진행하세요. 다른 TOD 드라이버를 함께 설치하지 마세요. |
| `spidev buffer too small` | 작업을 저장하고 재부팅하세요. 다른 서비스가 작은 버퍼로 먼저 로드하면 계속 실패할 수 있습니다. 사용 중인 모듈을 강제로 내리지 마세요. |
| `Device was already claimed` 또는 `in use` | GNOME 지문 설정 창과 다른 지문 명령을 닫고 다시 시도하세요. |
| `enroll-retry-scan` 또는 잦은 불일치 | 센서 표면을 닦고 손가락을 완전히 뗀 상태에서 시작하세요. 중심부가 센서를 덮도록 대고 매번 완전히 떼세요. |
| `verify-match`는 되지만 잠금 해제는 안 됨 | `libpam-fprintd` 설치 여부와 GNOME의 사용자 지문 설정을 확인하세요. 일반 사용자로 `gsettings get org.gnome.login-screen enable-fingerprint-authentication`을 확인합니다. 관리 정책이 허용할 때만 값을 바꾸세요. |

### 설치된 장치의 통신 확인

`fprintd`를 잠시 중지하고 센서를 리셋합니다. 로그인·등록·인증 도중에는 실행하지 마세요. 마지막 줄로 서비스를 다시 시작합니다. 두 진단 명령 모두 지문을 등록하거나 센서 앱·키를 바꾸지 않습니다.

```bash
sudo systemctl stop fprintd.service
sudo lg-gram-fp-compat check
sudo lg-gram-fp-compat session
sudo systemctl start fprintd.service
```

- `final_status=ok`는 상태 조회가 완료됐다는 뜻입니다. 이어서 `matching_tpm_key=yes`와 `session=authenticated`를 확인하세요.
- `matching_tpm_key=no`는 TPM에서 전달된 키와 센서가 일치하지 않는다는 뜻입니다. `public_key_detected=yes`이면 드라이버가 거부하는 공개 기본값입니다. 권한 완화나 지문 재등록으로 해결되지 않습니다.
- 키가 일치해도 세션이 실패하면 설정 파일과 센서 버전을 확인하세요. 버전이 다르거나 원인이 불명확할 때는 재기록하지 마세요.
- 추가 확인에는 `journalctl -b -u fprintd.service --no-pager -n 30`을 로컬에서만 사용하세요. 공개 이슈에는 [민감한 정보를 제거한 오류 요약](../SECURITY.md)만 남기세요.

Windows 사용 후 키가 달라진 경우에는 [부팅 시 자동 재페어링](autopair.md)도 선택할 수 있습니다. 처음 켜려면 먼저 수동으로 인증이 되는 상태를 복구하세요.

<a id="gnome"></a>

## 첫 로그인은 비밀번호로, 잠금 해제는 지문으로

로그인할 때 지문으로 본인 확인을 해도 [GNOME 로그인 키 모음](https://wiki.gnome.org/Projects/GnomeKeyring/Pam)을 여는 비밀번호가 PAM에 전달되지 않습니다. 그 결과 바탕화면에 들어온 뒤 키 모음이 다시 비밀번호를 요청할 수 있습니다.

Ubuntu 26.04의 GDM을 사용하는 경우 다음 선택 사항으로 **로그인 화면에서만 지문을 끌 수 있습니다**. 부팅 직후와 로그아웃 후의 새 로그인 모두에 적용됩니다. 사용자 세션의 잠금 화면은 별도 설정을 사용합니다. 기관에서 관리하는 장치라면 관리 정책을 먼저 확인하세요.

1. `sudoedit /etc/gdm3/greeter.dconf-defaults`로 파일을 엽니다. 기존 값을 기록하거나 사본을 보관하세요.
2. 기존 `[org/gnome/login-screen]` 절에서 아래 두 항목을 추가하거나 수정합니다. 절과 키를 중복 작성하지 마세요. 스마트카드 등 다른 인증 방식은 이 예시에서 변경하지 않습니다.

```ini
[org/gnome/login-screen]
enable-password-authentication=true
enable-fingerprint-authentication=false
```

3. 작업을 저장하고 정상적으로 재부팅합니다. GDM은 시작할 때 설정을 읽습니다. 실행 중인 GDM을 강제로 재시작하면 열려 있는 세션이 종료될 수 있습니다.
4. 비밀번호로 로그인한 다음 `Super+L`에서 지문을 확인합니다. 원복할 때는 두 설정을 이전 값으로 돌리고 재부팅하세요.

키 모음 비밀번호를 비우거나 `/etc/pam.d/common-auth`를 직접 수정할 필요가 없습니다. 지문 센서의 [TPM 키 보호](tpm2.md)는 GNOME 키 모음이나 `sudo` 인증 정책을 변경하지 않습니다. [GNOME 지문 로그인 도움말](https://help.gnome.org/gnome-help/session-fingerprint.html)
