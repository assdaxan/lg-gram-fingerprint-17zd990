# 起動時の自動再ペアリング

[使用ガイド](../README.ja.md) · [한국어 (KR)](autopair.md) · [English (EN)](autopair.en.md) · **日本語 (JP)**

Windows で指紋センサーを使った後に、センサーの鍵と Ubuntu の TPM で保護した鍵が一致しなくなる場合のための**オプション**です。通常のドライバーは鍵やアプリを書き込みません。別パッケージをインストールし、明示的に有効にした場合だけ起動時に確認します。

> [!WARNING]
> センサーから 2 回読み取った鍵の確認値が同じで、いずれも Ubuntu の鍵と一致しない場合、追加の確認なしにセンサーのペアリングを変更し、同じバージョンの `20011` アプリを消去して書き直します。Windows Hello が使えなくなる可能性があります。Windows で毎回ペアリングが変わると、OS を切り替えるたびに書き込み回数が増えます。電源が切れると復旧が必要になる場合があります。両方の OS にパスワードや PIN でログインできることを確認してください。

## インストールと有効化

まず[通常のドライバー 0.5.2](../README.ja.md#install) をインストールし、Ubuntu で登録済みの指紋が使えることを確認します。すでに鍵が異なる場合は[診断手順](troubleshooting.ja.md)と[手動ペアリング](first-use.ja.md)を先に行ってください。既存の TPM 登録は維持します。

[初回セットアップ](first-use.ja.md)に従って `cabextract` と `curl` をインストールしてください。両方のファイルが準備済みであればダウンロードの行は省略できます。対応する CAB ファイルからの準備も可能です。

```bash
./setup/prepare.py --download
```

[リリース](https://github.com/assdaxan/lg-gram-fingerprint-17zd990/releases/tag/v0.5.2) から `lg-gram-fp-17zd990-autopair_0.5.2_amd64.deb` と `SHA256SUMS` を `dist/` に取得した場合は、次のコマンドで確認してください。`autopair` のファイル名の横に `OK` と表示されたらビルドを省略できます。

```bash
(cd dist && test -f lg-gram-fp-17zd990-autopair_0.5.2_amd64.deb && sha256sum --check --ignore-missing SHA256SUMS)
```

ソースからビルドする場合のみ、[ビルド用パッケージ](../README.ja.md#build)を導入し、次のコマンドを実行します。

```bash
assets="$HOME/.cache/lg-gram-fp-17zd990/20011"
LGFP_TEST_BLOBS="$assets" ./setup/build-autopair.sh
(cd dist && sha256sum -c SHA256SUMS.autopair)
```

パッケージをインストールします。有効化は次の手順で行います。

```bash
sudo apt install --no-remove ./dist/lg-gram-fp-17zd990-autopair_0.5.2_amd64.deb
```

指紋設定の画面を閉じ、`fprintd` が終了するまで約 30 秒待ちます。次のコマンドは現在のセンサーと TPM の鍵で認証してから起動時の再ペアリングを許可します。有効化の際にセンサーへの書き込みは行いません。

```bash
sudo lg-gram-fp-autopair enable "$HOME/.cache/lg-gram-fp-17zd990/20011"
sudo lg-gram-fp-autopair status
```

`boot=enabled`、`authorization=current`、`image=verified`、`pending=no` を確認してください。検証したアプリと TPM の**暗号文**の照合値を管理者専用の `/var/lib/lg-gram-fingerprint/autopair/` に保存します。鍵の新規登録や平文での保存は行いません。起動時のダウンロードもありません。

## 次回の起動時に確認する

サービスは `fprintd` の前に一度実行され、確認が終わると終了します。例の指は登録した指に合わせて変更してください。ログは手元だけで確認します。

```bash
sudo journalctl -b -u lg-gram-fp-autopair.service --no-pager -n 20
fprintd-list "$USER"
fprintd-verify -f right-index-finger
```

| 結果 | 意味と対応 |
| --- | --- |
| `autopair=matched` | 鍵が一致したため、書き込みはありません。 |
| `autopair=repaired` | アプリの再書き込みとセンサーの認証が完了しました。登録済みの指で試してください。 |
| `autopair=deferred` | AC 接続時は 30% 以上、バッテリー駆動時は 50% 以上の残量が必要です。電源の状態が読めない場合も保留します。電源を確保し、次回の起動時に確認してください。 |
| `pending=yes` またはエラー | [診断手順](troubleshooting.ja.md)を確認してください。書き込みが中断した場合や書き込み後の認証に失敗した場合は、再起動後も自動処理を停止します。[手動復旧](first-use.ja.md#recovery)後に認証を確認してから、再び有効にします。 |

指紋の不一致、通信エラー、TPM エラー、不明なバージョン、ブートローダー状態では自動書き込みをしません。書き込みは起動 1 回につき最大 1 回です。作業中は通常のスリープ、シャットダウン、カバーを閉じたときの処理を抑止しますが、強制終了や電源断は防げません。AC 接続を推奨します。

## 無効化と削除

最初のコマンドで自動機能を停止します。次のコマンドでオプションパッケージも削除します。

```bash
sudo lg-gram-fp-autopair disable
sudo apt remove lg-gram-fp-17zd990-autopair
```

保存したアプリのコピーと許可情報だけを削除し、未完了の印は残します。TPM 登録、センサー上のアプリ、登録済みの指紋は維持されます。Windows の元の鍵は復元されません。更新時は両パッケージのバージョンを合わせて一緒にインストールしてください。
