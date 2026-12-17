# 기존 페어링 키를 TPM 2.0으로 보호하기

[사용 안내](../README.md) · **한국어 (KR)** · [English (EN)](tpm2.en.md) · [日本語 (JP)](tpm2.ja.md)

Ubuntu 26.04와 드라이버 `0.3.0` 이상에서 선택할 수 있는 기능입니다. 이미 센서와 일치하는 32바이트 키의 보관 방식을 바꿉니다. 센서에 새 키를 등록하거나 펌웨어를 쓰지 않습니다. 지문 재등록도 필요 없습니다. **패키지 업데이트만으로는 전환되지 않습니다.**

> [!WARNING]
> 전환이 성공하면 기존 평문 파일을 덮어쓰고 삭제합니다. **별도 복구본을 만들지 않습니다.** TPM 초기화, 메인보드 교체, 암호화된 파일 유실 시 키를 다시 얻지 못할 수 있습니다. 이 경우 재페어링이 필요할 수 있습니다. SSD의 이전 물리 블록이나 과거 백업까지 삭제된다고 보장할 수는 없습니다.

## 전환 전

[기본 설치](../README.md#install)와 지문 인식이 정상인 상태에서 진행합니다. 비밀번호로 로그인할 수 있는지 확인하세요. 진행 중인 지문 인증을 마치고 GNOME 지문 설정 창을 닫습니다. 신뢰하는 소스에서 [전환 코드](../setup/migrate-tpm2.sh)를 검토하고 저장소 최상위 폴더에서 실행하세요.

```bash
systemd-analyze has-tpm2
sudo ./setup/migrate-tpm2.sh probe
```

`probe`는 임시 난수로 TPM 암호화와 별도 서비스의 복호화를 확인합니다. 성공한 경우에만 아래 단계를 진행하세요.

## 한 번만 전환

```bash
sudo ./setup/migrate-tpm2.sh migrate
```

도구는 원본 키로 센서 세션을 확인하고 새 암호문을 만듭니다. 독립된 서비스에서 복호화한 키와 원본을 비교하고 TPM 경로로 센서 인증 및 장치 인식을 검사합니다. 성공하면 원본을 제거하고 서비스를 다시 시작해 검사합니다. `TPM-only migration completed`가 나오면 완료입니다.

## 전환 후 또는 재부팅 후 확인

```bash
sudo ./setup/migrate-tpm2.sh check
fprintd-list "$USER"
fprintd-verify
```

`check`는 평문 키가 사라졌는지 확인하고 지문 서비스를 잠시 중단해 센서 통신을 시험합니다. `TPM-only mode verified`가 나온 뒤 등록한 손가락으로 `verify-match`를 확인하세요. 이미 전환했다면 `migrate`나 첫 페어링을 반복하지 마세요. 오류가 생기면 비밀번호로 로그인하고 암호문과 상태 파일을 유지하세요. TPM을 초기화하지 마세요.

## 보호 범위

- `systemd-creds --with-key=tpm2`로 만든 암호문은 `/etc/credstore.encrypted/lg-gram-fp-pairing`에 보관합니다. `/var/lib/lg-gram-fingerprint/private/tpm2`는 모드 표시 파일입니다. 두 파일과 `sensor-config.bin`은 패키지를 제거해도 남습니다.
- `fprintd`는 [systemd의 암호화된 자격 증명](https://systemd.io/CREDENTIALS/)을 받아 실행 중에만 복호화된 키를 사용합니다. 서비스의 스왑과 코어 덤프를 제한합니다. TPM 모드에서는 기존 `pairing.bin`으로 자동 복귀하지 않으며 첫 페어링 도구도 중단됩니다.
- [부팅 측정값(PCR)](https://www.freedesktop.org/software/systemd/man/latest/systemd-creds.html)에는 묶지 않습니다. 디스크를 분리해 키를 읽는 위험은 줄어듭니다. 같은 노트북에서 관리자 권한을 얻거나 다른 OS를 부팅할 수 있다면 키에 접근할 가능성은 남습니다. 디스크 암호화도 권장합니다.
- 지문 특징 데이터, GNOME 로그인 키 모음, Windows 페어링은 이 기능의 대상에 포함되지 않습니다. [보안 안내](../SECURITY.md)
