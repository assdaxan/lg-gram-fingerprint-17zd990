# 既存のペアリング鍵を TPM 2.0 で保護する

[使い方](../README.ja.md) · [한국어 (KR)](tpm2.md) · [English (EN)](tpm2.en.md) · **日本語 (JP)**

Ubuntu 26.04 とドライバー `0.3.0` 以降で使えるオプションです。センサーと一致する既存の 32 バイトの鍵の保存方法を変更します。センサーの鍵やアプリの書き換え、指紋の再登録は不要です。**パッケージを更新するだけでは鍵は移行されません。**

> [!WARNING]
> 移行に成功すると元の平文ファイルを上書きして削除します。**復旧用のコピーは作成しません。** TPM のクリア、マザーボードの交換、暗号化ファイルの紛失により鍵を復元できなくなり、再ペアリングが必要になる場合があります。SSD 上の古い物理ブロックや既存のバックアップまで消去される保証はありません。

## 移行前の確認

[通常のインストール](../README.ja.md#install)と指紋認証が正常に動作していることを確認します。パスワードでログインできるようにしてください。認証を終え、GNOME の指紋設定を閉じてください。信頼できるソースで[移行コード](../setup/migrate-tpm2.sh)を確認し、リポジトリのルートで実行します。

```bash
systemd-analyze has-tpm2
sudo ./setup/migrate-tpm2.sh probe
```

`probe` は一時的な乱数を TPM で暗号化し、別のサービスで復号できることを確認します。成功した場合だけ次に進みます。

## 一度だけ移行する

```bash
sudo ./setup/migrate-tpm2.sh migrate
```

ツールは元の鍵でセンサーとの通信を確認し、TPM で保護した認証情報を作成します。別のサービスで復号した結果を元の鍵と比較し、新しい方法でセンサーの認証とデバイスの認識を確認します。成功すると元のファイルを削除してサービスを再起動し、もう一度確認します。`TPM-only migration completed` と表示されれば完了です。

## 移行後または再起動後の確認

```bash
sudo ./setup/migrate-tpm2.sh check
fprintd-list "$USER"
fprintd-verify
```

`check` は平文ファイルがないことを確認し、指紋サービスを一時停止してセンサーとの通信を検証します。`TPM-only mode verified` が出たら登録済みの指で `verify-match` を確認してください。移行後は `migrate` や初回ペアリングを繰り返さないでください。エラーが起きたらパスワードでログインし、暗号化ファイルと状態ファイルを保持してください。TPM をクリアしないでください。

## 保護の範囲

- `systemd-creds --with-key=tpm2` で作成した暗号化ファイルは `/etc/credstore.encrypted/lg-gram-fp-pairing`、モードを示すファイルは `/var/lib/lg-gram-fingerprint/private/tpm2` です。パッケージを削除してもこの二つのファイルと `sensor-config.bin` は残ります。
- `fprintd` は [systemd の認証情報機能](https://systemd.io/CREDENTIALS/)を通して実行時に復号した鍵を受け取ります。サービスのスワップとコアダンプを制限します。TPM モードでは `pairing.bin` に自動的に戻る動作と初回ペアリングを無効にします。
- [起動時の測定値（PCR）](https://www.freedesktop.org/software/systemd/man/latest/systemd-creds.html)には固定しません。ストレージを取り外した際の鍵の流出リスクを低減します。同じ機器の管理者や別の OS を起動できる人が鍵を入手する可能性は残ります。ディスク暗号化もお勧めします。
- 指紋の特徴データ、GNOME ログインキーリング、Windows のペアリングはこの機能の対象外です。[セキュリティ情報](../SECURITY.md#ja)
