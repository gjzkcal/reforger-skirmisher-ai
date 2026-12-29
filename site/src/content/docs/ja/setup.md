---
title: 入れ方と設定
description: Skirmisher AI をサーバーに入れる方法、機能の切り方、動いているかの確かめ方。
---

## 入れ方

[Workshop](https://reforger.armaplatform.com/workshop/6B2E8D41A7C35F90) で、テスト版として公開しています。検索には出ません。Mod の ID は `6B2E8D41A7C35F90` です。

専用サーバーには、次のように入れます。

1. サーバーの `config.json` を開きます。
2. `game` の中の `mods` に、この Mod を足します。ほかの Mod があれば、その並びに加えます。
3. サーバーを再起動します。起動するときに、Mod がダウンロードされます。

```json
{
  "game": {
    "mods": [
      {
        "modId": "6B2E8D41A7C35F90",
        "name": "Skirmisher AI"
      }
    ]
  }
}
```

使われるのは、いちばん新しい版です。版を固定するときは、名前の次に `"version"` を足します。

```json
{
  "modId": "6B2E8D41A7C35F90",
  "name": "Skirmisher AI",
  "version": "0.1.0"
}
```

### 開発中の版を試す

今のコードは、Steam 版の Arma Reforger が入った Windows の PC で試せます。

1. [GitHub](https://github.com/gjzkcal/reforger-skirmisher-ai) からコードをダウンロードします。
2. `tools\play.bat` をダブルクリックします。

Mod を読み込んだ状態でゲームが起動し、Arland の Game Master が開きます。分隊を置いて、動きを見てください。起動するのは、ゲームに付属する診断用の実行ファイルです。

ゲームを Steam の標準の場所以外に入れている場合は、先に環境変数 `SKM_GAME_DIR` に、ゲームのフォルダを設定してください。同じ Steam のアカウントで、別の PC の Arma を動かしている間は、起動できません。

## 機能を切る

機能は、初めはすべて有効です。切るときは、次のようにします。

1. サーバーの `config.json` を開きます。
2. `game` の中の `gameProperties` を探します。
3. その中の `missionHeader` に、切りたい機能の項目を、値 `0` で書きます。
4. サーバーを再起動します。

次の例は、声の機能だけを切ります。`mods` などを書いた `game` がすでにあれば、その中に `gameProperties` を並べます。`game` を2つ書かないでください。

```json
{
  "game": {
    "gameProperties": {
      "missionHeader": {
        "m_bSKM_Voice": 0
      }
    }
  }
}
```

| 項目 | 切り替わるもの |
|---|---|
| `m_bSKM_Vehicle` | [車両](../features/#車両): 車両からすぐに降りない。自動装填の間も目標を狙い続ける |
| `m_bSKM_Voice` | [声](../features/#声): 見つかるまで声を出さない |
| `m_bSKM_Movement` | [移動](../features/#移動): 道路を避ける、隠れながら進む、障害物を回り込む |
| `m_bSKM_Engagement` | [交戦](../features/#交戦): 隠れてから撃つ、見えない相手から隠れて探す、自分のそばの茂み越しに撃つ |

残したい機能は、書かなくて構いません。書かなかった機能は、シナリオの設定に従います。

シナリオが切っている機能は、`1` と書くと有効に戻せます。

書いた値は、サーバーが最初に開くシナリオの値と比べます。違っていれば、後で開くシナリオでも、書いた値を使います。同じなら、書かなかったものとして扱い、後で開くシナリオでは、そのシナリオの値に従います。

## 動いているかを確かめる

サーバーのログ (`console.log`) で、`SKM,START` を含む行を探します。

```text
SKM,START,vehicle=1,voice=0,movement=1,engagement=1
```

`1` が有効、`0` が無効です。この行がなければ、Mod は読み込まれていません。

:::caution[注意]
項目の名前を間違えても、サーバーはエラーを出しません。切ったはずの機能が有効のままなら、上の表と綴りを見比べてください。
:::

## シナリオを作る人へ

同じ項目が、シナリオのミッションヘッダーの **Skirmisher AI** の欄にあります。シナリオごとに機能を切るときに使います。[上で説明した場合](#機能を切る)を除いて、サーバーの `config.json` に書いた値が優先されます。
