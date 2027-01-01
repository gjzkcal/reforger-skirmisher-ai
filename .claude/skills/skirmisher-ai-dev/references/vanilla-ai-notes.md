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
- 銃声は、兵士ごとの「危険の通知」として届く。分隊に伝えるのは、分隊長の兵士が聞いたときだけで、そのたびに、`SCR_AIGroupPerception.AddOrUpdateGunshot` が呼ばれる (撃ち合いが続く間は、1秒に何度も)。届くのは、敵の発砲だけ。分隊長が倒れているか、聞こえる範囲の外にいる間は、ほかの兵士が聞いていても、分隊には伝わらない [確認]。350 m 先の撃ち合いの銃声が、分隊に届いた (2026-12-02、専用サーバーで実測)
- 近くの銃声 (150 m) を聞いた分隊の兵士が、姿を見ていない相手に対して、攻撃の行動を選ぶことがあった (2026-12-02、専用サーバーで1回。実際に撃ったかは、確かめていない)
- 銃声で先に知った相手は、後で姿を見ても、「新しい敵」の通知 (`OnEnemyDetectedFiltered`) が出ない [確認]
- 分隊の知覚の更新は、約2秒おきで、軍事の陣営の分隊でだけ動く。分隊長の兵士がいない間は、動かない [確認]。銃声と至近弾が伝わる経路は、知覚の更新とは別で、軍事の陣営でない分隊にも伝わる。その場合、本体は、撃ったのが敵かどうかを見ないので、味方の射撃でも伝わる [確認。流して確かめてはいない]
- 兵士が攻撃の行動を選んでから、撃ち始めるまでの待ちは、新しく敵を狙うときだけで、脅威と距離で決まる。長くて2秒余り (`SCR_AIAttackBehavior.InitWaitTime`) [確認]
- 見えている敵を撃つ行動 (`SCR_AIAttackBehavior`) は、兵士が選ぶ目標が変わったときにだけ作られる (`SCR_AITargetReaction_SelectedTargetChanged.CreateAttackActionForTarget`)。目標は、`SCR_AICombatComponent.EvaluateWeaponAndTarget` が、エンジンの `AIWeaponTargetSelector.SelectWeaponAndTarget` で選ぶ。選ぶ条件の値は、`SetSelectionProperties` に渡す、最後に見てからの秒数の上限で、直接撃つのが 1.6秒、見えない相手を撃つのが 7秒、目標として持ち続けるのが 11秒 (近接では 4.5秒、20秒、20秒) [確認。2026-12-07。選ぶ処理そのものはエンジン側で、見ていない]。機関銃の銃手で、選んだ目標が外れた25回のうち12回は、外れる前の記録で、最後に見てから 7〜11秒たっていた。目標が外れている間は、敵を知っていても、撃たれたことへの反応の行動 (優先度は、きっかけから6秒は 69、その後は 4) か、制圧射撃を選んでいた (2026-12-07、専用サーバーで21回)
- 目標を選んだ後、攻撃の行動の中で、見えない目標を撃つか (制圧射撃の撃ち方) は、別に決まる (`SCR_AIUpdateTargetAttackData`)。最後に見てからの秒数の上限は、機関銃では 14秒、ほかの銃では 7秒 (近接では 20秒) に、脅威の値を掛けたもの (下限 2秒) で、さらに、知覚の見通し (`GetTraceFraction()`) が 0.5 より大きいときだけ撃つ [確認。2026-12-09]
- 敵が見えなくなると、本体の兵士は、遮蔽物から出る。敵のいそうな所を撃つ行動 (`SCR_AICombatMoveLogic_Suppressive`) は、見通しが悪いと、止まってから 1秒で次の場所へ動く。見えている敵を撃つ行動 (`SCR_AICombatMoveLogic_Attack`) で、同じ遮蔽物に留まるのは、基本 5秒、「脅かされている」間は 20秒。望む距離より近くにいれば動かないが、最後に見てから 15秒たつと、また動く [確認。2026-12-28、1.9.0.42]
- 敵を見つける距離は、場所で大きく変わる。平時の分隊どうしを近づかせると、開けた場所では 208〜225 m (4回)、林と建物の場所では 24〜132 m (11回) だった。15秒おきの両軍の距離の記録から求めた、概算 [実測。2026-12-28、`demo/`]
- 兵士の知覚の係数は、脅威の段階で変わる。平時 1.0、警戒と警報 2.5、「脅かされている」(THREATENED) 0.4 (`SCR_AICombatComponent.UpdatePerceptionFactor`)。見つけにくくなるのは、「脅かされている」(THREATENED。撃たれて抑え込まれた段階) の間だけで、警戒と警報では、平時より見つけやすくなる [確認。2026-12-07。係数が、見つけるまでの時間にどう効くかは、エンジン側で見ていない]
- `SCR_AITargetReaction_SelectedTargetChanged` は `[BaseContainerProps()]` を持つので、`modded class` にしない (enforce-script-pitfalls.md)。目標が変わった時点を知りたいときは、`SCR_AICombatComponent.EvaluateWeaponAndTarget` を書き換えて、元の処理の後に、出力の引数 `outSelectedTargetChanged` を見る [確認。2026-12-07。テストで使った]
- 留めた銃手が、敵を知っているのに目標を持たない間も、弾の当たる形状 (`EPhysicsLayerDefs.FireGeometry`) へのトレースでは、見通せる敵が1人以上いた (52回の191の記録のすべて)。知覚で見直せていない敵ほど、目と目を結ぶ線の近くに木 (`Tree`) が多かった。葉が知覚を妨げ、弾の当たる形状では見通せても見えない、と推測する。12回 (2026-12-09) では、見直せていない敵 (最後に見てから11秒より長い) は、本体の知覚の見通し (`BaseTarget.GetTraceFraction()`) が、どれも 0 と 1 の間 (遮られている) で、0 (視野の外) ではなかった。知覚の見通しは、弾の当たる形状のトレースとは別の何かに遮られている。それが葉かは、確かめていない [推測。2026-12-08。1.9.0.37。木の数は `QueryEntitiesBySphere` で拾った `Tree` の数で、茂みと草は数えていない]
- 銃座の銃手の頭の向き (`GetHeadAimingComponent().GetAimingDirectionWorld()`) は、11回のうち9回で、銃座が敵へ向いていても、敵の方角から 58〜84度ずれたままで、銃座の向きと結び付かなかった (残る2回は、25秒目から 12〜36度に下がった)。銃座の向きは `TurretComponent.GetAimingDirectionWorld()` で読む。知覚の視野がどちらを向くかは分からない [確認。2026-12-08。視野との関係は未確認]
- 知覚の目標 (`BaseTarget`) の `GetTraceFraction()` は、宣言の説明では、0 なら視野の外か知覚の届く距離の外、0 と 1 の間なら遮られている、1 なら見通せて見えている割合が 0 より大きい。`GetExposure()` は、狙える点ごとの見え方からの、見えている割合 [確認。2026-12-09。宣言の説明を読んだだけ]
- AI の声は、兵士ごとの `SCR_AICommsHandler` を通る。出す側が `CanBypass()` を見て、偽なら `SCR_AITalkRequest` を作り、`AddRequest` に渡す。実際に送る直前に通るのは `TransmitRequest` (protected)。声の種類は `ECommunicationType` [確認。2026-12-02]
- 「撃たれた」の声 (`REPORT_UNDER_FIRE`) は、兵士が、撃たれたことへの反応の行動 (`SCR_AIObserveThreatSystemBehavior`、`SCR_AIObserveUnknownFireBehavior`) を選んだときに、20% の確率でだけ出る。出す側は、依頼を作る前に、引数なしの `CanBypass()` を見る。これは、兵士の LOD が 0 でない、AI が有効でない、VoN のコンポーネントがない、従属の分隊の分隊長、のどれかで真になり、声は出ない。送る直前には、依頼を渡した `CanBypass(request)` も見る。こちらは、依頼のフラグに応じて、分隊に1人しかいない場合 (`transmitIfNoReceivers` が偽の依頼。「撃たれた」の声は偽) と、車両の乗客の場合 (`transmitIfPassenger` が偽の依頼。「撃たれた」の声は真なので、乗客でも出る) にも真になる。プレイヤーが近くにいない戦闘では、AI は、ほぼ声を出さない [確認。2026-12-02。流して確かめてはいない]
- 被弾と死亡の声は、別の経路 (`SCR_CommunicationSoundComponent` の `SoundEventHit`、`SoundEventDeath`) で、`SCR_AICommsHandler` を通らない [確認。2026-12-02]
- 分隊長の意識を失わせる (`CharacterControllerComponent.SetUnconscious(true)`) と、本体は、分隊長を別の兵士に替えた。5秒後には、`GetLeaderEntity()` が、別の兵士 (このときは、銃座の銃手) を返した。残った兵士は、命じられた移動を進めず、車両から 6 m のところに留まった [確認。2026-12-04、専用サーバーで1回]
- この Mod でない出し元 (`SendDismountMessage` を、別の名前で呼ぶ) に降ろされた銃手は、分隊の移動に、途中まで付いて行って、止まった。分隊が、60 m 先への移動を終えた後、分隊長から 20〜46 m のところに残った [確認。2026-12-04、専用サーバーで3回 (34 m、46 m、20 m)。2026-12-06 には、分隊長から 15 m 以内まで来た回もあった (7回のうち2回。そのうち1回は、5秒おきに見て、2〜13 m)。止まる場所は、回によって変わる]
- 車両の戦闘の処理 (`SCR_AIVehicleCombatActivity.OnAgentLifeStateChanged`) は、運転席 (`PILOT`) の兵士が倒れたときにだけ働く。乗組員の組が、倒れた運転手と銃手の2人なら、銃手を、新しい運転手の候補にする。分隊が3人以上なら、別の兵士に、銃座への乗車を伝え、銃手に、その兵士のところへの移動を伝える。銃手を運転席へ移す処理 (`GunnerRetreatLogic`) は、本体で無効になっている [確認。2026-12-05。流して確かめてはいない]
- AI だけの分隊を列挙する仕組みは、本体のスクリプトに見つからなかった。`SCR_GroupsManagerComponent` が持つのは、プレイヤーが入れる分隊だけ。`AIWorld.GetAIAgents` は、兵士を返す [確認。2026-12-02。エンジン側は見ていない]
- 分隊にウェイポイントが足されると、`SCR_AIGroup.OnWaypointAdded(AIWaypoint wp)` が呼ばれる (`GetOnWaypointAdded()` で購読もできる)。`AddWaypoint` 自体は `proto` で、書き換えられない。分隊のウェイポイントは `GetWaypoints(out array<AIWaypoint>)`、目的地は `wp.GetOrigin()` で取れる [確認。2026-12-02。`GetWaypoints` と `GetOrigin` は、専用サーバーで動かして確かめた]
- 専用サーバーでも、兵士の LOD を 0 にすれば、AI は声を出す。双方に撃たせずに、敵の分隊を歩いて近づかせると、見つけた側の分隊が、約15秒の間に、4回、声を送った (`SCR_AICommsHandler.TransmitRequest` を通った回数。2026-12-03、専用サーバーで1回) [実測]
- 兵士の `CanBypass()` は、LOD が 0 の、4人以上の分隊の分隊長では、偽を返した (2026-12-03、専用サーバーで1回) [実測]
- 武器の種類は `SCR_AICombatComponent.GetCurrentWeaponType(true)` (`EWeaponType`。引数の true で、銃身下のてき弾発射機と RPG のマズルを、その種類に読み替える)。USSR の射撃班で、小銃手は `WT_RIFLE`、機関銃手は `WT_MACHINEGUN` を返した [実測。2026-12-03、専用サーバーで1回]。サプレッサーの有無は `BaseWeaponComponent.GetCurrentMuzzle().IsMuzzleSuppressed()` [確認。2026-12-03。流して確かめていない]
- 兵士が遮蔽物に着いているかは `SCR_AIUtilityComponent.m_CombatMoveState.m_bInCover`。身を出して撃っている間も、真のまま。隠れているかは `IsHidingInValidCover()` (着いていて、身を出しておらず、遮蔽物の確保が有効) [確認。2026-12-03。流して確かめていない]
- 分隊が知っている敵は、`SCR_AIGroupPerception.m_aTargetClusters` の各まとまりの `m_aTargets` (`SCR_AITargetInfo`。位置は `m_vWorldPos`、状態は `m_eCategory`)。まとまりの `m_State.m_fDistMin` は、倒れた敵 (`DESTROYED`) と、無力化された敵 (`DISARMED`) までの距離も含む最小値で、`m_iCountAlive` は、見失った敵 (`LOST`) も数える [確認。2026-12-03]
- 回線が空くのを待っていた声 (`SCR_AICommsHandler` の `WAITING`) は、`CanBypass` を見直さずに、`TransmitRequest` に渡る。送信中 (`TRANSMITTING`) の兵士は、声の長さの分 (2秒) だけ、10 m 以内の、同じ陣営の兵士の回線を塞ぐ (`IsChannelFree`)。`TransmitRequest` が何も送らなくても、本体は、同じに「送信中」にする [確認。2026-12-03。流して確かめていない]
- 撃つ行動は、1つのクラスではない。見えている敵を撃つ `SCR_AIAttackBehavior`、敵のいそうな場所を撃つ制圧射撃の `SCR_AISuppressBehavior` (それを継ぐ `SCR_AISuppressGroupClusterBehavior`)、発煙弾を投げる `SCR_AIThrowGrenadeToBehavior` は、どれも `SCR_AIBehaviorBase` を直接継いでいて、互いに継いでいない。「撃っているか」を行動の型で読むときは、1つだけ見ると、ほかを落とす [確認。2026-12-02]
- 破片手りゅう弾は、`SCR_AIThrowGrenadeToBehavior` では投げない。見えている敵を撃つ `SCR_AIAttackBehavior` の中で、武器として選ばれる (`SCR_AICombatComponent.EvaluateWeaponAndTarget`。選んだ武器は `GetSelectedWeaponType()`)。`SCR_AIThrowGrenadeToBehavior` は、治療を隠す煙と、煙を張る命令だけが作り、Behavior Tree (`ThrowGrenadeTo.bt`) が選ぶ武器も、発煙弾 [確認。2026-12-26、1.9.0.42。スクリプトと Behavior Tree を読み、専用サーバーで流した]
- 兵士に、破片手りゅう弾を選ばせないのは、兵士の脅威の値が 0.6 を超えるときと、分隊のほかの兵士が、少し前に選んだとき (`SCR_AIGroupInfoComponent.IsGrenadeThrowAllowed`)。撃つ相手と武器を選ぶ `EvaluateWeaponAndTarget` は、このときだけ、除く種類の一覧 `s_aWeaponBlacklistFragGrenades` を、エンジン側の選ぶ処理に渡す。テストで、選べる武器を絞るときは、これを差し替えられる。制圧射撃の武器を選ぶ `EvaluateSuppressionWeapon` は、同じ一覧を、いつも渡す [確認。2026-12-26、1.9.0.42]
- 撃ち方が「撃つな」(`HOLD_FIRE`) の分隊でも、兵士は、攻撃の行動 (`SCR_AIAttackBehavior`) を選ぶ。選ぶだけで、撃たない (2026-12-02、専用サーバーで実測。双方を「撃つな」にして近づけると、攻撃の行動は選ばれたが、誰も倒れなかった)
- AI が発砲した瞬間を伝える仕組みは、スクリプトには、見つからなかった。至近弾は、兵士ごとに `SCR_AIThreatSystem.ThreatProjectileFlyby` が呼ばれる (敵の弾だけ)。近くへの着弾は、`ThreatBulletImpact` が呼ばれる (味方の弾でも)。どちらも、兵士ごとの制圧の値 (`GetSuppressionMeasure`) に入る。この値は、兵士が行動を選び直すたび (0.5〜2秒おき) に、まとめて減り、休止している兵士では減らない。外から数秒おきに読んで、撃たれたかどうかを見分けるのには、向かない (2026-12-02 に、2通りの読み方を試して、どちらも誤った)。1発で 0.1 上がり、1秒に 10% ずつ減る (0.1 が 0.01 を下回るまで、20秒以上かかる) [確認]。爆発でも上がる。本体は、味方の爆発を除くが、誰が起こしたか分からない爆発は、除かない [確認]
- 兵士の `EventHandlerManagerComponent` の出来事のうち、`OnProjectileShot` と `OnGrenadeThrown` は、専用サーバーの AI の兵士では、撃っても、投げても、届かなかった。`OnAmmoCountChanged` は、届いた (銃を撃った回と手りゅう弾を投げた回を続けて流して、合わせて53回)。発砲の瞬間を拾う手がかりになりうるが、装填など、撃つ以外でも届くかは、確かめていない [確認。2026-12-26、1.9.0.42]
- AI が、ほかの AI の声や無線を、情報として受け取る仕組みは、スクリプトには、見つからなかった [確認]
- `BaseTarget.IsEndangering()` は、こちらに気付いていない敵 (知覚の係数を 0 にした敵) が歩いてくるだけでも、真になる。「敵に気付かれた」の判断には使えない (2026-12-25、専用サーバーで実測)
- 立った兵士が、130 m 先を歩く敵の兵士を見分けるまでに、見え始めてから約3秒で `DETECTED`、さらに約4秒で `ENEMY` になった (`ETargetCategory`。2026-12-25、専用サーバーで実測)
- 撃ち方の指定は、2つに分かれている。命令は `m_eCombatModeExternal`、実際に使う値は `m_eCombatModeActual` で、`SCR_AIGroupUtilityComponent.EvaluateCombatMode()` が、前者から後者を決める。後者だけを変えれば、命令を書き換えずに、撃つのを待たせられる。待つのをやめるときは、`EvaluateCombatMode()` を呼ぶ [確認。2026-12-25]
- 分隊が知っている敵の一覧 (`SCR_AIGroupPerception`) は、兵士が見た敵を取り込むときに、車両の中の敵と航空機を除く (`UpdateTargetsFromMembers`)。銃声で取り込むときは、航空機だけを除く (`AddOrUpdateGunshot`) [確認]。ただし、その敵が乗った車両だけを見ている分隊でも、一覧が空にならなかった (専用サーバーで実測。車両そのものが入っていた)。だれも乗っていない車両は、入らない。兵士の知覚のどの区分 (`ETargetCategory`) にも現れなかった (20 m と 35 m 先の UAZ469 と M151A2 で実測)。歩兵だけを相手にする処理は、兵士の狙う相手の種類 (`PerceivableComponent.GetUnitType` と `IsInCompartment`) を見る [2026-12-25]
- 分隊が知っている敵の1つ (`SCR_AITargetInfo`) は、`UpdateFromBaseTarget` で更新されるとは限らない。見えている敵の銃声を、見た時刻より後に聞いていると、呼ばれない (`SCR_AIGroupPerception.AddOrUpdateTarget`) [確認。2026-12-25]
- 走って着いた直後の AI の兵士に、姿勢の変更 (`SetStanceChange`) を1回だけ指示しても、変わらず、立ったまま待ち続けることがある (2026-12-25、専用サーバーで実測。理由は分かっていない)。待たせる間は、姿勢が違えば、指示し直す
- プレイヤーが AI を率いるとき、プレイヤーは親の分隊 (master) に、AI は子の分隊 (slave) に入る。プレイヤーが倒れた通知は、AI の分隊には届かない (`SCR_AIGroup.SetSlave`、`GetSlave`) [確認。2026-12-25]
- 自分の手当て (`SCR_AIHealBehavior`、優先度 65) は、脅威を強く感じている間は、評価が 0 になり、始まらない。気絶まで30秒を切ると、脅威によらず、高い優先度になる (`CustomEvaluate`) [確認。2026-12-25]
- 撃ってよくなってから、撃つ行動の兵士が1発目を撃つまで、多くは 0.75〜2.5秒、長いときは 3〜5秒かかった (2026-12-25、専用サーバーで実測)
- プレイヤーの命令のうち、撃ち方も一緒に変えるのは、撃ち方の命令の3つと、制圧射撃の命令 (`waypointSuppress`) だけ。移動、防御、捜索、乗り降り、追従、砲撃の命令は、変えない (`m_bSetCombatMode`。2026-12-25、専用サーバーで設定を読み出して確かめた)
- 見えている敵を撃つ行動 (`SCR_AIAttackBehavior`) より先に、分隊の制圧射撃 (`SCR_AISuppressGroupClusterBehavior`) が選ばれることがある (2026-12-25、専用サーバーで実測)。撃ち始めを捉えるときは、両方を見る。制圧射撃は、分隊の実際の撃ち方が `HOLD_FIRE` になると、次の更新で失敗して終わる (`ShouldSuppressCluster`) [確認]。攻撃と制圧射撃は、撃つ間の移動を決めるクラスも別 (`SCR_AICombatMoveLogic_Attack`、`SCR_AICombatMoveLogic_Suppressive`)。どちらも、撃つ前に、別の遮蔽物へ動かすことがある [確認]
- 分隊の実際の撃ち方を「撃つな」に変えても、すでに選ばれている制圧射撃は、兵士が次に行動を選び直すまで (LOD 0 で 0.55秒おき) 続き、弾が出る [実測。5発]。見えている敵を撃つ行動は、撃つ直前にも撃ち方を見る (`SCR_AIUpdateTargetAttackData`) が、制圧射撃の側 (`SCR_AIUpdateTargetSuppressionData.ResolveFireTree`) は見ない (2026-12-25)
- 制圧射撃の的に、球 (`SCR_AISuppressionVolumeSphere`) を使うと、専用サーバーが `!BadFloat(val)` で止まることがある (2026-12-25 に1回)。縁を狙うときに、`GetYRange` が負の数の平方根を取る [確認]。箱 (`SCR_AISuppressionVolumeBox`) なら、この計算を通らない
- **ほかの行動から制圧射撃に戻るときに、「No suppression volume provided!」で、診断版が止まることがある。** 本体の不具合。`Soldier.bt` が、実行中の行動 (`GetExecutedAction()`) を更新する前に、`SuppressBehavior.bt` を始めることがある。最初のノード `SCR_AIGetSuppressBehaviorParameters` は、実行中の行動が制圧射撃でなくても成功を返すので、`SuppressionVolume` が空のまま進み、`SCR_AIGetSuppressionVolumeCenterPosition` が `NodeError` を出す (1.9.0.42、2026-12-27、専用サーバーで実測)
  - 起きたのは、直前の行動の木が、0.1秒ごとに終わって、始まり直すとき。本体では、向かってくる車両を避ける行動 (`SCR_AIMoveFromIncomingVehicleBehavior`) が当たる。この Mod の機能をすべて切っても起きた。直前の木が、その場で失敗するときや、制圧射撃の相手を替えるだけのときは、起きなかった
  - 止まるのは診断版だけ。配布版 (`ArmaReforgerServer.exe`) は、エラーの行を出して、先へ進んだ
  - 最初のノードで、実行中の行動が制圧射撃でなければ失敗を返すと、次の更新で正しく始め直した。テスト用の Mod と `demo/` だけに入れている。負荷の測定 (`bench/`) には入れていないので、そちらでは、まだ止まりうる
- 木のノードのクラスに足したメンバー変数は、木が始め直されると、引き継がれなかった (上のノードで実測、2026-12-27)。木をまたいで覚えることは、ノードの外に、兵士ごとに持つ
- 銃声だけで知った敵 (`DETECTED`) も、10秒で `LOST` になる。`LOST` を見ただけでは、姿を見てから見失った敵と、区別できない (`SCR_AIGroupPerception.MaintainTargets`) [確認。2026-12-25]
- 分隊の `OnAgentRemoved` は、抜けた兵士の `m_OnAgentLifeStateChanged` の登録を外さない。抜けた兵士が倒れたことも、元の分隊に届く。使うときは、兵士の今の分隊を見る [確認。2026-12-25]
- 本体のイベント `"OnProjectileShot"` は、専用サーバーの AI の兵士では、届かなかった (2026-12-25。弾倉の減り方と比べて確かめた)。プレイヤーの兵士で届くかは、確かめていない
- 兵士が死んだとき、分隊の `OnAgentLifeStateChanged` が、届かないことがある。分隊から外れたことを伝える `OnAgentRemoved` は届き、その時点では、兵士のエンティティを、まだ取れる。死んだことを伝える処理の中では、その兵士は、まだ分隊に残っている (2026-12-25、専用サーバーで実測)
- **死んだ兵士の行動に、後から触れない。** 死んだ兵士の AI は、エンティティごと消える。その後で、足しておいた行動 (`AIActionBase`) の `Fail()` や `Complete()` を呼ぶと、ゲームが落ちる。その場では落ちず、ゲームを閉じるときや、次の兵士を出すときに落ちることが多い。行動の参照は残っているので、`null` の確認では防げない。兵士 (`SCR_ChimeraAIAgent`) の参照が残っているかを見る (2026-12-25、専用サーバーで実測。触れないようにすると、落ちなくなった)

## 声

- 声の経路と、出ない条件 (`CanBypass()`) は、上の「脅威と知覚」の節の、2026-12-02 の項目にまとめてある。命令の声は、Behavior Tree のノード (`SCR_AITalk`) が、同じく `CanBypass()` を見てから出す [確認]
- `SetMuted()` は、依頼を失敗させる。Behavior Tree のノードが失敗する恐れがある [未確認]

## 移動と経路

- 兵士の経路探索には、場所の種類ごとのコストを渡せる。`AIPathfindingComponent.SetAreaCosts(ResourceName)` に、`NavmeshAreaCostConfig` の設定を渡す [実測]
- 場所の種類は、NullArea、Fence、Avoid、Roof、Water、Asphalt、OffRoad、DirtRoad、Ladder、Door、Walkable。草むらや林の種類は、ない。道路でない場所は、すべて OffRoad [確認]
- 既定では、分隊は道路に沿って歩く。舗装路と未舗装路のコストを上げると、道路を避ける [実測]
- 設定は、兵士の一人ひとり (兵士のエンティティの `AIPathfindingComponent`) に渡す。分隊のエンティティに渡しても、効かない [実測]
- 移動の途中で設定を渡しても、今の道筋は変わらない。次に道筋を計算するときから効く [実測]
- 移動の途中で、道筋を計算し直させるには、分隊の `EvaluateActivity` で、`restartActivity` に真を返す。`Group.bt` が、今の行動の Behavior Tree を中断し、最初からやり直す。本体が、隊員が加わったときに使う経路 (`m_bNewGroupMemberAdded`) と同じ。ウェイポイントは残る [実測 2026-12-22、1.9.0.37]
- 渡した設定は、空の `ResourceName` では外れない。`AreaCosts` を書かない設定を渡しても、本体の既定には戻らず、道路も道路の外も同じコストの、最短の道筋になる。戻すには、既定と同じ値を書いた設定を渡す。平時の分隊と、ほぼ同じ道筋になった [実測 2026-12-22]
- 本体の既定のコストは、`ArmaReforger.gproj` (ゲームの `addons/data` に、そのまま置かれている) の `NavmeshProjectConfig Soldiers` にある。Fence 25、Avoid 50、Roof 20、Water 50、OffRoad 3、DirtRoad 2.5、Ladder 20、Door 10。Asphalt は書かれていない (1 を渡すと、同じ道筋になった) [確認 2026-12-22]
- 本体の分隊も、道路だけを歩くわけではない。道路に沿うと遠回りになる所では、本体の分隊も、道路を外れて近道をする [実測 2026-12-22]
- 隊形で移動する分隊では、兵士の経路探索のコストが効くのは、分隊長の道筋だけに見える。まっすぐな道路で道路のコストを上げると、分隊長は脇へ出たが、ほかの兵士は、分隊長に対する隊形の位置を歩き、道路の上にいる兵士もいた [実測 2026-12-23、1.9.0.37]
- 付いて歩く行動 (`SCR_AIFollowActivity`) の間も、兵士は `SCR_AIMoveInFormationBehavior` で動く [実測 2026-12-23、1.9.0.37]
- 隊形は、`SCR_AIGroupSettingsComponent` に `SCR_AIGroupFormationSetting` を足すと変わる。効くのは、次に移動の行動が組み立てられたとき [実測 2026-12-22]
- 隊形で移動している兵士は、武器を下ろしている。`SetWeaponRaised(true)` を呼ぶと、構えたまま歩き、着くまでの時間は変わらなかった。隊形の移動の Behavior Tree (`KeepInFormation.bt`) は、構えを決めないので、前の値が残る。待機に入る木は、下ろす [実測 2026-12-22]
- 上の例外: 本体は、待機の間に、兵士に武器を構えさせることがある。隊形の移動は、構えを変えないので、その兵士は構えたまま歩く。平時の分隊を、出してから20秒ほど待たせて歩かせると、この Mod の移動の機能を切った6回のうち5回で、4人のうち1人が構えたままだった (2026-12-22、専用サーバー、1.9.0.37) [確認]
- 隊形の設定 (`SCR_AIGroupFormationSetting`) を足しても、外しても、その場では隊形は変わらない。設定を隊形に写すのは `SCR_AISetGroupFormation` だけで、使っているのは、展開した Behavior Tree の中では `ActivityMove.bt` だけ。付いて歩く行動 (`ActivityFollow.bt`) は、前の移動の隊形のまま動く [確認: コードと Behavior Tree を読んだ。2026-12-22、1.9.0.37]
- 移動の行動を組み立てると、本体は、車両の乗り降りも決め直す (`MovePlanning.bt`)。全員が降りていて、分隊の車両 (`m_VehicleMgr`) に乗り切れるなら、乗るよう命じる。降りて歩いている分隊の移動を `restartActivity` で組み立て直すと、車両に乗り直した [確認、実測 2026-12-23、1.9.0.37]
- 上の「乗り切れるか」の判定は `SCR_AIDecoTestCanGroupDriveVehicle`。Behavior Tree の外でも、継いだクラスを `new` で作り、`TestFunction` を呼べば使える。`GetVehiclesCount()` では代わりにならない。守る行動で使った銃座は、降りた後も登録から外れない [確認: コードを読んだ。判定の呼び出しは実測。2026-12-23、1.9.0.37]
- 守る行動の Behavior Tree (`Defend.bt`) も、武器の構えを決めない。`MoveIndividually.bt` は決める [確認 2026-12-23、1.9.0.37]
- 兵士の prefab では、`AIPathfindingComponent` は、`ChimeraAIControlComponent` の中に入っている。`SCR_BaseContainerTools.FindComponentSource` は、いちばん外側のコンポーネントしか探さないので、`GetComponentSourceChildren` で中を見る。実行中のエンティティの `FindComponent` では、直接見つかる [実測 2026-12-23]
- 分隊のウェイポイントの先頭に、移動先を割り込ませられる (`AddWaypointAt(wp, 0)`)。割り込ませた移動先に着いた後、分隊は元のウェイポイントに戻る [実測]
- 遮蔽物の検索は、`ChimeraCoverManagerComponent.GetBestCover`。同期で、1回に1か所を返す。続けて別の場所を得るには、見つけた場所を `SCR_AICoverLock` で占有してから、もう一度呼ぶ。返すのは、墓石や幹など、弾を止める物のそばで、敵から見えない場所とは限らない。茂みは返さない [実測 2026-12-23、1.9.0.37]
- 「道路の上か」は、`RoadNetworkManager.GetClosestRoad` で調べられる [実測]

- 分隊の移動の行動 (`SCR_AIMoveActivity`) が動いている間に、兵士に `SCR_AIMoveIndividuallyBehavior` を足すと (優先度 58。隊形の移動は 30)、その兵士だけが別の場所へ動く。全員に足して、隊形の移動が 90秒ほど止まっても、分隊の移動の行動は失敗せず、足した行動が終わると、目的地へ進んで完了した [実測 2026-12-24、1.9.0.37]
- 足す行動に、分隊の行動 (`groupActivity`) を渡しておくと、分隊の行動が終わるか外れたときに、本体が、その行動も取り消す [確認 2026-12-24、1.9.0.37]
- 目的地までの道筋は、隊形の先頭の兵士の `agent.GetMovementComponent().GetCurrentPath()` で取れる。分隊 (`AIGroup`) のものは、いつも空だった。`FindComponent(AIBaseMovementComponent)` は、兵士でも null を返す [実測 2026-12-24、1.9.0.37]。1 km 先の目的地でも、歩き始めて数秒後には、終わりまで入っていた [実測 2026-12-24、1.9.0.37]
- 行動の状態 (`GetActionState()`) では、終わったかを後から見分けられない。終わった後に、`OnActionDeselected` が `EVALUATED` に戻す。`OnActionCompleted` と `OnActionFailed` で、自分で印を付ける [実測 2026-12-24、1.9.0.37]
- 行動が終わってから次の行動を足すと、兵士が選び直すまでの間に、隊形の移動が選ばれ、5 m ほど動いた。次の行動は、低い優先度で先に足しておく [実測 2026-12-24、1.9.0.37]
- **個別の移動 (`SCR_AIMoveIndividuallyBehavior`) でだけ、道筋を二度と作れなくなる兵士が出る。** その兵士は、障害物があっても、目的地へまっすぐ進む。間に高い木の塀 (`WoodenRural_01`。0.7 m の高さの線に当たり、1.1 m の線は上を通った) があると、塀に沿って少し滑ってから、動かなくなる。行動は失敗せず、選ばれたまま残る。経路探索が塀を通る道筋を選んでいるのではない。navmesh は塀を正しく除いていて、ほかの兵士は、同じ所から、塀の端を回って着く [実測 2026-12-27、1.9.0.37 と 1.9.0.42]
  - 起きる場面: 動けない車両から、銃手を残して、ほかの乗員が先に降りた後の、銃手。Arland の既定の場所から北東へ向かわせると、10回のうち8回、塀に掛かった。この Mod の移動の機能か、車両の機能を切っても、道筋を作れない兵士は出た。ただし、移動の機能を切ると、歩く道が変わり、同じ向きの4回では、塀に掛からなかった
  - 条件: 前の先頭が抜けて、繰り上がりで班 (`AIGroupMovementComponent` の move handler) の先頭になった兵士とみられる。繰り上がった全員が壊れるわけではないので、厳密な条件は分かっていない [推測]
  - 壊れた兵士でも、隊形の移動 (`AITaskMoveInFormation`) では道筋を作れる。`AIPathfindingComponent.RayTrace` も正しく返る。直線で行ける所へは歩ける
  - 直らなかった手: 行動のやり直し (間を置いたものも)、`DeactivateAI` と `ActivateAI`、移動と経路の部品の `Deactivate` と `Activate`、瞬間移動、分隊への入れ直し、班の作り直し、先頭の付け替え、もう一度車両に座らせて降ろす
  - この Mod は、止まったことに気づいて、`RayTrace` で見通せる曲がり角を経由させる (`SKM_SquadDetour`)
- `AIBaseMovementComponent.GetCurrentPath` が返す点の数が 0 なのは、直線で行けるときの、普通の状態でもある。道筋を作れないことの判定には使えない [実測 2026-12-27、1.9.0.42]
- `AIPathfindingComponent.RayTrace` は、直線で行けるなら真。線の途中の区画が読み込まれていないか、端の点が navmesh の上にないと、行ける所でも偽になる。区画は、兵士から 45 m 先でも読み込まれていないことがある。`NavmeshWorldComponent.IsTileLoaded` で確かめ、`LoadTileIn` で頼む。約1,000本で 1〜2 ms だった [実測 2026-12-27、1.9.0.42]
- 行動の一覧に、同じ型の行動を足すと、先にあったほうは失敗して消える (`SetIsUniqueInActionQueue(false)` にした型を除く)。`SCR_AIMoveIndividuallyBehavior` を2つ続けて足すと、残るのは後のほう。それを継いだ型は、別の型として、両方残る [実測 2026-12-27、1.9.0.42]
- 速さの設定を `EMovementType.IDLE` にしても、個別の移動の兵士は止まらず、秒速 0.6 m ほどで歩く [実測 2026-12-27、1.9.0.42]
- 兵士が動かないときの見分け方: `GetMovementComponent().GetCurrentPath()` の空と、`GetMovementTypeWanted()` の `IDLE` は、手掛かりにならない。どちらも、普通に走っている兵士でも出る。位置を何秒かおきに記録し、別の回でも同じ点で止まるなら、そこにある物 (`QueryEntitiesBySphere`) を先に見る [実測 2026-12-24、1.9.0.37]
- プレイヤーの命令の一部は、ウェイポイントの優先度を `PRIORITY_LEVEL_PLAYER` (1000) にする (`m_bForceCommand`)。兵士の隊形の移動も、その優先度になり、撃つ行動より優先される [確認 2026-12-24、1.9.0.37]
- `MoveIndividually.bt` は、武器を構えさせ (`SCR_AISetWeaponRaised` の既定が真)、立って走る、に決めている。扉を開ける行動 (優先度 54) は、隊形の移動のためのもので、この行動 (58) の間は、選ばれない [確認 2026-12-25、1.9.0.37]
- プレイヤーの「停止」は、分隊のウェイポイントをすべて外すだけ (`SCR_StopMovementGroupCommand`) [確認 2026-12-24、1.9.0.37]

## 視界と、スクリプトの線

専用サーバーで、敵の兵士の知覚 (`PerceptionComponent.FindTargetPerceptionObject` の `GetTimeSinceSeen`) と、スクリプトの線 (`TraceMove`) を比べた結果 (2026-12-23、1.9.0.37)。

- AI の視界の設定は、`ChimeraSystemsConfig.conf` の `VisionTraceLayer` で、値は `0x8000` (`ViewGeometry`) だけ [確認]。しかし、スクリプトの線は、このレイヤーでは、茂みにも木の幹にも当たらない。茂みは `Foliage`、幹や墓石は `Projectile` などで当たる [実測]
- 茂みと太い幹は、AI の視界を遮る。消す前は、80回の記録で一度も見えず、消すと、80回とも見えた (ハシバミ、ヨシ、カバノキ、太い松の幹)。ニワトコは、見えることがあった。イラクサは、遮らなかった [実測]
- 草も、AI の視界を遮る。スクリプトの線には、当たらない。公式の更新履歴では、1.8.0.10 (2026-08-13) で、草とカモネットが AI の視界を遮るようになった。線の通る位置で、互いに見えたのは、しゃがむと 19か所のうち10、立つと 55か所のうち43だった [実測。見えない原因が草かは、推測]。草そのものをスクリプトで調べる手段は、見つからなかった
- 草に遮られるかは、線と地面のすき間と、地面の材質で、目安を付けられる。線が、草地 (`TraceParam.TraceMaterial` に `Grass` を含む。`LayerMask` を -1 にした、下向きの `WORLD` の線で取れる) の上を、0.9 m 未満で通るなら、遮られるとみる。目から 8 m までと、敵の手前 3 m は除く。本体の見え方と合ったのは、値を決めた 1037回で 88%、別の場所の 511回で 80%。草を見ないと、67% と 61%。茂みのない所でも、線が通るのに見えた割合は、立った者どうしで 90%、しゃがんだ者どうしで 60〜66%、伏せた兵士からは 30〜40% だった (2026-12-29、1.9.0.42、Arland の 30〜80 m) [実測]
- 線の1本が通るだけでは、AI どうしは見えないことが多い。茂みの多い場所で、見えたのは 13か所のうち6。頭と胸の高さで、体の幅だけ開いている位置では、25か所のうち19 [実測]
- 伏せさせた兵士は、体の幅 (左右 0.2 m) だけ隠れる物の陰では、のべ 8か所のうち4か所で見えた。陰から押し出されたか、伏せるのを断られて、しゃがんだままだった。左右 0.45 m まで隠れる陰では、のべ 7か所のどこでも見えなかった [実測]
- 物のすぐ陰では、`SetStanceChange` で伏せさせても、立つかしゃがんだままのことがある。何秒待っても、変わらなかった [実測]。断られるときは、`CharacterControllerComponent.CanChangeStance` が偽になる。同じ所で、しゃがませることはできた (2026-12-25) [実測]
- navmesh は、区画ごとに、要る所だけが読み込まれる。読み込まれていない所では、`GetClosestPositionOnNavmesh` が見つからずに終わる。`AIPathfindingComponent.GetNavmeshComponent()` の `IsTileLoaded(pos)` で確かめ、`LoadTileIn(pos)` で読み込みを頼める。1.7 km 離れた所でも、2.5秒後には使えた。兵士が立っているだけでは、周りの約 30 m 四方しか読み込まれず、その外の場所は、近くでも見つからない [実測]
- 敵の車両の車体は、乗っている敵の目の高さから引いた線を遮る。8 m 先の開けた8か所は、除かないと、6か所が「見えない」と出た。敵の近く (5 m まで) の線を飛ばすと、0か所になった [実測]
- `AIPathfindingComponent.GetClosestPositionOnNavmesh` が返す高さは、実際の床より 1.1 m 高いことがあった。本体の遮蔽物の検索 (`GetBestCover`) の位置も、0.5 m ほど高いことがあった。体の高さで線を調べる前に、`EPhysicsLayerDefs.Static | EPhysicsLayerDefs.Terrain` で下向きに線を引いて、床に合わせる [実測]
- 分隊が知っている敵の位置 (`SCR_AITargetInfo.m_vWorldPos`) は、足もとの高さだった (地面との差は 1 cm 未満) [実測。歩いて来る敵を見つけたとき、1回]
- 兵士を除いて線を調べるには、`ChimeraCharacter.TraceMoveWithoutCharacters(world, param)` を使う [実測]

自分のそばの茂みを測った結果 (2026-12-28、1.9.0.42。敵は 50 m 先に立つ)。

- 自分の目の前の茂みも、敵のそばの茂みと同じように遮る。すき間が 0.3〜15 m のどこでも、ほぼ見えなくなった。`GetTraceFraction()` は、遮られた所までの割合で、すき間が 6 m 以内なら、ほぼ 0.15 以下 [実測]
- 目が茂みの中にあると、`GetTraceFraction()` は 1 のまま、`GetExposure()` が 0 になる。見えてはいない [実測]
- スクリプトの1本の線は、知覚が遮られたとみる茂みでも、葉のすき間を抜けることがある。そばに茂みがあるかは、線ではなく、`QueryEntitiesBySphere` と囲む箱で調べる [実測]
- `BaseTarget.UpdateLastSeenPosition(pos, 知覚の時刻)` で、敵と分かっている相手を、見えている扱いにできる。0.5秒より間が空くと、見えない扱いに戻る。まだ敵と分かっていない相手 (`UNKNOWN`) では、最後に見た時刻が変わるだけで、敵にはならない [実測]
- 本体が、見えない敵を撃つのは、`GetTraceFraction()` が 0.5 を超えるときだけ (`SCR_AIUpdateTargetAttackData.ResolveFireTree`)。同じ値が、目標選び (`SetSelectionProperties`) にも渡される [確認]。ただし、手前で遮られたまま (0.01 ほど) でも、脅威が高い間、目標は8秒以上外れず、撃つ行動も続いた。敵は1人 (2026-12-29、6回) [実測]
- 離れた茂みの向こうが見えるかは、目から、敵の頭と、足元から 0.7 の高さへの2本の線で、知覚とほぼ合う。28か所を2回ずつ比べ、2本とも通った46回は42回が完全に、4回が途切れながら見え、遮られた10回は8回が見えなかった。茂みを囲む箱で判定すると、上や端から見える敵まで見えないことになる (2026-12-29) [実測]
- 切り株、倒木、折れた枝も、茂みと同じ `Tree` クラスで、`BaseTree` にキャストできる。高さは 0.4〜4.4 m で、高さでは茂みと分けられない。`TreeClass.Cast(entity.GetPrefabData()).SoundType` が、`ETreeSoundTypes.Stump` になる。畑の作物と海藻は `None`、枯れた高い木は `Withered` (Arland の87種類を並べた。2026-12-29) [実測]
- 霧を `SetFogAmountOverride` と `SetFogHeightDensityOverride` で 1 にしても、50 m 先の敵の `GetTraceFraction()` と `GetExposure()` は変わらない (2026-12-29。画面で霧を見てはいない) [実測]
- 隠れた敵の `BaseTarget.GetDistance()` と `GetTraceFraction()` は、最後に見た場所ではなく、今の場所の値になる。50 m 先で見失った敵を、30 m 後ろへ動かすと、`GetDistance()` は 30、`GetTraceFraction()` は 0 になり、`GetLastSeenPosition()` は変わらなかった (2026-12-29) [実測]
- `PerceptionComponent.GetFriendlyInLineOfFire()` は、銃や目標の向きではなく、兵士が今見ている向きで決まるとみられる (中身はエンジンの側なので、測った値からの推定)。6 m 先の味方に、銃が 1度以内で向いていても、頭の向き (`GetHeadAimingComponent().GetAimingDirectionWorld()`) が 4〜15度それていると、`null` を返した。撃ってよいかを、これだけで決めると、横を見ている間に許し、向き直って撃つ (1.9.0.42、2026-12-29、専用サーバーで15回)
- 茂みを `SetOrigin` で動かすと、線は、動いた先の茂みに当たらない。線で調べるなら、出し直す (2026-12-29) [実測]
- 煙は、AI の視界を遮る。当たり判定はなく、どのレイヤーの線にも当たらない。専用サーバーにも `ParticleEffectEntity` があり、`QueryEntitiesByAABB` に `EQueryEntitiesFlags.DYNAMIC` を付けると見つかる。`GetVObject().GetResourceName()` が粒子の名前、`GetWorldBounds` がおよその広がり (AN-M8 で 32 × 25 × 26 m) [実測]

## 車両

専用サーバーで確かめた、本体のままの動き (1.9.0.37、2026-11-30 と 2026-12-01)。回数が少ないので、傾向として読む。

- 武装のない UAZ に乗った4人の分隊は、敵を認識すると、撃たれていなくても、次の記録 (5秒後) までに全員が降りた。敵に撃たせない設定で、1回。その間、車両は、燃えておらず、動ける状態だった (損傷の量は、記録していない)。敵に撃たせた場合も、認識から15秒以内に全員が降りた (2回)
- 機関銃付きの UAZ では、乗った3人のうち、2人が残り、1人が降りた (3回)。残ったのが運転手と銃手であることは、コードの読みによる。席は、記録していない
- 武装のない UAZ では、本体が「乗組員」と数えた兵士は、1人だった (この Mod のログの `HOLD,crew=1`)。乗組員だけを留めたときに車内に残ったのは、運転席の兵士だった。ほかの3人は、「運ばれている歩兵」として降りた
- 車体が軽い煙 (`SMOKING_LIGHT`) の状態で、分隊に移動を命じると、全員が降りて、車両は動かなかった (1回)

コードの読みで分かっていること。

- 分隊が移動を計画するとき、「動けない車両」の乗員を全員降ろす (`SCR_AILeaveStaticVehicles`)。「動ける」の条件は、移動系の損傷が 1 未満で、かつ燃えていないこと (`SCR_AIGroupVehicle.CanMove`) [確認]
- 「燃えている」の基準は、既定で `SMOKING_LIGHT` (軽い煙)。判定に使われるのは、車体 (Hull) のヒットゾーンだけ [確認]
- 車体は、弾 (Kinetic) の倍率が 0.01。小銃弾を車体に当てても、ほぼダメージにならない。火の強さを上げるのは、焼夷の種類のダメージだけ [確認]
- 危険な敵のまとまりを、200 m 以内 (こちらを狙う敵がいれば 550 m 以内) で認識すると、車両の戦闘の行動 (`SCR_AIVehicleCombatActivity`) が選ばれる。武装のない車両は、乗組員も降りる [確認]
- 車両の戦闘の行動が選ばれたとき、武装のある車両の運転手が、負傷 (出血) しているか、意識がないと、運ばれている歩兵の1人を運転席に呼ぶ。武装のない車両では、乗組員を全員降ろすので、この動きはない (`SCR_AIVehicleCombatActivity.VehicleUsageLogic`) [確認]
- AI の兵士の「負傷」の状態 (`EUnitState.WOUNDED`) は、出血しているかどうかで決まる (`SCR_AIInfoComponent.EvaluateWoundedState`) [確認]
- 車内で火のダメージを1回受けると、最優先で降りる (`SCR_AICombatComponent.Event_OnDamage`) [確認]
- 「動けない車両から降ろす」処理 (`SCR_AILeaveStaticVehicles`) は、その車両の移動の組にいる全員 (運転手、銃手、歩兵) に、`SCR_AIMessageHandling.SendDismountMessage` で降車を伝え、伝えた全員が車両から出るまで待つ。待つ相手には、依頼が届いたかを見ずに、全員を入れる (`SendingMessages_State` が、`m_aInformedAgents` に足す)。出し元の名前 (`NODE_NAME`) が、引数で渡る。このメソッドを呼ぶのは、この処理と、車両の戦闘の処理 (`SCR_AIVehicleCombatActivity`) の2つ [確認。2026-12-03]
- 銃手を見分けるには、兵士の `m_InfoComponent.HasUnitState(EUnitState.IN_TURRET)` を読む。`SCR_AIGroupVehicle.HasWeapon()` は、銃座の席があるかだけを返す。損傷も、弾も、人が乗っているかも、見ない。銃座の武装が使えるかを返す仕組みは、本体のスクリプトに見つからなかった [確認。2026-12-03]
- 「運転手のいない車両に、運転手を送る」処理 (`SCR_AIOccupyDriversInUsedVehicles`) は、車両が動けるかを見ない。同じ車両の移動の組にいる兵士から先に選ぶ。エンジンを壊した、機関銃付きの UAZ で、銃手だけを車内に残したところ、10秒以内に、銃手が運転席に移り、次の「動けない車両から降ろす」判定で、降ろされた [実測。2026-12-03、専用サーバーで1回]
- 銃手が1人、動けない車両に残っていても、降りた兵士の移動は、止まらなかった。60 m 先の移動のウェイポイントに、30秒ほどで着いた [実測。2026-12-03、専用サーバーで3回]
- 分隊が、目的地に着いて、移動を終えた後に、車両から降りた兵士は、分隊のところへ来ない。40秒の間、車両から 2 m にいた [実測。2026-12-03、専用サーバーで1回]。兵士に、`SCR_AIMessageHandling.SendMoveMessage` で、分隊長への移動を伝えると、走って向かった [実測。同じ日、2回]
- 車内の兵士に、移動の依頼を送ると、本体は、「降りて、用が済んだら、同じ席に戻る」に組み替える (`SCR_AIUtilityComponent.WrapBehaviorOutsideOfVehicle`) [確認。2026-12-03。流して確かめてはいない]
- 動けない車両の銃座に、分隊長が1人で残っていても、降りた兵士は、60 m 先の移動のウェイポイントまで進み、ウェイポイントは完了した。本体は、4人の分隊を機関銃付きの UAZ に乗せるとき、分隊長を、銃座には座らせなかった (41回の記録)。テストでは、`AIGroup.SetNewLeader` で、銃手を分隊長に指名した [実測。2026-12-03、専用サーバーで2回]
- 兵士あての移動の依頼 (`SCR_AIMessageHandling.SendMoveMessage`) は、兵士が1人で移動する行動 (`SCR_AIMoveIndividuallyBehavior`) になる。依頼の「車両を使ってよい」の値を読むのは、分隊あての依頼だけ (`SCR_AIGoalReaction_Move`) [確認。2026-12-03]
- 車体のヒットゾーンの火の段階は、スクリプトで、後から変えられる。留めている銃手の車両を、着火しかけ (`SMOKING_IGNITING`) にすると、この Mod が、次の更新 (2秒以内) で降車を伝え、銃手は降りた [実測。2026-12-03、1回]
- 銃座の兵士は、狙う相手を選んでいない、運転席に誰もいない、車両が装甲兵員輸送車でない、敵か脅威の位置が、銃の向けられる範囲から 3度を超えてはみ出す、がそろうと、1.2秒後に、降りて同じ銃座に戻る行動を積む (`SCR_AICombatComponent.EvaluateDismountTurret`)。分隊からの依頼 (`SCR_AIMessageHandling`) は通らない。見る位置は、まだ敵と決まっていない、いちばん近い相手の、最後に見つけた位置、なければ、いちばん近い敵の、最後に見た位置、どちらもなければ、脅威の方角 (`m_SectorThreatFilter`。危険が小さければ降ろさない)。降りる行動を積むのは `TryAddDismountTurretActions` で、本体のスクリプトでの呼び出し元は、ここだけ。はみ出しの角度は、`TurretComponent.GetAimingAngleExcess(pos).Length()` で読める [確認。2026-12-06]。動けない機関銃付きの UAZ に、銃手1人を残して、敵の分隊を歩いて来させると、左前 30度の敵には、20回とも、生きている間、銃座を出なかった (5回は、銃座で倒された。銃座から撃っていた記録は、5秒おきの18回のうち、ほとんどの回で 2〜13回、35秒目に倒された1回は 0回)。左後ろ 150度の敵 (はみ出し 99度ほど) には、20回のうち17回、生きたまま銃座を出た。分隊が敵に気づいた記録から、銃座の外にいた記録までは、0〜15秒。銃座へ戻ったのは2回 [実測。2026-12-06、専用サーバーで、Mod 有効。記録は5秒おき]
- 分隊が、相手を敵と確定したとき (`SCR_AIGroupPerception.AddOrUpdateTarget` で、以前の分類が `IDENTIFIED`)、本体は地図に印を付ける (`SCR_AIEnemyMarkingSystem.MarkTarget`)。相手の陣営 (`SCR_AITargetInfo.m_Faction`) が null だと、`GetIdentitySymbol(notnull Faction)` で例外になる。陣営は、相手の記録を作ったときに、相手の `FactionAffiliationComponent` から読み、後からは読み直さない。陣営が決まっていなければ null のまま [確認。2026-12-06]
- 車両の陣営 (`SCR_VehicleFactionAffiliationComponent`) は、作られたときに消え、乗った兵士の陣営になり、乗員がいなくなると、また消える。乗る前に、スクリプトで陣営を付けても、乗員がいなくなれば消える [確認。2026-12-06]
- 動けない機関銃付きの UAZ に、銃手1人を留めて、銃が向かない側から敵の分隊を歩いて来させたところ、地図の印の処理の例外が出た (Mod 有効の5回のうち1回)。銃手が、降りて、銃座に戻った後だった。車両が空の間に、敵の分隊が車両を知り、陣営が null の記録が残って、銃手が乗り直した後に、敵と確定されたと見ている [実測。2026-12-06。筋道は推測]。診断版の専用サーバーは、例外のたびにダイアログで止まり、「無視」を押しても、知覚の更新のたびに出直す。製品版での扱い (記録して先へ進むか) は、確かめていない
- 機関銃付きの UAZ (`UAZ469_PKM`) は、3席。4人の分隊に、乗車のウェイポイントを渡すと、3人が乗り、ウェイポイントは、完了しないまま残る。その後ろに足したウェイポイントは、始まらない [実測。2026-12-03]
- 武器と目標の選び直し (`SCR_AICombatComponent.EvaluateWeaponAndTarget`) は、0.5秒おき。`m_fNextWeaponTargetEvaluation_ms` を先に延ばすと、本体は「変化なし」で戻り、目標も、武器も、撃つ行動も残る [確認。実測。2026-12-30、1.9.0.42]
- 選び直しで、残弾 0 の砲は、換えの弾倉が持ち物にないと、撃てない武器とされる。ほかに撃てる武器がなければ、砲手は目標を捨て、`SCR_AIRetreatFromTargetBehavior` に替わる。Mod の自動装填の戦車は、装填中がこの形になり、1発ごとに目標を捨てる。弾倉は、装填のたびに新しい実体に替わる [確認。実測。2026-12-30]
- Mod の自動装填の戦車は、装填の間、砲を、車体に対して決まった角度へ動かし、弾が入ってから、毎秒9度ほどで狙いに戻す。撃つ行動は、砲が狙いから10度ずれていても撃つ。本体の砲手は、目標を選び直してから2秒ほど後に撃つので、ずれない。車体が傾いた場所でだけ大きく外れるので、砲の動きは、場所を変えて比べる [確認。実測。2026-12-30]
- 狙いのずれ (`SCR_AIGetAimErrorOffset`) の幅は、狙う点の大きさ (`AimPoint.GetDimension()`) の2倍に、腕前などの係数を掛けたもの。撃ってよいとみる角度も、同じ `GetTargetAngularBounds` の値から決まる。本体の車両の点は、どれも 0.5 以下だが、Mod の戦車には 3 のものがあり、150 m 先で、本体が決めたずれが中央値 3.2 m、最大 18.2 m になった [確認。実測。2026-12-30、1.9.0.42]
- 車両を狙う点は、同じ種類 (`EAimPointType`) の点が複数あれば、くじで選ばれる。装甲の厚さも、相手の向きも見ない [確認]。`WEAK` の点は、良い場所とは限らない。Mod の装甲車に、車両の原点 (地面の高さ) にあるものがあり、`NORMAL` の点より部品に当たらなかった [実測。2026-12-30]
- 狙いのずれの標準偏差は、腕前ごとの値 (NOOB 4、ROOKIE 2、REGULAR 1、VETERAN 0.5、EXPERT 0.25、CYLON 0) に、点の大きさの2倍と、距離、武器、明るさの係数を掛けたもの (`GetRandomFactor`) [確認]。150 m 先の戦車を腕前50 で撃たせると、横 1.2 m・縦 1.0 m で、計算とほぼ合った [実測。2026-12-30]
- 弾の貫通力は、弾の prefab の `PenetrationDepth` と `PenetratorType` (0 が徹甲弾、1 が成形炸薬弾) から読める。成形炸薬弾では、`ProjectileEffects` などから参照される別の prefab にある。装甲の厚さは、線の `SurfaceProps.GetBallisticInfo()` から読める [確認。2026-12-30]
- 線で装甲を足し合わせるときは、次に気を付ける [実測。2026-12-30、1.9.0.42]
  - 中身の詰まった塊の中から引いた線は、進まずに (`TraceMove` が 0 を返す)、同じ塊の同じ `ColliderIndex` に当たる。面のすぐ先から引き直すたびに足すと、BTR-70 の機関部の装甲 10 mm を、9回数えた。塊の中に別の塊がある車両 (Mod の戦車) では、内側を抜けた後に、また外側に当たる
  - 部品の表面にちょうど終点を置いた線は、当たらないことがある (1062本のうち578本)。0.1 m 延ばすと、すべて当たった
  - 出したばかりの BTR-70 は、初めのフレームだけ、装甲の合計が違った。次のフレームからは変わらない。LAV-25 と BRDM-2 は、初めから変わらなかった
- 車両を別の物の子にしても、車両の `CoordToParent` と `CoordToLocal` は、親からではなく、ワールドの位置を扱う。場所を変えずに `AddChild` するには、`EAddChildFlags.AUTO_TRANSFORM | EAddChildFlags.RECALC_LOCAL_TRANSFORM` を渡す。前者だけだと、車両が遠くへ移った [実測。2026-12-30、1.9.0.42]
- 壊れた機関部 (`EDamageState.DESTROYED`) を撃っても、車体は傷つかない。車両は `UNDAMAGED` のまま [実測。2026-12-30]
- `BaseMagazineComponent.GetAmmoType(index)` は、弾を減らしても、同じ番号に同じ弾を返した。次に出る弾を読めるとは限らない [実測。2026-12-30。撃っている間は、確かめていない]
- 弾の prefab が継いだ効果は、消さずに、`Enabled 0` で切られていることがある。貫通力を読むときは、これを見る [確認。2026-12-30]
- 弾は、遠くで遅くなる。25 mm 徹甲弾 (M791) は、1.7 km 先で初めの8割、14.5 mm 徹甲弾 (57BZ561S) は、700 m 先で7割 [実測。2026-12-30]。25 mm 徹甲弾を遅く撃って、LAV-25 の機関部に届くかを20発ずつ見ると、初めの速さで15発、7割で16発、5割5分で5発 [実測。同じ日]
- BTR-70 の砲手に、120 m 先の LAV-25 (乗員あり) を敵として見せると、目標を持たずに、退避の行動 (`SCR_AIRetreatFromTargetBehavior`) を続けた [実測。2026-12-30、1回]
- 弾の prefab を、GUID を付けずにパスだけで出すと、専用サーバーが落ちた [実測。2026-12-30]
- 残弾 0 の砲で撃つ行動を続けさせると、砲手は撃とうとし続け、弾が入った瞬間に、狙いの許す範囲の外でも撃つ。`SCR_AIUpdateTargetAttackData.ResolveFireTree` が `FIRE_TREE_LOOK` を返す間は、撃とうとしない。戻すと、狙い直してから撃つ [実測。2026-12-30]
- 装甲車両などを撃つ行動は、優先度 1120 (`PRIORITY_BEHAVIOR_ATTACK_HIGH_PRIORITY`) で、シナリオの乗車 (130)、降車 (125)、気絶まで30秒を切った自分の手当て (1115) に勝つ。これらは、撃つ行動が途切れた間に始まる。撃つ行動を長く続けさせる変更では、これらが始まらなくなる [確認。2026-12-30]
- 乗車の行動 (`SCR_AIGetInVehicle`) を直接積むときは、先に、分隊の `AddUsableVehicle` で車両を登録する。登録がないと、本体の Behavior Tree が「vehicle provided is not registered as used inside group!」の例外で止まる [実測。2026-12-30]
- 戦車砲と機関砲は、`GetWeaponType()` がどちらも `WT_AUTOCANNON`。1発ごとに装填する砲は、`GetMaxAmmoCount()` が 1 [確認。2026-12-30]
- 乗員のいない車両は、敵とみられない。テストで砲手に車両を狙わせるときは、相手の車両にも兵士を乗せ、その兵士の損傷も止める。車両の損傷だけを止めても、弾は貫通して、中の兵士を倒す [実測。2026-12-30]
- 武器のない車長席 (BTR-70、BRDM-2、Mod の K17) も、`TurretCompartmentSlot` で、`GetWeaponType()` は `WT_NONE`。主な砲は、LAV-25、K17、T-90M、M1A1 が `WT_AUTOCANNON`、BTR-70 と BRDM-2 が `WT_MACHINEGUN` [実測。2026-12-30、1.9.0.42]
- 座った兵士の体の中心は、`slot.GetPosition()` の約 0.35 m 上、頭は約 0.75 m 上 [実測。2026-12-30]
- 装甲を抜けて席に届いた徹甲弾は、ほとんどの場合、座っている兵士を倒す。届きにくいのは、後ろから撃つ BTR-70 と、T-90M の砲塔の席 [実測。2026-12-30]
- 席から席へ移すときは、`GetInVehicle` に、車両ではなく、席の持ち主 (`slot.GetOwner()`) を渡す。砲塔の席は、車両の子の物が持つ (`SCR_CompartmentAccessComponent.MoveInVehicleOwner`) [確認。実測。2026-12-30]
- 機関砲と戦車砲の弾の種類は、弾倉ではなく、砲で分かれている。LAV-25、Mod の M1A1、K17、タイフーンは、同じ砲塔に、弾の種類ごとの砲 (どれも `WT_AUTOCANNON`) を持つ。砲の切り替えは 0.15〜0.2秒。1つの砲の弾倉の入れ替えは `TurretControllerComponent.GetReloadDuration()` で、LAV-25 と M1A1 は 35秒 [確認。実測。2026-12-31、1.9.0.42]
- 撃つ行動 (`SCR_AIUpdateTargetAttackData`) は、連射できる武器か (`m_bWeaponHasBurstOrAuto`) と、狙う点の種類を、攻撃の始めに1回だけ決める。途中で武器を差し替えると、前の武器のものが残る [コード。2027-01-01、1.9.0.42]
- 本体は、相手の種類 (歩兵、装甲のない車両、装甲車両) と、弾の優先度で、武器を選ぶ。装甲の厚さも、炸薬の量も見ない。LAV-25 は、UAZ にも BTR-70 にも徹甲弾を撃ち、60発を撃ち切ると榴弾に替えた。歩兵には、LAV-25、M1A1、T-90M、BTR-70 が機関銃、K17 とタイフーンが榴弾 [実測。2026-12-31、1.9.0.42]
- `BaseWeaponManagerComponent.GetWeapons` が砲塔で返すのは、武器を付ける場所 (`WeaponSlotComponent`)。戦闘のコンポーネントが選んだ武器 (`m_SelectedWeaponComp`) は、そこに付いた武器 (`slot.GetWeaponEntity()` の `BaseWeaponComponent`) のほうで、そのまま比べると一致しない。`GetWeaponsSlots` は、`GetWeapons` に出ない煙幕の発射機も返した (LAV-25) [実測。2026-12-31、1.9.0.42]
- LAV-25 の煙幕の発射機は、武器の種類が `WT_AUTOCANNON` で、弾頭に炸薬 (`ChargeWeight` 15) がある。煙幕かは、弾倉の `MagazineUIInfo.GetAmmoTypeFlags()` で分かる。専用サーバーでも読める [確認。実測。2026-12-31、1.9.0.42]
- 弾頭の炸薬は、`ExplosionDamageContainer` の `ChargeWeight` (g) と `TntEquivalent` (TNT に換算する係数)。係数が書かれていない弾頭 (RGD-5 など) で `BaseContainer.Get` を呼ぶと、1 が返る [実測。2026-12-31、1.9.0.42]
- `GetSelectedWeapon` と `GetSelectedWeaponAndMagazine` を書き換えて、別の武器を返すと、撃つ行動の Behavior Tree が気づき、武器を切り替える。`EvaluateWeaponAndTarget` の `outWeaponEvent` を立てる必要はない [確認。実測。2026-12-31、1.9.0.42]
- 武装のない車両の運転手は、撃たれると降りる。車両を狙うテストでは、運転手の AI を止めないと、砲手は、降りた運転手を機関銃で撃ち始める [実測。2026-12-31]
- 砲塔に付いたミサイル (`WT_ROCKETLAUNCHER`) と、手持ちの M72 では、`GetCurrentMagazine()` が返すものは、弾そのもの。`GetAmmoType(0)` は空で、持ち主 (`GetOwner()`) の prefab から弾の値を読める。Mod の K17 では、4発を撃ち切ると弾倉が null になり、本体は 0.3秒ほどで機関砲に替えた [実測。2026-12-31、1.9.0.42]
- 本体の AI は、車両を 700 m までしか狙わない (`SCR_AICombatComponent.TARGET_MAX_DISTANCE_VEHICLE`)。それより遠いと、分隊の制圧射撃 (`SCR_AISuppressGroupClusterBehavior`) だけで撃つ [確認。実測。2026-12-31、1.9.0.42]
- 車両のどこを狙うか (`ResolveAimpointTypes`) は、`GetSelectedWeaponType()` で決まる。ロケットランチャーなら `WEAK`、ほかは `NORMAL` の点が先。選んだ武器を差し替えるときは、これも差し替える [確認。2026-12-31]
- 戦車砲と機関砲は、連射のモードがあるかでは見分けられない。Mod の M1A1 と T-90M の主砲にも、連射のモードがある。次の弾までの秒数 (`BaseFireMode.GetShotSpan()`) なら、M1A1 が 6、T-90M が 4.6、LAV-25 が 0.3 と 0.6、K17 の 30 mm が 0.08 で、はっきり分かれる [実測。2027-01-01、1.9.0.42]
- 歩兵を狙う点は胸で、足元から 1.38 m。戦車砲の弾は、少し外れると、体の横か上を通り抜け、はるか遠くで爆発する。Mod の M1A1 に、150 m 先の5人を、成形炸薬弾で5発撃たせても、誰も倒れなかった [実測。2027-01-01、1.9.0.42]
- 狙いのずれは、撃つ行動が止まるまで、決め直されない。1発に6秒かかる砲では、約20秒、同じずれのまま撃つ。`ResolveFireTree` が `FIRE_TREE_LOOK` を 0.3秒返すと、次は決め直される [実測。2027-01-01、1.9.0.42]
- 見えない敵を撃つとき (`FIRE_TREE_SUPPRESSIVE`) は、`SCR_AIGetSuppressionVolumeLine` が線の始まりと終わりを決め、`SCR_AIGetSuppressionPosition` が線の上の位置を返す。砲を始まりの点に向けてから撃つので、1発ずつ撃つ砲の弾は、始まりの点に飛ぶ。後者を書き換えても、効かなかった [実測。2027-01-01、1.9.0.42]
- 見えない敵を撃つのは、機関銃なら14秒、ほかの武器なら7秒 (35 m 未満では20秒) に、脅威の大きさを掛けた秒数まで。脅威が低いと、2秒でやめる [コードと実測。2027-01-01、1.9.0.42]
- 分隊の制圧射撃 (`SCR_AISuppressGroupClusterBehavior`) の武器は、`EvaluateSuppressionWeapon` が、約0.5秒おきに選ぶ。`EvaluateWeaponAndTarget` とは別の道なので、片方だけを書き換えると、もう片方から同じ武器が出てくる。Mod の M1A1 は、これで、味方が近くにいる歩兵にも主砲を撃った [実測。2027-01-01、1.9.0.42]
- 命令による制圧射撃は `SCR_AISuppressBehavior`、分隊が自分で始める制圧射撃は、それを継いだ `SCR_AISuppressGroupClusterBehavior`。目標を撃つ行動が、隠れた敵を撃つときも、同じ `SCR_AIGetSuppressionVolumeLine` を通る。このときだけ、的の型が `SCR_AISuppressionVolumeBaseTargetBox` になる [コードと実測。2027-01-01、1.9.0.42]
- 機関銃の弾帯が空でも、予備があれば、本体は機関銃を選んだまま、装填を待つ。予備まで尽きると、主砲を選ぶ [実測。2027-01-01、1.9.0.42]
- 爆発で飛び散る破片の数は、弾頭の `ExplosionEffects` の `DamageFragmentCount` から読める。どこまで届くかは、外から読めない [確認。2027-01-01、1.9.0.42]
- 兵士を瞬間移動させると、相手が覚えている「最後に見た位置」も、一緒に動くことがある。隠れた敵への射撃を試すときは、兵士を動かさず、手前に茂みを出す [実測。2027-01-01、1.9.0.42]
- 車両を `SetOrigin` で動かしても、乗っている兵士の `GetOrigin()` は、すぐには変わらない。0.5秒後に読むと、変わっていた [実測。2027-01-01、1.9.0.42]
- 弾倉の残りを 0 にしても、薬室に1発残っていれば、撃てる武器とみられる。空にするには、`BaseMuzzleComponent.ClearChamber` も呼ぶ [実測。2027-01-01、1.9.0.42]
- 出したばかりの LAV-25 の砲は、狙いを変えてから2秒ほど、上下に 10 m (120 m 先で) ほど揺れ、揺れている間も撃つ。砲の向きを確かめるテストでは、1発だけで判定しない [実測。2027-01-01、1.9.0.42]

## 負荷

- カメラやプレイヤーから遠い AI は、LOD が最大になり、休止して動かない。ウェイポイントを与えても、動かない [実測]
- 同時に動く AI の上限は、既定で 128 [未確認]
