# 보안 및 문제 제보 · Security · セキュリティ

[한국어](#ko) · [English](#en) · [日本語](#ja)

<a id="ko"></a>

## 한국어

이 드라이버는 실험용입니다. 오인식률, 위조 지문 방어, 물리적으로 장치를 조작할 수 있는 공격자에 대한 안전성을 보증하지 않습니다. 비밀번호로 로그인하는 경로를 유지하세요.

- 센서 페어링에는 장치별 32바이트 키와 [TPM 2.0 등록](docs/tpm2.md)이 필수입니다. 디스크에는 TPM 암호문만 남기고 서비스는 복호화된 키를 메모리에서 사용합니다. 별도 복구본은 없습니다. PCR에 묶지 않으므로 같은 장치의 관리자 접근과 부팅 경로를 보호하고 디스크를 암호화하세요.
- [부팅 시 자동 재페어링](docs/autopair.md)을 켜면 키 불일치가 두 번 확인될 때 승인 창 없이 센서에 씁니다. 기존 TPM 암호문, 제조사 앱과 설정을 검사합니다. 전원 손실과 버스에 대한 물리적 공격은 방지할 수 없습니다. Windows Hello가 중단되거나 반복 기록으로 플래시가 마모될 수 있습니다.
- [절전 복귀 수정](docs/resume.md)은 시스템의 모든 지문 인식기가 사용하는 `fprintd` 실행 파일을 선택하는 설정을 추가합니다. Ubuntu 업데이트를 유지하세요. 기본 데몬이나 서비스 파일이 바뀌면 다음 시작 시 Ubuntu 데몬을 사용합니다.
- 지문 비교는 호스트에서 수행합니다. `fprintd`는 보통 `/var/lib/fprint/`에 지문 특징 데이터를 보관합니다. 원본 이미지와 마찬가지로 민감하게 다뤄 주세요.
- 첫 설치 도구의 공개 프로토콜 상수와 고정된 시험 값은 개인 페어링 키와 구별됩니다. 공개된 전체 0 키는 드라이버가 거부합니다. 센서에 대한 물리적 접근과 관리자 권한을 신뢰해야 합니다.
- 공개 이슈에는 모델명, BIOS 버전, Ubuntu·커널·패키지 버전, 실패한 단계, 민감한 부분을 지운 오류문만 남겨 주세요. **키·키 해시, 지문·템플릿, 통신 캡처, 제조사 파일, 전체 로그, 사용자명, 호스트명, 일련번호**는 올리지 마세요.
- 보안 취약점은 저장소의 비공개 보안 신고 기능이 있다면 그곳으로 보내세요. 없으면 관리자의 비공개 연락 방법부터 요청하세요. 공개 이슈에 재현 자료를 첨부하지 마세요.

<a id="en"></a>

## English

This experimental driver has no measured false acceptance rate or validated spoof or physical attack resistance. Keep password login available.

- Each 32-byte sensor key requires [TPM 2.0 registration](docs/tpm2.en.md). Only the encrypted credential persists. Services use the plaintext key in memory. There is no recovery copy or PCR binding. Restrict administrator and boot access and encrypt storage.
- [Optional boot repair](docs/autopair.en.md) can program the sensor without further prompts after two matching reports of a mismatch. It checks the pinned encrypted TPM credential, app and configuration. Power loss and physical interference with the bus remain risks. Windows Hello can stop working and repeated writes can wear the flash.
- The [resume package](docs/resume.en.md) selects the `fprintd` executable for every reader on the system. Keep Ubuntu updates enabled. Changes to the base daemon or service unit select the Ubuntu daemon on the next start.
- Matching runs on the host. `fprintd` normally stores fingerprint features in `/var/lib/fprint/`. Treat them as sensitive biometric data.
- The optional setup tool uses public protocol constants. Fixed test vectors are synthetic. Neither contains your pairing key. The runtime rejects an all-zero key. This design assumes trusted root and physical access.
- Public issues should contain only model, BIOS, Ubuntu, kernel and package versions, the failing step and a redacted error. **Never share keys or hashes, prints, templates, bus captures, vendor files, full logs, usernames, hostnames or serial numbers.**
- Use private vulnerability reporting if the repository offers it. Otherwise request a private contact from the maintainer before sharing details. Keep sensitive reproductions out of public issues.

<a id="ja"></a>

## 日本語

実験的なドライバーです。他人受入率、偽造指紋への耐性、機器を物理的に操作できる攻撃者に対する安全性は検証されていません。パスワードでログインできる状態を維持してください。

- 機器ごとの 32 バイトの鍵には [TPM 2.0 への登録](docs/tpm2.ja.md)が必須です。保存するのは暗号文だけで、サービスはメモリ内の平文の鍵を使用します。復旧用コピーや PCR への紐付けはありません。管理者権限と起動経路を保護し、ディスクを暗号化してください。
- [起動時の自動再ペアリング](docs/autopair.ja.md)を有効にすると、同じ不一致を 2 回確認した場合に追加の確認なしで書き込みます。既存の TPM の暗号文、アプリ、設定を検査します。電源断やバスへの物理的な攻撃は防げません。Windows Hello が使えなくなったり、繰り返しの書き込みでフラッシュメモリーが劣化したりする可能性があります。
- [復帰時の修正パッケージ](docs/resume.ja.md)は、システムの全指紋センサーが使う `fprintd` 実行ファイルを選択します。Ubuntu の更新は継続してください。標準のデーモンやサービスファイルが変更されると、次回起動時に Ubuntu のデーモンに戻ります。
- 照合はホスト上で行います。`fprintd` は通常 `/var/lib/fprint/` に指紋の特徴データを保存します。機密性の高い生体情報として扱ってください。
- 初回セットアップに使う公開済みのプロトコル定数とテスト用の固定値には、各ユーザーの鍵は含まれません。ドライバーは全バイトが 0 の鍵を拒否します。管理者権限と機器への物理的なアクセスは信頼できる人に限定してください。
- 公開の報告には機種、BIOS、Ubuntu、カーネル、パッケージのバージョン、失敗した手順と機密情報を除いたエラーだけを記載してください。**鍵やそのハッシュ、指紋、テンプレート、通信記録、メーカーのファイル、ログ全文、ユーザー名、ホスト名、シリアル番号**は共有しないでください。
- 脆弱性についてはリポジトリの非公開報告機能を使用してください。機能がない場合は、詳細を伝える前に管理者へ非公開の連絡先を問い合わせてください。公開の報告に再現資料を添付しないでください。
