# LG gram 17ZD990 指紋認証ドライバー

[한국어 (KR)](README.md) · [English (EN)](README.en.md) · **日本語 (JP)**

[初回ペアリング](docs/first-use.ja.md) · [トラブルシューティングとログイン設定](docs/troubleshooting.ja.md) · [セキュリティと報告](SECURITY.md#ja) · [TPM 2.0](docs/tpm2.ja.md)

LG gram **17ZD990-VX5BK** の内蔵 Goodix SPI センサーを Ubuntu の `fprintd` で使うための、実験的な `libfprint` TOD プラグインです。GNOME で指紋を登録し、画面ロックを解除できます。LG・Goodix の公式製品ではありません。

> [!WARNING]
> **インストール前にお読みください。** センサーの鍵とローカルの鍵が一致している必要があります。初回ペアリングでは既存のセンサーの鍵を変更し、**センサーのアプリを消去して同じバージョンを書き直します。** Windows Hello が使えなくなったり、書き込みの中断でセンサーの復旧が必要になったりする可能性があります。元の鍵を復元する機能はありません。現在のペアリングを維持したい場合は、互換性の確認とビルドまでにしてください。通常の `.deb` に鍵やファームウェアの書き込み機能は含まれません。

## 1. 対応機種の確認

| 項目 | 対応条件・動作確認環境 |
| --- | --- |
| 製品 / ボード | `17ZD990-VX5BK` / `17Z990` |
| BIOS | `W1ZD1210 X64` |
| センサー / GPIO | `GXFP5A8B`（SPI 0.0）/ `INT34BB:00` |
| センサーのアプリ | `GF3268_GM168SEC_APP_20011` |
| OS | Ubuntu 26.04 LTS amd64、GNOME。実機は 26.04.1、カーネル `7.0.0-48-generic` |
| 指紋認証 | Ubuntu `libfprint 1.95.1+tod1`、`fprintd 1.94.5` |

リポジトリをクローンするかソースアーカイブを展開し、`README.md` のあるディレクトリで実行します。次のコマンドはシステム情報だけを読み取り、センサーにはアクセスしません。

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
| このドライバーを使用中で、更新したい | **手順 4** に進みます。再ペアリングは不要です。 |
| 初めて使う、または Ubuntu を再インストールした | [初回セットアップ](docs/first-use.ja.md)を行い、`session=authenticated` を確認してから **手順 4** に戻ります。 |
| Windows の使用後に認証できなくなった、または鍵の状態が不明 | まず[診断手順](docs/troubleshooting.ja.md)で鍵の一致を確認します。指紋の再登録だけでは鍵の不一致は解消しません。 |

<a id="install"></a>

## 4. ドライバーのインストールと確認

```bash
sudo apt install --no-remove ./dist/lg-gram-fp-17zd990-compat_0.3.0_amd64.deb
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

## 既存の鍵を TPM 2.0 で保護する

ドライバーのインストールと動作確認が終わったら、必要に応じて既存の鍵をこの機器の TPM で保護できます。センサーの書き換えはありません。成功すると平文ファイルを削除し、復旧用のコピーは作成しません。TPM のクリアやマザーボードの交換前に注意事項を確認してください。

[TPM への移行と確認手順](docs/tpm2.ja.md)

## アンインストール

```bash
sudo apt remove lg-gram-fp-17zd990-compat
```

削除後もセンサーの鍵とアプリ、ローカルの鍵と設定、登録済みの指紋は残ります。Windows のペアリング状態は自動的に復元されません。登録した指紋も消したい場合は、**ドライバーを削除する前に** GNOME の指紋設定で削除してください。ローカルの鍵を失うと再ペアリングが必要になることがあります。

## 検証範囲とクレジット

実機 1 台で従来の `0.2.0` による指紋登録、本人の認証、別の指の拒否、画面ロック解除、再起動後の動作を確認しました。`0.3.0` への更新後に TPM への移行、平文ファイルの削除、サービスの再起動、センサーとの TLS 認証、登録済みの指紋の照合を実機で確認しました。TPM 移行後の再起動は未検証です。他機種、Windows との繰り返しの切り替え、サスペンドからの復帰、他人受入率、偽造指紋への耐性も未検証です。

[Viet Ngo 氏の LG gram プロジェクト](https://github.com/vietnqw/lg-gram-fingerprint-linux/tree/d4fe9345d3e7c3efc9892413d34b150db3a74380)をベースにしています。[開発とテスト](docs/development.md) · [変更点と著作権](NOTICE) · [LGPL-2.1-or-later](LICENSE) · [MIT 表示](LICENSES/goodix-fp-dump-MIT.txt)
