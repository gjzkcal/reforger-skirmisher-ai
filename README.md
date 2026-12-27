# Skirmisher AI

An AI behaviour mod for Arma Reforger. It makes AI soldiers move and fight with more caution: they stop strolling down roads when they expect contact, stop shouting before they have been spotted, and take cover before they open fire.

Arma Reforger の AI の動きを変える Mod です。接敵が予想されるときに道路を歩かない、見つかる前に叫ばない、撃つ前に隠れる、といった用心深い動きをさせます。

> **Status: work in progress.** Nothing is playable yet. This repository will fill up as features are built.
>
> **状態: 開発中。** まだ遊べるものはありません。機能ができるたびに、このリポジトリに足していきます。

## English

### Planned for the first release

- **Vehicle crews stay in their vehicles.** Drivers and gunners no longer bail out after light damage or when an enemy is merely spotted far away.
- **No shouting before contact.** Soldiers stay quiet until the enemy knows where they are.
- **No strolling down roads.** A squad that expects contact leaves the road and moves through places that offer concealment.
- **Take cover, then open fire.** A squad that spots an enemy moves into position first and fires together.
- **Hide and search when sniped.** When a squad member is hit by an unseen shooter, the squad takes cover and looks for the shooter.

Later releases are planned to add role-based behaviour (fire and movement, machine gunners, anti-tank soldiers, medics), vehicle tactics, radio reports between squads, and mine awareness.

### Design principles

- **Drop-in for existing scenarios.** The mod adds no items and changes no loadouts or group compositions. It is meant to work on existing PvE servers without editing the scenario.
- **Waypoints are respected.** Scenario waypoints are never removed or reordered. The mod changes how a squad gets there, not where it goes.
- **AI uses only what it knows.** Decisions are based on what a squad has seen, heard, or been told. The mod does not read enemy positions from the game state.
- **Accuracy is unchanged.** The mod does not tune overall aim or reaction time. AI will still be harder to fight, because it behaves more carefully.
- **Features can be switched off.** Each group of features can be disabled from the server config (`missionHeader`).

### Server configuration

Every feature is on by default. To switch one off, add it to `missionHeader` in the server's `config.json`, inside the `game` and `gameProperties` sections that are already there. Leave out the ones you want to keep. This example switches off `m_bSKM_Voice` only. If a scenario switches a feature off, write `1` to switch it back on. Features you do not list follow each scenario. A value that matches the scenario the server starts with, whether `0` or `1`, is treated as not listed.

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

| Setting | What it controls |
|---|---|
| `m_bSKM_Vehicle` | Vehicle crews stay in their vehicles |
| `m_bSKM_Voice` | Soldiers stay quiet before contact |
| `m_bSKM_Movement` | Squads avoid roads and move from cover to cover; soldiers who get stuck while moving on their own are led around the obstacle |
| `m_bSKM_Engagement` | Squads take cover before opening fire, and hide when sniped |

The server does not report misspelled names. To see the values in use, look for the line starting with `SKM,START` in the server log (`console.log`): `1` is on, `0` is off.

### Compatibility

- Intended to be the only AI behaviour mod on a server. Running it together with other AI overhaul mods is not supported.
- Intended to coexist with content mods (weapons, factions, vehicles) and with ACE.

### License

[Arma Public License Share Alike (APL-SA)](https://www.bohemia.net/community/licenses/arma-public-license-share-alike). See [LICENSE](LICENSE).

## 日本語

### 最初の版に入れる予定

- **車両の乗組員が、車両に留まる。** 運転手や銃手が、少し撃たれただけで降りたり、遠くに敵を見つけただけで降りたりしなくなります。
- **接敵の前に、叫ばない。** 敵に位置を知られるまで、声を出しません。
- **道路を無警戒で歩かない。** 接敵が予想される分隊は、道路を離れ、身を隠せる場所を通ります。
- **隠れてから、撃つ。** 敵を見つけた分隊は、先に位置に着き、そろって撃ち始めます。
- **狙撃されたら、隠れて探す。** 見えない相手に味方が撃たれたら、分隊は隠れて、相手を探します。

その後の版では、役割ごとの動き (射撃と運動、機関銃手、対戦車兵、衛生兵)、車両の戦い方、分隊の間の無線での報告、地雷への対応を足す予定です。

### 設計の方針

- **既存のシナリオに、そのまま後付けできる。** アイテムを足さず、持ち物や編成も変えません。シナリオを編集せずに、既存の PvE サーバーで働くことを目指します。
- **ウェイポイントを尊重する。** シナリオのウェイポイントは、消さず、順も変えません。変えるのは、そこへの向かい方だけです。
- **AI は、知っている情報だけを使う。** 判断には、分隊が見たもの、聞いたもの、伝えられたものだけを使います。敵の位置を、ゲームの内部の情報から読むことはしません。
- **射撃の精度は変えない。** 全体の精度や、反応の速さは調整しません。それでも、用心深く動くぶん、AI は手強くなります。
- **機能を切れる。** 機能のまとまりごとに、サーバーの設定 (`missionHeader`) で無効にできます。

### サーバーの設定

機能は、初めはすべて有効です。切りたい機能だけを、サーバーの `config.json` に今ある `game` の `gameProperties` の中の、`missionHeader` に書きます。書かなかった機能は、有効のままです。次の例は、`m_bSKM_Voice` だけを切ります。シナリオが機能を切っている場合は、`1` と書くと、有効に戻せます。書かなかった機能は、シナリオごとの設定に従います。書いた値が、サーバーが最初に開くシナリオの値と同じなら、`0` でも `1` でも、書かなかったものとして扱います。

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
| `m_bSKM_Vehicle` | 車両の乗組員が、車両に留まる |
| `m_bSKM_Voice` | 接敵の前に、叫ばない |
| `m_bSKM_Movement` | 道路を避け、身を隠せる場所の間を移動する。1人で移動していて障害物に突き当たり、止まった兵士を、回り込ませる |
| `m_bSKM_Engagement` | 隠れてから撃つ。狙撃されたら、隠れて探す |

項目の名前を間違えても、サーバーはエラーを出しません。使われている値は、サーバーのログ (`console.log`) の、`SKM,START` で始まる行で確かめられます。`1` が有効、`0` が無効です。

### 他の Mod との関係

- サーバーに入れる AI の Mod は、これ1つだけにする前提です。他の AI 改修の Mod との併用には、対応しません。
- 武器、陣営、車両を足す Mod や、ACE とは、一緒に使えることを目指します。

### ライセンス

[Arma Public License Share Alike (APL-SA)](https://www.bohemia.net/community/licenses/arma-public-license-share-alike)。[LICENSE](LICENSE) を参照してください。
