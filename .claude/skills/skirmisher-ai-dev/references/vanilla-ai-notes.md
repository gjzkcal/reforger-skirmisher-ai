# ゲーム本体の AI の仕組みの要点

ゲーム本体 (1.9 系) のスクリプトを読んで、分かったこと。書き換える前に、必ず実物を開いて、今の版でも同じかを確かめる。

印の意味。

- [実測]: ゲームを動かして確かめた
- [確認]: ソースの該当する行を読んで確かめた
- [未確認]: ソースを読んだ別の調査の報告で、該当する行をまだ開いていない

[実測] と [確認] は、どれも 2026-11-29 に、ゲーム本体の Steam の buildid 26639613 (1.9 系) で確かめた。日付の違うものは、その項目に書く。ゲームが更新されたら、書き換える前に、確かめ直す。

## 全体の作り

- AI の判断は、分隊 (`SCR_AIGroupUtilityComponent`) と、兵士 (`SCR_AIUtilityComponent`) の2層。それぞれが、候補の行動の中から、優先度が最大のものを選ぶ [未確認]
- 行動の優先度の定数は、`scripts/Game/AI/Behavior/SCR_AIAction.c` にある [確認]
- 分隊の行動は、メッセージで兵士に伝わる。送り先を、兵士ごとに選べる [未確認]
- 姿勢、移動の速さ、武器の構え、戦闘のモードは、AI の設定の仕組み (`scripts/Game/AI/Settings/`) で、分隊や兵士に指定できる。Behavior Tree を書き換えずに済む [未確認]

## 脅威と知覚

- 兵士ごとに、4段階の脅威の状態がある。`EAIThreatState` の SAFE、VIGILANT、ALERTED、THREATENED。閾値は 0.05、0.33、0.66 (`SCR_AIThreatSystem.c`) [確認]
- 分隊としての段階は、ない。この Mod の警戒の段階は、Mod の側で持つ [未確認]
- 銃声が聞こえる距離は、500 m。サプレッサー付きは 100 m。至近弾の判定は、半径 13 m。どれも `SCR_AIDangerReaction_WeaponFired.c` の定数 [確認]

## 声

- 声は、`SCR_AICommsHandler` を通る。声を出す側と、Behavior Tree のノード (`SCR_AITalk`) が、出す前に `CanBypass()` を見る [確認]
- `SetMuted()` は、依頼を失敗させる。Behavior Tree のノードが失敗する恐れがある [未確認]
- 被弾と死亡の声は、別の経路 (`SCR_CommunicationSoundComponent`) [未確認]

## 移動と経路

- 兵士の経路探索には、場所の種類ごとのコストを渡せる。`AIPathfindingComponent.SetAreaCosts(ResourceName)` に、`NavmeshAreaCostConfig` の設定を渡す [実測]
- 場所の種類は、NullArea、Fence、Avoid、Roof、Water、Asphalt、OffRoad、DirtRoad、Ladder、Door、Walkable。草むらや林の種類は、ない。道路でない場所は、すべて OffRoad [確認]
- 既定では、分隊は道路に沿って歩く。舗装路と未舗装路のコストを上げると、道路を避ける [実測]
- 設定は、兵士の一人ひとり (兵士のエンティティの `AIPathfindingComponent`) に渡す。分隊のエンティティに渡しても、効かない [実測]
- 移動の途中で設定を渡しても、今の道筋は変わらない。次に道筋を計算するときから効くと見られる [実測]
- 分隊のウェイポイントの先頭に、移動先を割り込ませられる (`AddWaypointAt(wp, 0)`)。割り込ませた移動先に着いた後、分隊は元のウェイポイントに戻る [実測]
- 遮蔽物の検索は、`ChimeraCoverManagerComponent.GetBestCover`。同期で、経路探索を含むので重い [未確認]
- 「道路の上か」は、`RoadNetworkManager.GetClosestRoad` で調べられる [実測]

## 車両

- 分隊が移動を計画するとき、「動けない車両」の乗員を全員降ろす (`SCR_AILeaveStaticVehicles`)。「動ける」の条件は、移動系の損傷が 1 未満で、かつ燃えていないこと (`SCR_AIGroupVehicle.CanMove`) [確認]
- 「燃えている」の基準は、既定で `SMOKING_LIGHT` (軽い煙)。判定に使われるのは、車体 (Hull) のヒットゾーンだけ [確認]
- 車体は、弾 (Kinetic) の倍率が 0.01。小銃弾を車体に当てても、ほぼダメージにならない。火の強さを上げるのは、焼夷の種類のダメージだけ [確認]
- 危険な敵のまとまりを、200 m 以内 (こちらを狙う敵がいれば 550 m 以内) で認識すると、車両の戦闘の行動 (`SCR_AIVehicleCombatActivity`) が選ばれる。武装のない車両は、乗組員も降りる [確認]
- 車内で火のダメージを1回受けると、最優先で降りる (`SCR_AICombatComponent.Event_OnDamage`) [確認]

## 負荷

- カメラやプレイヤーから遠い AI は、LOD が最大になり、休止して動かない。ウェイポイントを与えても、動かない [実測]
- 同時に動く AI の上限は、既定で 128 [未確認]
