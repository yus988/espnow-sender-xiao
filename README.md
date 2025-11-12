# espnow-sender-xiao

Seeed Studio XIAO ESP32C6 を使用した ESP-NOW 送信機プロジェクトです。シリアル経由で受け取った 8 バイトのコマ分割データを ESP-NOW ブロードキャストとして送信します。

## ビルドターゲット

| 環境 | 目的 | 主なビルドフラグ |
| ---- | ---- | ---------------- |
| `seeed_xiao_esp32c6` | 通常の送信機 | `USE_DISPLAY_UPDATE=1`, `AUTO_TEST_DEBUG=0` |
| `seeed_xiao_esp32c6_repeater` | 中継器（リピーター） | `REPEATER=1`, `USE_DISPLAY_UPDATE=0`, `AUTO_TEST_DEBUG=0` |

### 通常の送信機 (`seeed_xiao_esp32c6`)

1. `pio run -e seeed_xiao_esp32c6 -t upload`
2. ボタン 0 を押すと `TEST_DATA` (現状は `{1,99,99,13,0,100,100,0}`) を送信します。
3. シリアルに `category,wearer_id,device_pos,data_id,sub_id,L_Vol,R_Vol,playtype` の形式でラインを送ると即座に ESP-NOW でブロードキャストします。

### リピーター (`seeed_xiao_esp32c6_repeater`)

1. `pio run -e seeed_xiao_esp32c6_repeater -t upload`
2. 受信した 8 バイトデータのうち、3 番目の要素 (`device_pos`) が `99` のものだけを対象にします。
3. 対象データは `device_pos` を `50` に書き換えた上で、即座に ESP-NOW ブロードキャスト（FF:FF:FF:FF:FF:FF）として再送します。
4. それ以外のデータは遅延を発生させずに破棄します。

リピーター用ファームウェアではディスプレイ描画・テスト送信処理を完全に無効化し、遅延を最小限に抑えた構成にしています。

## Wireless_Sender との互換ポリシー

`Wireless_Sender` プロジェクトのリピーター実装と同じ挙動（`device_pos` が `99` の場合だけ `50` に書き換えて再送）を再現しています。既存の M5 系デバイスと組み合わせても同様のルーティング動作になります。

## 追加メモ

- ESP-NOW のチャネルは 1 に固定しています。
- XIAO ESP32C6 の外部アンテナを使用する場合は GPIO14 を HIGH に設定しています（`USE_EXTERNAL_ANTENNA` を参照）。
- リピーター環境でも `test` ディレクトリ以下のテストスケルトンは共通です。


