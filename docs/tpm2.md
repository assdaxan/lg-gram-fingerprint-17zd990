# TPM 2.0 키 등록 및 확인

[사용 안내](../README.md) · **한국어 (KR)** · [English (EN)](tpm2.en.md) · [日本語 (JP)](tpm2.ja.md)

`0.4.0`부터 TPM 2.0 등록은 필수입니다. 이 과정은 Ubuntu에서 쓸 페어링 키를 보호합니다. 센서나 펌웨어를 변경하거나 지문을 등록하지 않습니다. 비밀번호로 로그인할 수 있는지 확인하고, 저장소 최상위에서 [등록 도구](../setup/tpm2.sh)와 [검사 코드](../packaging/tpm-guard.sh)를 검토한 뒤 실행하세요.

> [!WARNING]
> **별도 복구본은 만들지 않습니다.** TPM을 초기화하거나 메인보드를 교체하면 암호문이 남아 있어도 키를 잃을 수 있습니다. OS 재설치로 암호문이 사라져도 마찬가지입니다. 이미 이 센서를 사용했다면 새 키를 만들지 말고 먼저 기존 등록을 확인하세요.

## 기존 TPM 사용자와 재부팅 후 확인

```bash
sudo ./setup/tpm2.sh check
```

`TPM-only credential verified`가 나오면 기존 등록이 유효합니다. 기존에 지문이 동작했다면 [드라이버만 업데이트](../README.md#install)하세요. `register`와 센서 페어링은 반복하지 않습니다. 이 확인은 암호문 형식과 권한, TPM 복호화, 서비스로 전달된 32바이트 키를 검사합니다. 센서와 키가 실제로 일치하는지는 [통신 진단](troubleshooting.md)에서 확인합니다.

<a id="legacy"></a>

## 이전 버전에서 평문 키를 사용하는 경우

`Legacy key found` 메시지가 나오면 이 버전의 설치를 중단합니다. **기존 파일을 삭제하거나 이름을 바꾸지 마세요.** 이전 드라이버와 지문 인식이 정상인 상태에서 [v0.3.0의 기존 키 전환 절차](https://github.com/assdaxan/lg-gram-fingerprint-17zd990/blob/v0.3.0/docs/tpm2.md)를 따르세요. 당시 버전의 도구만 기존 키를 옮길 수 있습니다. 전환 후 이 버전의 `check`가 성공하면 업데이트하세요. 이미 암호문과 평문이 함께 있거나 이전 등록 여부가 불분명하면 작업을 멈추고 원인을 확인합니다.

## 이 센서에서 처음 사용하는 경우

[지원 기기 확인과 패키지 준비](../README.md#build)를 먼저 마치세요. `probe`는 임시 난수로 TPM 암호화와 별도 서비스의 복호화를 확인하고 시험용 암호문을 제거합니다. 실패하면 다음 단계로 넘어가지 마세요.

```bash
systemd-analyze has-tpm2
sudo ./setup/tpm2.sh probe
```

신규 설치에서만 한 번 등록합니다. `register`는 장치별 32바이트 난수를 메모리에서 생성해 익명 파이프로 암호화 도구에 전달합니다. 암호문 검증 후 기존 파일을 덮어쓰지 않는 방식으로 저장합니다. 기존 암호문이나 드라이버 상태가 있으면 새 키를 만들지 않습니다.

```bash
sudo ./setup/tpm2.sh register
sudo ./setup/tpm2.sh check
```

검사에 성공하면 [첫 페어링](first-use.md)으로 이동합니다. 등록이 중단되면 먼저 `check`로 상태를 확인하세요. TPM 오류를 해결하려고 파일을 지우거나 TPM을 초기화하지 마세요.

## 보호 범위

- `systemd-creds --with-key=tpm2`로 만든 **암호문**을 `/etc/credstore.encrypted/lg-gram-fp-pairing`에 보관합니다. 디스크에는 평문 페어링 키를 저장하지 않습니다. `/var/lib/lg-gram-fingerprint/sensor-config.bin`은 별도의 센서 설정입니다. 패키지 제거 후에도 둘 다 보존합니다.
- [systemd 자격 증명](https://systemd.io/CREDENTIALS/)으로 서비스에 복호화된 키를 전달합니다. 서비스 실행 중에는 메모리에 평문 키가 존재합니다. 스왑과 코어 덤프를 제한하며, TPM을 사용할 수 없어도 평문 파일이나 호스트 전용 키로 전환하지 않습니다.
- 기존 TPM 등록과 호환되도록 [PCR 정책](https://www.freedesktop.org/software/systemd/man/latest/systemd-creds.html)을 지정하지 않습니다. 같은 기기의 관리자나 다른 OS로 부팅할 수 있는 사람이 키에 접근할 가능성이 있습니다. 디스크 암호화와 부팅 보안 설정도 확인하세요. 지문 특징 데이터와 GNOME 키 모음은 별도입니다. [보안 안내](../SECURITY.md)
