# LG gram 17ZD990-VX5BK 실험용 지문 드라이버

이 폴더는 원본을 수정한 로컬 작업본입니다. 기본 설치 스크립트 대신 상위 폴더의 README.ko.md와 build-package.sh를 사용합니다.
대상은 Ubuntu 26.04 amd64, 17Z990 보드, W1ZD1210 X64 BIOS 및 GXFP5A8B 센서입니다.
다른 보드와 BIOS는 핀 배치 확인이 필요하므로 연결을 거절합니다.

- 원본은 https://github.com/vietnqw/lg-gram-fingerprint-linux 의 d4fe934입니다.
- SPI mode 0, CS active-low, GPIO 49를 사용합니다. 최초 상태 조회 결과는 상위 폴더의 board/verify-status.txt에 있습니다.
- 기기별 무작위 키를 요구합니다. 알려진 고정 키로 인증하는 경로가 없습니다.
- 센서 상태 확인, 드라이버 설치, 기기 페어링, 지문 등록을 분리했습니다.
- 원본의 docs/PROTOCOL.md는 원본 장치의 기록입니다. 해당 문서의 GPIO, 신호 극성, 키 설정은 이 빌드에 적용되지 않습니다.
- NOTICE와 LICENSE를 참고하세요. 원본은 git show HEAD:README.md 또는 위 링크에서 확인할 수 있습니다.
