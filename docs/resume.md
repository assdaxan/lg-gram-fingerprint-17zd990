# 절전 복귀 후 지문 인식 복구

[사용 방법](../README.md) · **한국어 (KR)** · [English (EN)](resume.en.md) · [日本語 (JP)](resume.ja.md)

평소 지문 인증은 되지만 인증 중 덮개를 닫은 뒤 센서가 응답하지 않거나 `already been opened`가 표시될 때 적용합니다. 절전 중 장치가 사용 중이라 닫지 못하면, 수정된 `fprintd`가 이전 인증 프로그램이 장치 사용을 마쳤는지 확인하고 복귀 시 또는 다음 인증 요청 때 장치를 다시 닫습니다. 그 후 새 요청으로 장치를 엽니다.

`v0.5.2`의 센서 준비 시간 단축은 **기본 드라이버**에 포함됩니다. 이 문서의 **`fprintd-resume-fix`**는 인증 중 절전으로 인해 장치가 열리지 않는 문제를 다룹니다. `v0.5.1`과 같은 패키지이므로 이미 설치했다면 다시 설치할 필요가 없습니다. 기존 페어링과 지문을 유지하세요. Windows 사용 후 키가 달라졌다면 [진단 안내](troubleshooting.md)를 따르세요.

## 설치와 확인

Ubuntu 26.04 amd64의 `fprintd 1.94.5-4`용입니다. 시스템의 모든 지문 인식기가 이 서비스를 공유합니다. 비밀번호로 로그인할 수 있는지 먼저 확인하고, 인증과 등록을 마친 뒤 진행하세요. 아래에서 배포판 버전과 아키텍처가 다르면 중단하세요.

```bash
dpkg --print-architecture
dpkg-query -W fprintd
```

[릴리스](https://github.com/assdaxan/lg-gram-fingerprint-17zd990/releases/tag/v0.5.2)에서 `fprintd-resume-fix_1.94.5-4+resume1_amd64.deb`와 `SHA256SUMS`를 같은 폴더에 받으세요. 그 폴더에서 다음 명령을 실행하고 **수정 패키지 이름 옆에 `OK`**가 표시되는지 확인하세요.

```bash
sha256sum --check --ignore-missing SHA256SUMS
```

```bash
sudo apt install --no-remove ./fprintd-resume-fix_1.94.5-4+resume1_amd64.deb
sha256sum --check /usr/libexec/fprintd-resume-fix/files.sha256
```

세 파일이 모두 일치해야 합니다. 기존 서비스는 다음 시작 시 변경 사항을 적용합니다. 지문 설정을 닫고 유휴 종료까지 약 30초 기다린 뒤 확인하세요.

```bash
fprintd-list "$USER"
ps -p "$(systemctl show fprintd.service -p MainPID --value)" -o args=
```

`/usr/libexec/fprintd-resume-fix/fprintd`가 표시되면 수정본이 실행 중입니다. 절전에서 복귀한 후 등록한 손가락으로 잠금 해제를 확인하세요. Ubuntu의 데몬 실행 파일, 기본 서비스 파일 또는 수정본이 바뀌면 다음 시작 시 배포판 데몬으로 돌아갑니다. 이 경우 해시 파일을 임의로 바꾸지 말고 새 버전의 호환 여부를 확인하세요.

## 제거

```bash
sudo apt remove fprintd-resume-fix
```

다음 서비스 시작부터 Ubuntu의 기본 데몬을 사용합니다. 기존 등록 지문과 드라이버는 유지됩니다.

<a id="upgrade"></a>

## 기존 드라이버도 업데이트하는 경우

드라이버 `0.5.0`에서도 위 수정 패키지만 사용할 수 있습니다. `autopair`를 이미 설치한 경우에만 아래처럼 같은 버전의 기본 드라이버와 함께 업데이트하세요. [릴리스](https://github.com/assdaxan/lg-gram-fingerprint-17zd990/releases/tag/v0.5.2)에서 두 파일을 받고 위의 체크섬 검사로 **두 파일 모두** 확인한 후 실행합니다. `autopair`를 사용하지 않는 경우 [기본 드라이버 설치](../README.md#install)만 따르세요.

```bash
sudo apt install --no-remove ./lg-gram-fp-17zd990-compat_0.5.2_amd64.deb \
  ./lg-gram-fp-17zd990-autopair_0.5.2_amd64.deb
```

## 검증 범위

17ZD990-VX5BK 한 대에서 이 수정 패키지와 드라이버 `0.5.0`으로 절전 복귀 후 지문 인증과 잠금 해제를 확인했습니다. 같은 기기에서 `0.5.2` 드라이버 코드로 [센서 준비 시간](../README.md#timing)도 측정했습니다.

가상 장치 시험에서 절전 중 외장 센서를 분리하면 기존 데몬과 수정본 모두 복귀 3초 후에도 장치 목록에 표시했으며 사용 요청은 거부했습니다. [소스 및 시험 방법](development.md#resume)
