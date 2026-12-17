# 보안 및 문제 제보 · Security · セキュリティ

[한국어](#ko) · [English](#en) · [日本語](#ja)

<a id="ko"></a>

## 한국어

이 드라이버는 실험용입니다. 오인식률, 위조 지문 방어, 물리적으로 장치를 조작할 수 있는 공격자에 대한 안전성을 보증하지 않습니다. 비밀번호로 로그인하는 경로를 유지하세요.

- 센서와의 통신에는 장치별 32바이트 키가 필요합니다. 최초 페어링은 `/var/lib/lg-gram-fingerprint/private/pairing.bin`에 root 전용 평문 파일로 저장합니다. [TPM 2.0 전환](docs/tpm2.md) 후에는 TPM으로 보호한 암호문만 유지하며 자동 평문 복귀와 별도 복구본이 없습니다. 디스크와 백업을 암호화하세요.
- 지문 비교는 호스트에서 수행합니다. `fprintd`는 보통 `/var/lib/fprint/`에 지문 특징 데이터를 보관합니다. 원본 이미지와 마찬가지로 민감하게 다뤄 주세요.
- 첫 설치 도구의 공개 프로토콜 상수와 고정된 시험 값은 개인 페어링 키와 구별됩니다. 공개된 전체 0 키는 드라이버가 거부합니다. 센서에 대한 물리적 접근과 관리자 권한을 신뢰해야 합니다.
- 공개 이슈에는 모델명, BIOS 버전, Ubuntu·커널·패키지 버전, 실패한 단계, 민감한 부분을 지운 오류문만 남겨 주세요. **키·키 해시, 지문·템플릿, 통신 캡처, 제조사 파일, 전체 로그, 사용자명, 호스트명, 일련번호**는 올리지 마세요.
- 보안 취약점은 저장소의 비공개 보안 신고 기능이 있다면 그곳으로 보내세요. 없으면 관리자의 비공개 연락 방법부터 요청하세요. 공개 이슈에 재현 자료를 첨부하지 마세요.

<a id="en"></a>

## English

This experimental driver has no measured false acceptance rate or validated spoof or physical attack resistance. Keep password login available.

- The sensor uses a 32-byte per-device key. First pairing stores a root-only plaintext file at `/var/lib/lg-gram-fingerprint/private/pairing.bin`. After [TPM 2.0 migration](docs/tpm2.en.md), only the encrypted credential remains, with no plaintext fallback or separate recovery copy. Encrypt storage and backups.
- Matching runs on the host. `fprintd` normally stores fingerprint features in `/var/lib/fprint/`. Treat them as sensitive biometric data.
- The optional setup tool uses public protocol constants. Fixed test vectors are synthetic. Neither contains your pairing key. The runtime rejects an all-zero key. This design assumes trusted root and physical access.
- Public issues should contain only model, BIOS, Ubuntu, kernel and package versions, the failing step and a redacted error. **Never share keys or hashes, prints, templates, bus captures, vendor files, full logs, usernames, hostnames or serial numbers.**
- Use private vulnerability reporting if the repository offers it. Otherwise request a private contact from the maintainer before sharing details. Keep sensitive reproductions out of public issues.

<a id="ja"></a>

## 日本語

実験的なドライバーです。他人受入率、偽造指紋への耐性、機器を物理的に操作できる攻撃者に対する安全性は検証されていません。パスワードでログインできる状態を維持してください。

- センサーとの通信には機器ごとの 32 バイトの鍵を使います。初回ペアリングでは root 専用の平文ファイル `/var/lib/lg-gram-fingerprint/private/pairing.bin` に保存します。[TPM 2.0 への移行](docs/tpm2.ja.md)後は暗号化された認証情報だけを保持し、平文への自動復帰や復旧用のコピーはありません。ディスクとバックアップを暗号化してください。
- 照合はホスト上で行います。`fprintd` は通常 `/var/lib/fprint/` に指紋の特徴データを保存します。機密性の高い生体情報として扱ってください。
- 初回セットアップに使う公開済みのプロトコル定数とテスト用の固定値には、各ユーザーの鍵は含まれません。ドライバーは全バイトが 0 の鍵を拒否します。管理者権限と機器への物理的なアクセスは信頼できる人に限定してください。
- 公開の報告には機種、BIOS、Ubuntu、カーネル、パッケージのバージョン、失敗した手順と機密情報を除いたエラーだけを記載してください。**鍵やそのハッシュ、指紋、テンプレート、通信記録、メーカーのファイル、ログ全文、ユーザー名、ホスト名、シリアル番号**は共有しないでください。
- 脆弱性についてはリポジトリの非公開報告機能を使用してください。機能がない場合は、詳細を伝える前に管理者へ非公開の連絡先を問い合わせてください。公開の報告に再現資料を添付しないでください。
