# スリープ復帰後の指紋認証の修正

[メインガイド](../README.ja.md) · [한국어 (KR)](resume.md) · [English (EN)](resume.en.md) · **日本語 (JP)**

通常は認証できるのに、認証中にふたを閉じると復帰後にセンサーが反応しない、または `already been opened` と表示される場合の修正です。スリープ中にデバイスが使用中で閉じられなかった場合、修正版の `fprintd` は以前のクライアントが使用を終えたことを確認し、復帰時または次の使用要求時にデバイスを閉じてから改めて開きます。

`v0.5.2` のセンサー準備時間の短縮は**通常のドライバー**に含まれます。別パッケージ **`fprintd-resume-fix`** は認証中のスリープでデバイスを開き直せない問題を修正します。`v0.5.1` と同じパッケージなので、導入済みなら再インストールは不要です。既存のペアリングと登録済みの指紋は維持してください。Windows の使用後に鍵が一致しない場合は[診断手順](troubleshooting.ja.md)をご覧ください。

## インストールと確認

対象は Ubuntu 26.04 amd64 の `fprintd 1.94.5-4` です。システム上の全指紋センサーがこのサービスを共有します。パスワードでログインできることを確認し、認証や登録を終えてから作業してください。アーキテクチャやバージョンが異なる場合は中止します。

```bash
dpkg --print-architecture
dpkg-query -W fprintd
```

[リリース](https://github.com/assdaxan/lg-gram-fingerprint-17zd990/releases/tag/v0.5.2)から `fprintd-resume-fix_1.94.5-4+resume1_amd64.deb` と `SHA256SUMS` を同じフォルダーにダウンロードします。そのフォルダーで以下を実行し、**修正パッケージの名前の横に `OK`** が表示されることを確認してください。

```bash
sha256sum --check --ignore-missing SHA256SUMS
```

```bash
sudo apt install --no-remove ./fprintd-resume-fix_1.94.5-4+resume1_amd64.deb
sha256sum --check /usr/libexec/fprintd-resume-fix/files.sha256
```

3 ファイルすべての一致を確認します。変更はサービスの次回起動時に有効になります。指紋設定を閉じ、アイドル状態のサービスが終了するまで約 30 秒待ってから確認してください。

```bash
fprintd-list "$USER"
ps -p "$(systemctl show fprintd.service -p MainPID --value)" -o args=
```

`/usr/libexec/fprintd-resume-fix/fprintd` が表示されれば修正版が動作中です。復帰後に登録済みの指でロックを解除できることを確認します。Ubuntu のデーモン本体、基本サービスファイル、修正版の実行ファイルが変わると、次回起動時に Ubuntu のデーモンへ戻ります。チェックサムは書き換えず、新しいバージョンとの互換性を確認してください。

## 削除

```bash
sudo apt remove fprintd-resume-fix
```

次回のサービス起動から Ubuntu 標準のデーモンが動作します。既存の指紋とドライバーは保持されます。

<a id="upgrade"></a>

## ドライバーも更新する場合

ドライバー `0.5.0` でも修正パッケージだけを追加できます。`autopair` が既にインストールされている場合に限り、通常のドライバーと一緒に更新してください。[リリース](https://github.com/assdaxan/lg-gram-fingerprint-17zd990/releases/tag/v0.5.2)から同じバージョンの 2 ファイルを取得し、上記の方法で**両方を検証**してから実行します。`autopair` を使用しない場合は[通常のインストール手順](../README.ja.md#install)に従います。

```bash
sudo apt install --no-remove ./lg-gram-fp-17zd990-compat_0.5.2_amd64.deb \
  ./lg-gram-fp-17zd990-autopair_0.5.2_amd64.deb
```

## 検証範囲

17ZD990-VX5BK 1 台でこの修正パッケージとドライバー `0.5.0` を使い、スリープ復帰後の指紋認証とロック解除を確認しました。同じ機種で 0.5.2 のドライバーコードを使い、[センサー準備時間](../README.ja.md#timing)も測定しました。

スリープ中に仮想外付けセンサーを取り外す試験では、両デーモンとも復帰 3 秒後に一覧に残り、使用要求は拒否されました。[ソースとテスト](development.md#resume)
