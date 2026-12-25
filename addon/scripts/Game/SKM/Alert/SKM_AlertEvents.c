//! 本体から拾った出来事を、分隊の警戒の段階の、きっかけに直す。
//! 本体のクラスの書き換え (Patches/) は、出来事をここへ渡すだけにして、どの段階に上げるかは、ここで決める
class SKM_AlertEvents
{
	// 交戦している分隊が、味方に伝える間隔。交戦のきっかけは、1秒に何度も届く。そのたびに、すべての分隊を調べないようにする
	protected static const float SHARE_INTERVAL_MS = 5000;

	//------------------------------------------------------------------------------------------------
	//! 敵の銃声が、分隊に届いた
	//! \param endangering 弾が兵士のすぐ近くを通ったか、ごく近くで撃たれたか、敵の手りゅう弾が近くに落ちた
	static void OnGunshot(SCR_AIGroupUtilityComponent utility, vector worldPos, bool endangering)
	{
		if (!utility || !Replication.IsServer())
			return;

		// 手りゅう弾でも、位置は、落ちた所ではなく、投げた敵のもの (1.9.0.37、2026-12-25 に、本体のスクリプトで確かめた)
		if (endangering)
		{
			utility.SKM_GetState().SetDangerPos(worldPos);
			utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT);
			return;
		}

		// 本体は、距離を分隊に渡さないので、音の位置と、聞いた兵士の位置から出す。銃声を分隊に伝えるのは、分隊長の兵士
		vector listenerPos;
		if (!GetSquadPos(utility, listenerPos))
			return;

		if (vector.DistanceXZ(listenerPos, worldPos) > SKM_AlertTuning.s_fNearGunshotM)
		{
			utility.SKM_Stimulate(SKM_EAlertStage.WARY, SKM_EAlertReason.GUNSHOT_FAR);
			return;
		}

		utility.SKM_GetState().SetDangerPos(worldPos);
		utility.SKM_Stimulate(SKM_EAlertStage.CONTACT_NEAR, SKM_EAlertReason.GUNSHOT_NEAR);
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士が、敵から撃たれた (至近弾、敵からの被弾)
	static void OnShotAt(AIAgent agent)
	{
		SCR_AIGroupUtilityComponent utility = FindSquadOf(agent);
		if (utility)
			utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT);
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士が、攻撃の行動を選んだ。撃ってよい分隊なら、撃ち始めた、と見る
	//! \param action 選ばれた行動
	static void OnAttackSelected(AIAgent agent, AIActionBase action)
	{
		SCR_AIGroupUtilityComponent utility = FindSquadOf(agent);
		if (!utility)
			return;

		// 撃つのを待たせることになれば、撃ってよい分隊ではなくなり、撃ち始めた、とは見ない。先に決める。
		// 見えている敵を撃つ行動より先に、制圧射撃が選ばれることもある (1.9.0.37、2026-12-25 に、専用サーバーで確かめた)
		utility.SKM_GetEngage().OnAboutToFire(utility, action, GetGame().GetWorld().GetWorldTime());
		if (!SKM_SquadAlertSensors.MayFire(utility))
			return;

		utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.FIRING);
		if (utility.IsMilitary())
			SKM_Exposure.OnFiring(utility, SCR_ChimeraAIAgent.Cast(agent), GetGame().GetWorld().GetWorldTime(), action);
	}

	//------------------------------------------------------------------------------------------------
	//! 撃つのを待たせている分隊の兵士か
	static bool IsHoldingFire(AIAgent agent)
	{
		SCR_AIGroupUtilityComponent utility = FindSquadOf(agent);
		return utility && utility.SKM_GetEngage().HoldsFire();
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊が、知らなかった敵を、新しく知った
	static void OnEnemyFound(SCR_AIGroupUtilityComponent utility)
	{
		if (utility && Replication.IsServer())
			utility.SKM_Stimulate(SKM_EAlertStage.CONTACT_NEAR, SKM_EAlertReason.ENEMY_FOUND);
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊に、きっかけが届いた。撃たれたきっかけなら、露呈させる。交戦のきっかけなら、味方の分隊に、伝える。
	//! 伝えるのは、「この分隊が、ここで戦っている」まで。敵の位置は、伝えない
	static void OnStimulated(notnull SCR_AIGroupUtilityComponent utility, SKM_EAlertStage stage, SKM_EAlertReason reason, float nowMs)
	{
		if (!Replication.IsServer() || !utility.m_Owner)
			return;

		// 露呈は、味方に伝える処理の間引きとは、別に見る。撃たれたきっかけは、どれも、露呈の位置と時刻を新しくする
		if (reason == SKM_EAlertReason.SHOT_AT)
		{
			SKM_Exposure.OnShotAt(utility, nowMs);
			utility.SKM_GetEngage().OnShotAt(utility, nowMs);
		}

		if (stage != SKM_EAlertStage.ENGAGED)
			return;

		// 撃ち合いの間、交戦のきっかけは、1秒に何度も届く。伝えたばかりなら、位置や陣営を引く前に、戻る
		SKM_SquadState state = utility.SKM_GetState();
		if (!state.HasShareSlot(nowMs))
			return;

		Faction faction = utility.m_Owner.GetFaction();
		vector pos;
		if (!faction || !GetSquadPos(utility, pos))
			return;

		if (state.TakeFightReportSlot(nowMs, SHARE_INTERVAL_MS))
			SKM_FightSites.Report(faction, utility, pos, nowMs);

		// 叫ぶのは、撃たれたとき。自分から撃ち始めただけでは、叫ばない。
		// 本体が、実際に声を鳴らしたかは、見ない。本体の「撃たれた」の声は、兵士が反応の行動を選んだときに 20% の確率でしか出ず、
		// プレイヤーから遠い兵士 (LOD が 0 でない) は出さない (1.9.0.37、2026-12-02 に、本体のスクリプトで確かめた)。
		// 声に結び付けると、プレイヤーが近くにいるかどうかで、周りの分隊の動きが変わる
		if (reason == SKM_EAlertReason.SHOT_AT && state.TakeShoutSlot(nowMs, SHARE_INTERVAL_MS))
			Shout(utility, faction, pos);
	}

	//------------------------------------------------------------------------------------------------
	//! 声の届く範囲にいる、味方の分隊を、接敵間近に上げる
	protected static void Shout(notnull SCR_AIGroupUtilityComponent shouter, notnull Faction faction, vector pos)
	{
		array<SCR_AIGroupUtilityComponent> squads = {};
		SKM_SquadRegistry.GetSquads(squads);
		foreach (SCR_AIGroupUtilityComponent other : squads)
		{
			if (other == shouter)
				continue;

			Faction otherFaction = other.m_Owner.GetFaction();
			if (!otherFaction || (otherFaction != faction && !otherFaction.IsFactionFriendly(faction)))
				continue;

			// 休止している分隊 (行動を選び直していない分隊) には、伝えない。段階を下げる処理も、行動を選び直すときに動くので、
			// 伝えると、上がった段階が、分隊が動き出すまで、下がらずに残る
			if (!other.SKM_GetState().IsUpdatedRecently(GetGame().GetWorld().GetWorldTime()))
				continue;

			vector otherPos;
			if (!GetSquadPos(other, otherPos) || vector.DistanceXZ(pos, otherPos) > SKM_AlertTuning.s_fShoutRangeM)
				continue;

			other.SKM_GetState().SetFriendlyFightPos(pos);
			other.SKM_Stimulate(SKM_EAlertStage.CONTACT_NEAR, SKM_EAlertReason.SHOUT_HEARD);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士の分隊。分隊に入っていない兵士と、準備の済んでいない分隊では、null。
	//! AI の処理はサーバーでだけ動かす方針なので、サーバーでなければ、null
	protected static SCR_AIGroupUtilityComponent FindSquadOf(AIAgent agent)
	{
		if (!agent || !Replication.IsServer())
			return null;

		SCR_AIGroup group = SCR_AIGroup.Cast(agent.GetParentGroup());
		if (!group)
			return null;

		return group.GetGroupUtilityComponent();
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊の位置。分隊長がいれば、その位置。いなければ、兵士の位置の平均。兵士がいなければ、false
	static bool GetSquadPos(notnull SCR_AIGroupUtilityComponent utility, out vector pos)
	{
		if (!utility.m_Owner)
			return false;

		IEntity leader = utility.m_Owner.GetLeaderEntity();
		if (leader)
		{
			pos = leader.GetOrigin();
			return true;
		}

		// 兵士のいない分隊では、本体は、位置の平均を、原点で返す (本体の SCR_AIGroupPerception も、原点を「分隊が空」と読んでいる。
		// 1.9.0.37、2026-12-02 に、本体のスクリプトで確かめた)。原点を、分隊の位置として使わない
		pos = utility.m_Owner.GetCenterOfMass();
		return pos != vector.Zero;
	}
}
