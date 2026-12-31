# Skirmisher AI

An AI behaviour mod for Arma Reforger. It makes AI soldiers move and fight with more caution: they stop strolling down roads when they expect contact, stop shouting before they have been spotted, and take cover before they open fire.

Arma Reforger の AI の動きを変える Mod です。接敵が予想されるときに道路を歩かない、見つかる前に叫ばない、撃つ前に隠れる、といった用心深い動きをさせます。

> **Status: test version.** The mod is on the [Workshop](https://reforger.armaplatform.com/workshop/6B2E8D41A7C35F90) as an unlisted test version, so it does not appear in searches. Distances and timings may still change.
>
> **状態: テスト版。** [Workshop](https://reforger.armaplatform.com/workshop/6B2E8D41A7C35F90) で、検索に出ないテスト版として公開しています。距離や時間は、これから変わることがあります。

**[Guide](https://gjzkcal.github.io/reforger-skirmisher-ai/)** | **[説明のページ (日本語)](https://gjzkcal.github.io/reforger-skirmisher-ai/ja/)** | [Changelog](CHANGELOG.md) | [変更の履歴](CHANGELOG.ja.md)

## English

### What it changes

- **Vehicle crews stay in their vehicles.** Crews no longer bail out just because an enemy was spotted or the vehicle is smoking.
- **No shouting before contact.** Soldiers stay quiet until the enemy knows where they are.
- **No strolling down roads.** A squad that expects contact leaves the road and moves through places that offer concealment.
- **Take cover, then open fire.** A squad that spots an enemy moves into position first and fires together.
- **Hide and search when sniped.** When an unseen shooter takes down a squad member, the squad takes cover and looks for the shooter.

Later releases are planned to add role-based behaviour (fire and movement, machine gunners, anti-tank soldiers, medics), vehicle tactics, radio reports between squads, and mine awareness.

### Design principles

- **Drop-in for existing scenarios.** The mod adds no items and changes no loadouts or group compositions. It is meant to work on existing PvE servers without editing the scenario.
- **Waypoints are respected.** Scenario waypoints are never removed or reordered. The mod changes how a squad gets there, not where it goes.
- **AI uses only what it knows.** Decisions are based on what a squad has seen, heard, or been told. The mod does not read enemy positions from the game state.
- **Accuracy is unchanged.** The mod does not tune overall aim or reaction time. There are two exceptions, both for vehicle gunners. When they shoot at certain modded vehicles, the mod keeps the aim from straying further than it would against a base game vehicle. While their own vehicle is moving or turning quickly, they wait until the gun points near the target before they fire. Vehicle gunners may also pick a better spot to aim at on an armored vehicle, but they do not hit that spot more precisely. AI will still be harder to fight, because it behaves more carefully.
- **Features can be switched off.** Each group of features can be disabled from the server config (`missionHeader`).

### Server configuration

Every feature is on by default and can be switched off in the server's `config.json`. See [Install and configure](https://gjzkcal.github.io/reforger-skirmisher-ai/setup/).

### Compatibility

- Intended to be the only AI behaviour mod on a server. Running it together with other AI overhaul mods is not supported.
- Intended to coexist with content mods (weapons, factions, vehicles) and with ACE.

### License

[Arma Public License Share Alike (APL-SA)](https://www.bohemia.net/community/licenses/arma-public-license-share-alike). See [LICENSE](LICENSE).

## 日本語

### 変わること

- **車両の乗組員が、車両に留まる。** 敵を見つけただけ、煙が出ただけでは、降りなくなります。
- **接敵の前に、叫ばない。** 敵に位置を知られるまで、声を出しません。
- **道路を無警戒で歩かない。** 接敵が予想される分隊は、道路を離れ、身を隠せる場所を通ります。
- **隠れてから、撃つ。** 敵を見つけた分隊は、先に位置に着き、そろって撃ち始めます。
- **狙撃されたら、隠れて探す。** 見えない相手に味方が倒されたら、分隊は隠れて、相手を探します。

その後の版では、役割ごとの動き (射撃と運動、機関銃手、対戦車兵、衛生兵)、車両の戦い方、分隊の間の無線での報告、地雷への対応を足す予定です。

### 設計の方針

- **既存のシナリオに、そのまま後付けできる。** アイテムを足さず、持ち物や編成も変えません。シナリオを編集せずに、既存の PvE サーバーで働くことを目指します。
- **ウェイポイントを尊重する。** シナリオのウェイポイントは、消さず、順も変えません。変えるのは、そこへの向かい方だけです。
- **AI は、知っている情報だけを使う。** 判断には、分隊が見たもの、聞いたもの、伝えられたものだけを使います。敵の位置を、ゲームの内部の情報から読むことはしません。
- **射撃の精度は変えない。** 全体の精度や、反応の速さは調整しません。例外は、車両の砲手の2つだけです。Mod の一部の車両を撃つときに、狙いがゲーム本体の車両より大きくずれるのを抑えます。また、自分の車両が速く動いたり向きを変えたりしている間は、砲が目標の近くを向くまで撃つのを待ちます。車両の砲手は、装甲車両の狙う場所も選びますが、狙った場所に当てる精度は変わりません。それでも、用心深く動くぶん、AI は手強くなります。
- **機能を切れる。** 機能のまとまりごとに、サーバーの設定 (`missionHeader`) で無効にできます。

### サーバーの設定

機能は、初めはすべて有効です。サーバーの `config.json` で、まとまりごとに切れます。書き方は、[入れ方と設定](https://gjzkcal.github.io/reforger-skirmisher-ai/ja/setup/)にあります。

### 他の Mod との関係

- サーバーに入れる AI の Mod は、これ1つだけにする前提です。他の AI 改修の Mod との併用には、対応しません。
- 武器、陣営、車両を足す Mod や、ACE とは、一緒に使えることを目指します。

### ライセンス

[Arma Public License Share Alike (APL-SA)](https://www.bohemia.net/community/licenses/arma-public-license-share-alike)。[LICENSE](LICENSE) を参照してください。
