# 부팅 시 자동 재페어링

[사용 방법](../README.md) · **한국어 (KR)** · [English (EN)](autopair.en.md) · [日本語 (JP)](autopair.ja.md)

Windows에서 지문 인식기를 사용한 뒤 Ubuntu의 TPM 키와 센서가 일치하지 않는 경우를 위한 **선택 기능**입니다. 기본 드라이버는 센서에 키나 앱을 쓰지 않습니다. 별도 패키지를 설치하고 직접 활성화한 경우에만 부팅 시 확인합니다.

> [!WARNING]
> 두 차례 확인한 센서의 키 확인값이 동일하고 Ubuntu 키와 다르면, 추가 질문 없이 센서의 기존 페어링을 교체하고 같은 버전의 `20011` 앱을 지웠다가 다시 씁니다. Windows Hello가 중단될 수 있습니다. Windows로 돌아갈 때마다 다시 페어링되면 센서 기록 횟수가 늘어납니다. 전원 손실로 복구가 필요할 수 있습니다. 양쪽 OS 모두에서 비밀번호나 PIN으로 로그인할 수 있는지 확인하세요.

## 설치 및 활성화

먼저 [기본 드라이버 0.5.2](../README.md#install)를 설치하고 등록 지문이 Ubuntu에서 작동하는지 확인하세요. 이미 키가 다르면 [진단 안내](troubleshooting.md)와 [수동 페어링](first-use.md)을 먼저 따릅니다. 기존 TPM 등록을 유지하세요.

[제조사 파일 준비](first-use.md)에 필요한 `cabextract`와 `curl`을 설치하세요. 이미 두 파일을 준비했다면 아래에서 다운로드 줄을 건너뛰세요. 기존 CAB 파일로도 준비할 수 있습니다.

```bash
./setup/prepare.py --download
```

[릴리스](https://github.com/assdaxan/lg-gram-fingerprint-17zd990/releases/tag/v0.5.2)에서 `lg-gram-fp-17zd990-autopair_0.5.2_amd64.deb`와 `SHA256SUMS`를 `dist/`에 받았다면 다음 명령으로 확인하세요. `autopair` 파일 옆에 `OK`가 표시되면 빌드를 건너뛰세요.

```bash
(cd dist && test -f lg-gram-fp-17zd990-autopair_0.5.2_amd64.deb && sha256sum --check --ignore-missing SHA256SUMS)
```

직접 빌드하는 경우에만 [빌드 도구](../README.md#build)를 설치하고 다음 명령을 실행하세요.

```bash
assets="$HOME/.cache/lg-gram-fp-17zd990/20011"
LGFP_TEST_BLOBS="$assets" ./setup/build-autopair.sh
(cd dist && sha256sum -c SHA256SUMS.autopair)
```

패키지를 설치합니다. 활성화는 다음 단계에서 별도로 진행합니다.

```bash
sudo apt install --no-remove ./dist/lg-gram-fp-17zd990-autopair_0.5.2_amd64.deb
```

GNOME 지문 설정을 닫고 `fprintd`가 유휴 종료될 때까지 약 30초 기다립니다. 다음 명령은 현재 센서와 TPM 키로 인증한 뒤 부팅 시 재페어링을 허용합니다. 이 단계에서는 센서에 쓰지 않습니다.

```bash
sudo lg-gram-fp-autopair enable "$HOME/.cache/lg-gram-fp-17zd990/20011"
sudo lg-gram-fp-autopair status
```

`boot=enabled`, `authorization=current`, `image=verified`, `pending=no`를 확인하세요. 검증된 앱과 TPM **암호문**의 무결성 확인값은 관리자 전용 `/var/lib/lg-gram-fingerprint/autopair/`에 보관됩니다. 키를 생성하거나 평문으로 저장하지 않습니다. 이후 부팅 시 내려받는 파일은 없습니다.

## 다음 부팅에서 확인

`fprintd`보다 먼저 한 번 실행하며, 확인을 마치면 서비스가 종료됩니다. 아래 예시의 손가락을 본인이 등록한 손가락으로 바꾸세요. 로그는 로컬에서만 확인하세요.

```bash
sudo journalctl -b -u lg-gram-fp-autopair.service --no-pager -n 20
fprintd-list "$USER"
fprintd-verify -f right-index-finger
```

| 결과 | 의미와 조치 |
| --- | --- |
| `autopair=matched` | 기존 키와 일치합니다. 센서에 쓰지 않았습니다. |
| `autopair=repaired` | 같은 앱 재기록과 보안 통신 확인이 끝났습니다. 기존 등록 지문으로 시험하세요. |
| `autopair=deferred` | 충전기 연결 시 30% 이상, 배터리 사용 시 50% 이상이 필요합니다. 전원 상태를 읽지 못해도 보류합니다. 전원을 확보한 후 다음 부팅에서 확인하세요. |
| `pending=yes` 또는 오류 | [진단](troubleshooting.md)부터 진행하세요. 기록 또는 기록 후 인증이 중단되면 다음 부팅에도 자동 쓰기를 차단합니다. [수동 복구](first-use.md#recovery) 후 정상 인증을 확인하고 다시 활성화하세요. |

지문 불일치, 통신 오류, TPM 오류, 알 수 없는 버전, 부트로더 상태에서는 자동 기록하지 않습니다. 기록은 부팅당 최대 한 번입니다. 작업 중 일반적인 절전·종료와 덮개 동작을 억제하지만 강제 종료와 전원 손실을 막을 수는 없습니다. 전원 연결을 권장합니다.

## 비활성화 및 제거

첫 명령만으로 자동 기능을 끌 수 있습니다. 두 번째 명령은 선택 패키지도 제거합니다.

```bash
sudo lg-gram-fp-autopair disable
sudo apt remove lg-gram-fp-17zd990-autopair
```

검증용 앱 사본과 활성화 정보만 삭제하고, 미완료 표시는 유지합니다. TPM 등록, 설치된 센서 앱과 지문은 유지됩니다. Windows의 이전 키를 복원하지 않습니다. 업그레이드할 때는 기본 패키지와 선택 패키지의 버전을 맞춰 함께 설치하세요.
