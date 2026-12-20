# LG gram 17ZD990 指紋認証ドライバー

[한국어 (KR)](README.md) · [English (EN)](README.en.md) · **日本語 (JP)**

[初回ペアリング](docs/first-use.ja.md) · [トラブルシューティングとログイン設定](docs/troubleshooting.ja.md) · [セキュリティと報告](SECURITY.md#ja) · [TPM 2.0](docs/tpm2.ja.md) · [起動時の自動再ペアリング](docs/autopair.ja.md)

LG gram **17ZD990-VX5BK** の内蔵 Goodix SPI センサーを Ubuntu の `fprintd` で使うための、実験的な `libfprint` TOD プラグインです。GNOME で指紋を登録し、画面ロックを解除できます。LG・Goodix の公式製品ではありません。

> [!NOTE]
> スリープからの復帰後に指紋センサーが反応しない場合は、[復帰時の修正手順](docs/resume.ja.md)をご覧ください。`v0.5.1` では修正を別パッケージ `fprintd-resume-fix` で提供します。ペアリングと登録済みの指紋はそのまま使えます。

> [!WARNING]
> **インストール前にお読みください。** **TPM 2.0 への登録が必須です。** センサーの鍵と TPM で保護した鍵が一致している必要があります。初回ペアリングでは既存のセンサーの鍵を変更し、**センサーのアプリを消去して同じバージョンを書き直します。** Windows Hello が使えなくなったり、書き込みの中断でセンサーの復旧が必要になったりする可能性があります。元の鍵を復元する機能はありません。現在のペアリングを維持したい場合は、互換性の確認とビルドまでにしてください。通常の `.deb` に鍵やファームウェアの書き込み機能は含まれません。

## 1. 対応機種の確認

| 項目 | 対応条件・動作確認環境 |
| --- | --- |
| 製品 / ボード | `17ZD990-VX5BK` / `17Z990` |
| BIOS | `W1ZD1210 X64` |
| センサー / GPIO | `GXFP5A8B`（SPI 0.0）/ `INT34BB:00` |
| センサーのアプリ | `GF3268_GM168SEC_APP_20011` |
| OS | Ubuntu 26.04 LTS amd64、GNOME。実機は 26.04.1、カーネル `7.0.0-48-generic` |
| 指紋認証 | Ubuntu `libfprint 1.95.1+tod1`、`fprintd 1.94.5` |
| 鍵の保護 | TPM 2.0、`/dev/tpmrm0`、TPM 対応の systemd 259 |

次のコマンドで `v0.5.1` のソースを取得します。既に取得済みの場合は、`README.md` のあるディレクトリから機種の確認に進んでください。

```bash
git clone https://github.com/assdaxan/lg-gram-fingerprint-17zd990.git
cd lg-gram-fingerprint-17zd990
git checkout --detach v0.5.1
```

この確認はシステム情報を読み取るだけで、センサーを開きません。

```bash
./check-system.sh
```

`Platform matches` と表示された場合に進んでください。**センサーのアプリとペアリング状態は別途確認します。** 別の機種や BIOS、USB センサーでは作業を中止してください。同じ ACPI ID でも GPIO の配線が異なる場合があります。

<a id="build"></a>

## 2. 一般ユーザーでビルド

```bash
sudo apt update
sudo apt install --no-install-recommends build-essential meson ninja-build pkg-config \
  python3 libglib2.0-dev libssl-dev libopencv-dev libfprint-2-dev \
  libfprint-2-tod-dev libmbedtls-dev udev
./build-package.sh
(cd dist && sha256sum -c SHA256SUMS)
```

テストには合成パターンと模擬センサーを使用します。`TOD registration verified` と `.deb: OK` を確認してください。`dist/SHA256SUMS` はローカルで作成したパッケージの確認用です。

## 3. 状況に応じて手順を選ぶ

| 現在の状態 | 次の手順 |
| --- | --- |
| 既に TPM で鍵を保護している | `sudo ./setup/tpm2.sh check` に成功したら、**手順 4** に進みます。再登録や再ペアリングは不要です。 |
| 旧バージョンで平文の鍵を使用中 | **更新を中止**し、[旧バージョンからの移行手順](docs/tpm2.ja.md#legacy)を先に確認します。 |
| このセンサーで初めて使う | [TPM 登録](docs/tpm2.ja.md)の後に[初回ペアリング](docs/first-use.ja.md)を行い、`session=authenticated` を確認して **手順 4** に戻ります。 |
| Ubuntu の再インストール後や Windows の使用後に認証できなくなった、または鍵の状態が不明 | まず[診断手順](docs/troubleshooting.ja.md)で鍵の一致を確認します。指紋の再登録だけでは鍵の不一致は解消しません。 |

<a id="install"></a>

## 4. ドライバーのインストールと確認

`autopair` がインストール済みの場合は、[両方のパッケージを同時に更新](docs/resume.ja.md#upgrade)してください。

```bash
sudo apt install --no-remove ./dist/lg-gram-fp-17zd990-compat_0.5.1_amd64.deb
fprintd-list "$USER"
```

`Goodix GXFP5A8B fingerprint sensor` が表示されれば読み込みは成功です。初回は登録済みの指紋がなくても正常です。`No devices available` が出た場合は[トラブルシューティング](docs/troubleshooting.ja.md)をご覧ください。

パッケージは TOD プラグイン、診断コマンド、udev ルール、`fprintd` サービスの追加設定をインストールします。PAM、GDM、`sudo` の認証ポリシーは変更しません。他のパッケージの削除を求められた場合は中止してください。

## 5. 指紋の登録と認証

**ログイン中のユーザーで**実行します。以下は右手の人差し指の例です。別の指を登録する場合は両方のコマンドで同じ指の名前を指定します。登録済みの指紋を維持したい場合は認証だけを行ってください。

```bash
fprintd-enroll -f right-index-finger
```

最初はセンサーから指を離しておきます。案内に従って指の腹を当て、毎回完全に離してください。位置を少しずつ変えながら 12 回分のデータを登録します。重複確認の操作が加わることもあります。`enroll-completed` が表示されたら次を実行します。

```bash
fprintd-list "$USER"
fprintd-verify -f right-index-finger
```

`verify-match` が出ることを確認し、続いて未登録の指で認証が拒否されることも確かめます。

GNOME の画面ロック解除には Ubuntu の `libpam-fprintd` モジュールも必要です。未インストールの場合だけ次のコマンドを実行してください。このモジュールの導入時に Ubuntu の PAM 設定管理ツールが実行されることがあります。

```bash
sudo apt install --no-remove libpam-fprintd
```

**アカウントのパスワードでログインできることを確認してから**、`Super+L` で画面をロックして試してください。

GNOME の **設定 → システム → ユーザー → 指紋ログイン** でも登録できます。ログイン直後にパスワードを要求される場合は、[初回ログインにはパスワードを使い、画面ロックは指紋で解除する方法](docs/troubleshooting.ja.md#gnome)をご覧ください。

## TPM 2.0 への登録と鍵の保護

`0.4.0` からは平文の鍵ファイルを作成したり読み込んだりする機能がありません。初回登録でこの機器の TPM が保護する暗号化済みの認証情報だけを保存します。パッケージは鍵を生成・交換しません。復旧用コピーはありません。TPM のクリア、基板交換、OS の再インストール、暗号文の紛失により、既存のペアリングが使えなくなる場合があります。

[TPM への登録と確認手順](docs/tpm2.ja.md)

## 起動時の自動再ペアリング

Windows の使用後に鍵が変わる場合は[オプションパッケージ](docs/autopair.ja.md)を参照してください。初期状態では無効です。有効にすると、起動時に同じ不一致を 2 回確認した場合だけ、既存の TPM の鍵をセンサーに登録し、同じアプリを書き直します。Windows Hello に影響することがあります。バッテリー残量は AC 接続時 30% 以上、バッテリー駆動時 50% 以上が必要です。

## アンインストール

利用中の場合は先に[自動再ペアリングを無効化](docs/autopair.ja.md)してください。

```bash
sudo apt remove lg-gram-fp-17zd990-compat
```

削除後もセンサーの鍵とアプリ、TPM の暗号文と設定、登録済みの指紋は残ります。Windows のペアリング状態は自動的に復元されません。登録した指紋も消したい場合は、**ドライバーを削除する前に** GNOME の指紋設定で削除してください。TPM の暗号文を失うと再ペアリングが必要になることがあります。

## 検証範囲とクレジット

実機 1 台で Windows の使用後にセンサーと Ubuntu の TPM の鍵が一致しなくなる現象を確認しました。`0.4.0` で同じ TPM の鍵と同じバージョンのアプリを使って手動で再ペアリングした後、登録済みの指紋で認証できました。Windows で鍵が変わった正確な時点と原因は確認できていません。

`0.5.0` では自動機能を有効にして実機でサービスを直接起動し、鍵の一致、書き込み 0 回、TPM 暗号文の維持、登録済み指紋の認証成功を確認しました。自動書き込みと中断後の復旧は模擬センサーで試験しました。この版での電源投入からの起動、Windows との繰り返しの切り替え、他機種、他人受入率、偽造指紋への耐性は未検証です。

[Viet Ngo 氏の LG gram プロジェクト](https://github.com/vietnqw/lg-gram-fingerprint-linux/tree/d4fe9345d3e7c3efc9892413d34b150db3a74380)をベースにしています。[開発とテスト](docs/development.md) · [変更点と著作権](NOTICE) · [LGPL-2.1-or-later](LICENSE) · [MIT 表示](LICENSES/goodix-fp-dump-MIT.txt)
