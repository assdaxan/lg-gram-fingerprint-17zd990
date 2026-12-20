# LG gram 17ZD990 指紋認証ドライバー

[한국어 (KR)](README.md) · [English (EN)](README.en.md) · **日本語 (JP)**

[初回ペアリング](docs/first-use.ja.md) · [トラブルシューティングとログイン設定](docs/troubleshooting.ja.md) · [セキュリティと報告](SECURITY.md#ja) · [TPM 2.0](docs/tpm2.ja.md) · [起動時の自動再ペアリング](docs/autopair.ja.md)

LG gram **17ZD990-VX5BK** の内蔵 Goodix SPI センサーを Ubuntu の `fprintd` で使うための、実験的な `libfprint` TOD プラグインです。GNOME で指紋を登録し、画面ロックを解除できます。LG・Goodix の公式製品ではありません。

> [!NOTE]
> **[v0.5.2](https://github.com/assdaxan/lg-gram-fingerprint-17zd990/releases/tag/v0.5.2) では、ふたを開けてからセンサーが使えるまでの時間を短縮しました。** センサーが正常に応答すればリセットを省き、タイムアウト時はリセットして一度だけ再試行します。ペアリングと登録済みの指紋はそのまま使えます。
>
> スリープ復帰後にセンサーが反応しなくなる場合は、[別パッケージ `fprintd-resume-fix`](docs/resume.ja.md) をご覧ください。`v0.5.1` で導入済みの修正版はそのまま使えます。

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

`v0.5.2` のソースに含まれる互換性確認とセットアップ用のツールを使います。同じバージョンを取得済みの場合は、リポジトリのルートで `./check-system.sh` から始めてください。

```bash
git clone https://github.com/assdaxan/lg-gram-fingerprint-17zd990.git
cd lg-gram-fingerprint-17zd990
git checkout --detach v0.5.2
```

この確認はシステム情報を読み取るだけで、センサーを開きません。

```bash
./check-system.sh
```

`Platform matches` と表示された場合に進んでください。**センサーのアプリとペアリング状態は別途確認します。** 別の機種や BIOS、USB センサーでは作業を中止してください。同じ ACPI ID でも GPIO の配線が異なる場合があります。

<a id="build"></a>

## 2. ドライバーパッケージの準備

### ビルド済みパッケージを使う

[v0.5.2 リリース](https://github.com/assdaxan/lg-gram-fingerprint-17zd990/releases/tag/v0.5.2) から通常のドライバー `lg-gram-fp-17zd990-compat_0.5.2_amd64.deb` と `SHA256SUMS` を取得し、ソースのルートに `dist/` を作って保存してください。`autopair` が導入済みの場合は `lg-gram-fp-17zd990-autopair_0.5.2_amd64.deb` も同じ場所に保存します。

```bash
(cd dist && test -f lg-gram-fp-17zd990-compat_0.5.2_amd64.deb && sha256sum --check --ignore-missing SHA256SUMS)
```

**インストールする各ファイルの横に `OK` と表示されることを確認します。** `--ignore-missing` は未取得のファイルをスキップします。既存のペアリングが正常なら、ビルドツールの導入を省いて **手順 3** に進んでください。

### ビルドに必要なパッケージのインストール

[初回ペアリングツール](docs/first-use.ja.md) またはドライバーのビルドに必要です。初回インストールでビルド済みのドライバーを使う場合は、以下の依存パッケージを導入して **手順 3** に進んでください。

```bash
sudo apt update
sudo apt install --no-install-recommends build-essential meson ninja-build pkg-config \
  python3 libglib2.0-dev libssl-dev libopencv-dev libfprint-2-dev \
  libfprint-2-tod-dev libmbedtls-dev udev
```

### 一般ユーザーでドライバーをソースからビルド

```bash
./build-package.sh
(cd dist && sha256sum -c SHA256SUMS)
```

テストには合成パターンと模擬センサーを使用します。`TOD registration verified` と `.deb: OK` を確認してください。`dist/SHA256SUMS` はローカルで作成したパッケージの確認用です。

導入済みの `autopair` もソースから更新する場合は、`./setup/build-autopair.sh` も実行します。両パッケージのバージョンをそろえてください。

## 3. 状況に応じて手順を選ぶ

| 現在の状態 | 次の手順 |
| --- | --- |
| このセンサーで初めて使う | [TPM 登録](docs/tpm2.ja.md)の後に[初回ペアリング](docs/first-use.ja.md)を行い、`session=authenticated` を確認して **手順 4** に戻ります。 |
| TPM 登録とセンサーのペアリングが完了している | `sudo ./setup/tpm2.sh check` に成功したら、再登録や再ペアリングをせずに **手順 4** に進みます。 |
| Ubuntu の再インストール後や Windows の使用後に認証できなくなった、または鍵の状態が不明 | まず[診断手順](docs/troubleshooting.ja.md)で鍵の一致を確認します。指紋の再登録だけでは鍵の不一致は解消しません。 |
| 旧バージョンの平文の鍵を使っている、または `Legacy key found` と表示される | **更新を中止**し、先に[既存の鍵の移行手順](docs/tpm2.ja.md#legacy)を確認してください。 |

TPM 登録の確認に失敗した場合は、インストールを中止し、[TPM の手順](docs/tpm2.ja.md)に従ってください。既存の鍵ファイルはそのまま残してください。

<a id="install"></a>

## 4. ドライバーのインストールと確認

指紋認証や登録を終えてから、**インストールコマンドを一つだけ**選んでください。通常のドライバーだけを使う場合は次を実行します。

```bash
sudo apt install --no-remove ./dist/lg-gram-fp-17zd990-compat_0.5.2_amd64.deb
```

`autopair` が導入済みの場合は、**両方のパッケージを同時に**更新します。起動時間を短縮するために、このオプションを新たに導入したり有効にしたりする必要はありません。

```bash
sudo apt install --no-remove ./dist/lg-gram-fp-17zd990-compat_0.5.2_amd64.deb \
  ./dist/lg-gram-fp-17zd990-autopair_0.5.2_amd64.deb
```

インストール後、ログイン中のユーザーで確認します。

```bash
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

登録ツールはこの機器の TPM 2.0 でペアリング用の鍵を保護し、暗号化した認証情報だけをディスクに保存します。ドライバーは `systemd` から鍵を受け取り、鍵の生成や交換は行いません。

復旧用のコピーはありません。TPM のクリアや基板の交換により、既存のペアリングが使えなくなる場合があります。OS の再インストールなどで暗号文を失った場合も同様です。

[TPM への登録と確認手順](docs/tpm2.ja.md)

## 起動時の自動再ペアリング

Windows の使用後に鍵が変わる場合は[オプションパッケージ](docs/autopair.ja.md)を参照してください。初期状態では無効です。有効にすると、起動時に同じ不一致を 2 回確認した場合だけ、既存の TPM の鍵をセンサーに登録し、同じアプリを書き直します。Windows Hello に影響することがあります。バッテリー残量は AC 接続時 30% 以上、バッテリー駆動時 50% 以上が必要です。

## アンインストール

利用中の場合は先に[自動再ペアリングを無効化](docs/autopair.ja.md)してください。

```bash
sudo apt remove lg-gram-fp-17zd990-compat
```

削除後もセンサーの鍵とアプリ、TPM の暗号文と設定、登録済みの指紋は残ります。Windows のペアリング状態は自動的に復元されません。登録した指紋も消したい場合は、**ドライバーを削除する前に** GNOME の指紋設定で削除してください。TPM の暗号文を失うと再ペアリングが必要になることがあります。

<a id="timing"></a>

## 検証範囲とクレジット

17ZD990-VX5BK 1 台で `0.5.0` と `v0.5.2` に含まれるドライバーコードの先行ビルドを比較しました。以下は `fprintd` の `Claim` が完了するまでの**センサー準備時間**の中央値です。指を置くまでの待ち時間、照合や画面ロック解除の時間は含みません。

| 測定条件 | 0.5.0 | 0.5.2 先行ビルド | 短縮率 |
| --- | ---: | ---: | ---: |
| サービスの起動から初回オープンまで（各 3 回） | 2.362 秒 | 1.156 秒 | 51.1% |
| サービス実行中の再オープン（各 6 回） | 1.066 秒 | 0.348 秒 | 67.4% |

`0.5.0` では実機 1 台で自動再ペアリングを有効にし、起動時に動作するサービスを手動で実行しました。センサーの鍵と TPM で保護した鍵が一致したため、サービスはセンサーに書き込まず、TPM の暗号文も変わりませんでした。登録済みの指紋で認証に成功しました。

Windows の使用後にセンサーと Ubuntu の TPM の鍵が一致しなくなった事例がありました。変更の時期と原因は特定できていません。[診断手順](docs/troubleshooting.ja.md)をご覧ください。

自動書き込みと書き込み中断後の復旧は、模擬センサーでのみ試験しました。電源を切った状態からの起動、Windows と Ubuntu の繰り返しの切り替え、他機種、他人受入率、偽造指紋への耐性は未検証です。

[Viet Ngo 氏の LG gram プロジェクト](https://github.com/vietnqw/lg-gram-fingerprint-linux/tree/d4fe9345d3e7c3efc9892413d34b150db3a74380)をベースにしています。[開発とテスト](docs/development.md) · [著作権表示](NOTICE) · [LGPL-2.1-or-later](LICENSE) · [MIT 表示](LICENSES/goodix-fp-dump-MIT.txt)
