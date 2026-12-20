# 診断とログイン設定

[メインガイド](../README.ja.md) · [初回ペアリング](first-use.ja.md) · [한국어 (KR)](troubleshooting.md) · [English (EN)](troubleshooting.en.md) · **日本語 (JP)**

## トラブルシューティング

[TPM への登録と確認手順](tpm2.ja.md)

まず自分のアカウントで `fprintd-list "$USER"` を実行します。サービスは使用していないときに終了し、必要に応じて起動します。

| 症状 | 確認すること |
| --- | --- |
| スリープからの復帰後だけセンサーが反応しない、または `already been opened` と表示される | [復帰時の修正手順](resume.ja.md)をご覧ください。再ペアリングは不要です。 |
| `Platform matches` が表示されない | 製品名、BIOS、GPIO と SPI のパスを確認します。別の機種では中止してください。 |
| ビルドで `libfprint-2-tod-1` や `opencv4` が見つからない | Ubuntu 26.04 amd64 用の[ビルドに必要なパッケージ](../README.ja.md#build)、特に `libfprint-2-tod-dev` と `libopencv-dev` を確認してください。 |
| `A verified TPM 2.0 credential is mandatory` またはサービスの起動失敗 | `sudo ./setup/tpm2.sh check` を実行し、[TPM の手順](tpm2.ja.md)を確認してください。既存の鍵と暗号文は保持します。 |
| `No devices available` | 指紋設定の画面を閉じ、下記の診断を行います。この機器用の他の TOD ドライバーとの同時インストールは避けてください。 |
| `spidev buffer too small` | 作業を保存して再起動します。他のサービスが小さいバッファーで先にモジュールを読み込むと再発することがあります。使用中のモジュールを強制的に取り外さないでください。 |
| `Device was already claimed` または `in use` | GNOME の指紋設定と他の指紋ツールを閉じてから再試行します。 |
| `enroll-retry-scan` または認証の失敗が多い | センサーを清掃し、指を離した状態で開始してください。指の腹で中央を覆い、毎回完全に指を離します。 |
| `verify-match` が出るのにロックを解除できない | `libpam-fprintd` のインストールと GNOME のユーザー設定を確認します。一般ユーザーで `gsettings get org.gnome.login-screen enable-fingerprint-authentication` を実行し、設定の変更は管理ポリシーの範囲内で行ってください。 |

### インストール後の通信確認

次のコマンドは `fprintd` を一時的に停止し、センサーをリセットします。ログイン、指紋登録、認証の最中には実行しないでください。最後の行でサービスを再起動します。二つの診断コマンドは、指紋登録や鍵とアプリの変更を行いません。

```bash
sudo systemctl stop fprintd.service
sudo lg-gram-fp-compat check
sudo lg-gram-fp-compat session
sudo systemctl start fprintd.service
```

- `final_status=ok` は状態の読み出しが完了したことを示します。`matching_tpm_key=yes` と `session=authenticated` も確認してください。
- `matching_tpm_key=no` は、センサーの鍵と TPM で保護した鍵の不一致を示します。`public_key_detected=yes` はドライバーが拒否する既知の初期値です。アクセス権を緩めたり指紋を再登録したりしても解決しません。
- 鍵が一致してもセッションが失敗する場合は、設定ファイルとセンサーのバージョンを確認します。バージョンが異なる場合や原因が不明な場合は書き込みを行わないでください。
- 詳細はローカルで `journalctl -b -u fprintd.service --no-pager -n 30` を確認します。公開の報告には[機密情報を取り除いたエラーの要約](../SECURITY.md#ja)だけを記載してください。

Windows の使用後に鍵が変わる場合は、[起動時の自動再ペアリング](autopair.ja.md)を選択できます。初めて有効にする前に、手動で認証できる状態に戻してください。

<a id="gnome"></a>

## 初回ログインにはパスワードを使い、画面ロックは指紋で解除する

指紋でログインした場合、[GNOME のログインキーリング](https://wiki.gnome.org/Projects/GnomeKeyring/Pam)を開くパスワードが PAM に渡されません。そのため、デスクトップの表示後に再度パスワードを求められる場合があります。

Ubuntu 26.04 の GDM では、必要に応じて**ログイン画面だけで指紋認証を無効にする**ことができます。起動後とログアウト後の新しいログインに適用されます。ログイン済みのセッションのロック画面は別の設定を使います。組織が管理する機器では事前に管理ポリシーを確認してください。

1. `sudoedit /etc/gdm3/greeter.dconf-defaults` でファイルを開き、元の値を記録するかバックアップを保存します。
2. 既存の `[org/gnome/login-screen]` セクションに次の二つの項目を追加、または変更します。セクションとキーが重複しないようにします。スマートカードなど他の認証方式の設定は変更しません。

```ini
[org/gnome/login-screen]
enable-password-authentication=true
enable-fingerprint-authentication=false
```

3. 作業を保存し、通常の手順で再起動します。GDM は起動時に設定を読み取ります。GDM を強制的に再起動すると現在のセッションが終了することがあります。
4. パスワードでログインし、`Super+L` で指紋認証を確認してください。元に戻すときは二つの項目を以前の設定に戻し、再起動します。

キーリングのパスワードを空にしたり、`/etc/pam.d/common-auth` を直接編集したりする必要はありません。センサーの鍵の [TPM 保護](tpm2.ja.md)は GNOME キーリングや `sudo` の認証ポリシーを変更しません。 [GNOME の指紋ログインのヘルプ](https://help.gnome.org/gnome-help/session-fingerprint.html)
