# 開発の手引き

Mod を手元で動かす方法と、自動テストの流し方。

## フォルダの構成

| フォルダ | 内容 |
|---|---|
| `addon/` | Mod の本体。Workshop に上げるのは、ここだけ |
| `tests/` | 自動テスト用のプロジェクト。`addon/` に依存する。公開しない |
| `tools/` | 起動とテストのためのスクリプト |
| `docs/` | 開発者向けの文書 |

`addon/scripts/Game/SKM/` の中は、次のように分ける。

| フォルダ | 内容 |
|---|---|
| `Core/` | 設定、ログ、分隊ごとの状態 |
| `Patches/` | ゲーム本体のクラスの書き換え (`modded class`)。1クラス1ファイルで、ファイル名は書き換えるクラスの名前にする |

ゲーム本体のクラスを書き換えるときは、元の処理 (`super`) を必ず呼び、その前後に条件を足す。丸ごとの置き換えは、他の Mod とぶつかるので避ける。自分で足すクラスには、接頭辞 `SKM_` を付ける。

## 要るもの

- Arma Reforger (Steam 版)。診断版の実行ファイル `ArmaReforgerSteamDiag.exe` が、本体と一緒に入っている
- 自動テストとコンパイルの確認には、Arma Reforger Tools (Steam のライブラリの「ツール」にある) と、Git Bash
- 専用サーバーで自動テストを流すには、Arma Reforger Server (Steam のライブラリの「ツール」か、SteamCMD で入れる)

ゲームを Steam の標準の場所以外に入れている場合は、環境変数 `SKM_GAME_DIR` に、ゲームのフォルダを設定する。Tools は `SKM_TOOLS_DIR`。専用サーバーには、標準の場所がないので、`SKM_SERVER_DIR` に、必ず設定する。

## 遊んで確かめる

1. このリポジトリを取得する

   ```
   git clone https://github.com/gjzkcal/reforger-skirmisher-ai.git
   ```

   取得済みなら、`git pull` で最新にする。

2. `tools\play.bat` をダブルクリックする

ゲームの診断版が、この Mod を読み込んだ状態で起動し、Game Master のワールド (Arland) が開く。Game Master の操作で、分隊や車両を置いて、動きを見る。

Workshop に上げる必要も、Workbench を開く必要もない。

注意。

- 同じ Steam のアカウントで、別の端末の Arma を動かしていると、起動できない
- 診断版は、通常版と見た目や操作が同じだが、開発用の表示 (`Win + Alt` で開く診断のメニュー) が使える

## 自動テスト

Git Bash で、リポジトリの直下から実行する。

```
bash tools/test.sh compile          # コンパイルだけ。ウィンドウは開かない
bash tools/test.sh run              # すべてのケースを流す。ゲームのウィンドウが開き、終わると閉じる
bash tools/test.sh run SETTINGS     # ケースを選ぶ。複数は + でつなぐ
```

### 専用サーバーで流す

```
SKM_SERVER_DIR='<専用サーバーのフォルダ>' bash tools/test.sh server
```

AI の処理はサーバーで動くので、AI の動きを確かめるテストは、専用サーバーで流せる。プレイヤーがいなくても、分隊は休止せず、命じた場所へ歩く (2026-11-30 に確かめた)。

- 診断版の実行ファイル `ArmaReforgerServerDiag.exe` を使う。専用サーバーと一緒に入っている
- ウィンドウは開かない。Steam にログインしないので、同じ Steam のアカウントで、別の PC のゲームが動いていても流せる
- ログは、`tests/profile/` に出る (Git の管理からは外してある)
- ワールドを `-server` で直接開く。サーバーの設定ファイル (`-config`) は、使えない。`-config` での起動は、Workshop に上がっている Mod しか読み込まず、手元の Mod を渡すと「-config cannot be used together with addons!」で止まる
- 専用サーバーには、カメラがない。テストは、物を出す場所として、決まった場所 (Arland の飛行場の近く) を使う。別の場所にするときは、環境変数 `SKMT_SITE` に `x,z` を入れる

### ケース

組を指定しないと、`SETTINGS`、`STATE`、`MOVE` を流す。車両のケースは、時間がかかるので、名前を指定して流す。

| ケース | 内容 |
|---|---|
| `SETTINGS` | 設定の読み込み |
| `STATE` | 分隊ごとの状態の入れ物 |
| `MOVE` | 分隊が、命じた場所へ歩く |
| `VEHICLE_UNARMED`、`VEHICLE_ARMED` | 車両に乗った分隊に、敵を歩いて近づかせる。車内に残る人数を、5秒おきに出す。武装のない車両と、機関銃付きの車両 |
| `VEHICLE_UNARMED_UNSHOT`、`VEHICLE_ARMED_UNSHOT` | 上と同じで、敵に撃たせない。「敵に気づいたが、まだ撃たれていない」場面 |
| `VEHICLE_SHOT_EARLIER` | 敵を出す前に、車内の、運転手でない兵士の1人に、弾のダメージを与える。その後は、敵に撃たせない。先に撃たれた車両の乗組員を、留めないことを見る |
| `VEHICLE_IMMOBILE_UNSHOT` | エンジンを壊して、動けなくした、武装のない車両。敵に撃たせない。何もできない車両の乗組員を、留めないことを見る |
| `VEHICLE_DRIVER_WOUNDED` | 運転手に出血を付けた、武装のない車両。負傷した運転手の車両を、留めないと判断することを見る |
| `VEHICLE_GETOUT` | 軽い煙の出ている車両に乗った分隊に、降車のウェイポイントを渡す。降車の命令が、Mod が有効でも通ることを見る |
| `VEHICLE_SMOKE`、`VEHICLE_HEAVYSMOKE`、`VEHICLE_IGNITING` | 車体を、軽い煙、濃い煙、着火しかけの状態にして、分隊に移動を命じる |

車両のケースの合否は、次のように判定する。

- 敵に撃たせないケース (名前が `_UNSHOT` で終わるものと、`VEHICLE_SHOT_EARLIER`、`VEHICLE_DRIVER_WOUNDED`): 敵に気づく前に、この Mod が乗組員を留めると判断するかを、期待と比べる (`HOLDCHECK` の行)。車両の機能が有効なら、武装のない車両では、運転席の兵士が降りたかどうかも見る。運ばれている歩兵が降りても、失敗にはしない。`VEHICLE_DRIVER_WOUNDED` は、判断だけを見る。負傷した兵士は、治療のために自分から降りることがあるため
- 煙の3つと `VEHICLE_GETOUT`: 車内に残った人数で見る。車両の機能が有効で、軽い煙か濃い煙のときは、車両が 15 m 以上動いたことも見る
- 車両の機能を切ったヘッダーを渡したときは、本体のままの動き (敵に気づくと全員が降りる、煙で全員が降りる) になっているかを、人数で見る車両の機能を切ったヘッダーを渡すと、本体のままの動きになっているかを判定する。ほかのケースは、撃ち合いの結果がばらつくので、値を出すだけで、残った人数では失敗にしない。

```
SKM_SERVER_DIR='<専用サーバーのフォルダ>' bash tools/test.sh server VEHICLE_SMOKE
SKMT_HEADER='{6B2E8D41A7C35FA1}Configs/SKMT/Header_VehicleOff.conf' SKM_SERVER_DIR='<専用サーバーのフォルダ>' bash tools/test.sh server VEHICLE_SMOKE
```

### テストの作り

- テストは、`tests/scripts/Game/SKMT/SKMT.c` にある。起動パラメータ `-skmtSuite` があるときだけ動き、結果を `SKMT,` で始まる行でログに出す
- `tools/test.sh` は、ゲームのログからその行を拾って表示し、`tests/data/` に保存する (Git の管理からは外してある)
- ミッションヘッダーを渡して試すときは、環境変数 `SKMT_HEADER` に、ヘッダーのリソースの名前を入れる

  ```
  SKMT_HEADER='{6B2E8D41A7C35FA0}Configs/SKMT/Header_VoiceOff.conf' bash tools/test.sh run SETTINGS
  ```

- 結果に含まれているはずの行を、環境変数 `SKMT_EXPECT` に入れると、なかったときに失敗になる

  ```
  SKMT_EXPECT='SKMT,SETTINGS,vehicle=1,voice=1,movement=1,engagement=1' bash tools/test.sh run SETTINGS
  ```

## 設定

機能のまとまりごとに、有効と無効を切り替えられる。設定は、ミッションヘッダーの `m_SKM_Settings` に持つ。書かなければ、すべて有効。

AI の動きに反映されているのは、`m_bVehicle` の一部だけ。ほかの項目は、値を読み込むところまでで、動きは、これから作る。

| 項目 | 内容 |
|---|---|
| `m_bVehicle` | 車両の乗組員が、戦えなくなるまで車両に留まる。できているのは、次の2つ。武装のない車両の乗組員が、敵に気づいただけでは降りず、車両か、乗っている兵士が撃たれてから降りる。軽い煙や濃い煙が出ただけでは降りず、着火しかけてから降りる。武装のない車両は、その車両で戦い続けられないので、最初に撃たれた時点で降りる |
| `m_bVoice` | 敵に位置を知られるまで、声を出さない |
| `m_bMovement` | 接敵が予想される分隊が、道路を離れて、身を隠せる場所を通る |
| `m_bEngagement` | 隠れてから撃ち始める。見えない相手に撃たれたら、隠れて探す |

専用サーバーでは、サーバーの設定ファイル (`config.json`) の `missionHeader` に書く想定。

```json
"missionHeader": {
  "m_SKM_Settings": {
    "m_bVoice": 0
  }
}
```

この書き方で、専用サーバーから読み込めるかは、まだ確かめていない。サーバーの設定ファイルを使う起動は、Workshop に上がっている Mod しか読み込まないので、この Mod を Workshop に上げてから確かめる。項目を書いた設定ファイルが、設定ファイルとして正しいと判定されるところまでは、確かめた (2026-11-30)。

## ログ

Mod が出すログは、`SKM,` で始まる。ゲームの開始時に、読み込んだ設定を出す。

```
SKM,START,vehicle=1,voice=1,movement=1,engagement=1
```
