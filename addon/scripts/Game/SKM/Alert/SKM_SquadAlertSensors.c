//! 戦闘の場所と、ウェイポイントの組に、この分隊が、もう反応したかの記録
class SKM_FightReaction
{
	SKM_FightSite m_Site;
	AIWaypoint m_Waypoint;
	// 反応したときの、戦闘の場所の記録の時刻。記録が、これより新しくなったら、もう一度、反応する
	float m_fHeadingMs = -1;
	float m_fNearMs = -1;
}

//! 分隊の、今も続いている状況を読んで、警戒の段階を保ち、時間による下がり方を進める。分隊ごとに1つ持つ。
//! 本体の通知は、状況が始まったときに1回しか来ない (敵を見つけた、攻撃の行動を選んだ)。状況が続いている間、
//! 段階が時間で下がらないように、数秒おきに、本体の値を読み直す。
//! 目的地が、味方の戦っている場所かも、ここで見る。目的地で戦闘が始まるのは、命令の後のこともあるので、通知では拾えない。
//! 撃たれたことは、ここでは読まない。至近弾と被弾は、起きるたびに、通知で届く (SKM_AlertEvents.OnShotAt)。
//! 動けない車両に留めた銃手の見直し (SKM_VehicleGunnerHold.Update) も、ここから呼ぶ。段階を読むので、段階を更新した直後に見る
class SKM_SquadAlertSensors
{
	// 本体が、分隊の知覚を更新する周期と同じ。段階は、それより細かく見ても、変わらない
	protected static const float UPDATE_INTERVAL_MS = 2000;
	// 敵の情報が、これより新しければ、「今も見えている」と見る。本体の、知覚の更新の周期 (約2秒) の2回分より、長くしてある
	protected static const float ENEMY_SEEN_RECENT_S = 6;
	// ウェイポイントに「着いている」と見る距離の、下限。移動のウェイポイントは、完了の半径が小さく、分隊長が、その少し外で止まることがある
	protected static const float ARRIVED_MIN_M = 20;

	protected float m_fNextUpdateMs;
	protected bool m_bRegistered;
	// 戦闘の場所と、ウェイポイントの組ごとに、この分隊が、もう反応したかを覚える。きっかけを出すのは、記録が新しくなったときと、
	// まだ反応していない組が現れたとき (命令し直されたとき、別の戦闘の場所に近づいたとき) だけ。
	// 記録がある間じゅう、きっかけを出し続けると、戦闘に加わった分隊自身が、戦闘が終わった後も、記録が消えるまで
	// (10分)、段階を下げられなくなる。
	// 組ごとに覚えるのは、巡回の分隊のため。いちばん新しい1組だけを覚えると、着いたウェイポイントを外すたびに、選ばれる組が
	// 入れ替わり、記録も命令も変わっていないのに、きっかけを出し直す
	protected ref array<ref SKM_FightReaction> m_aReactions = {};

	//------------------------------------------------------------------------------------------------
	//! 本体が、分隊の行動を選び直すたびに呼ぶ (1秒に数回)。数秒おきに間引いて、段階を更新する
	void Tick(notnull SCR_AIGroupUtilityComponent utility, float nowMs)
	{
		if (nowMs < m_fNextUpdateMs || !Replication.IsServer())
			return;

		m_fNextUpdateMs = nowMs + UPDATE_INTERVAL_MS;
		SKM_SquadState state = utility.SKM_GetState();
		// 軍事の陣営でない分隊 (民間人など) は、一覧に入れない。段階を上げないので、伝える相手にならない
		if (!m_bRegistered && utility.IsMilitary())
		{
			SKM_SquadRegistry.Register(utility);
			m_bRegistered = true;
		}

		CheckFightDestination(utility, nowMs);

		// きっかけは、分隊の入口 (SKM_Stimulate) を通す。軍事の陣営でない分隊を除く判断を、入口の1か所に置くため。
		// 敵が見えている間は、接敵間近より下げない
		if (SeesEnemy(utility))
			utility.SKM_Stimulate(SKM_EAlertStage.CONTACT_NEAR, SKM_EAlertReason.ENEMY_FOUND);

		// 兵士が、撃つ行動を取っている間は、交戦より下げない
		if (IsAttacking(utility))
			utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.FIRING);

		UpdateExposure(utility, state, nowMs);

		// 下げるほうは、どの分隊でも進める
		state.Update(nowMs);

		// 留めている銃手の条件 (段階、車両の状態、分隊の位置) を、段階を更新した、同じ周期で見直す
		utility.SKM_GetGunnerHold().Update(utility, state, nowMs);
	}

	//------------------------------------------------------------------------------------------------
	//! 撃ち続けている間は、露呈を保ち、解ける条件を満たしたら、解く
	protected void UpdateExposure(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadState state, float nowMs)
	{
		if (!utility.IsMilitary())
			return;

		if (MayFire(utility))
		{
			foreach (SCR_AIInfoComponent info : utility.m_aInfoComponents)
			{
				SCR_ChimeraAIAgent agent = GetActiveAgent(info);
				if (!agent)
					continue;

				AIActionBase action = agent.m_UtilityComponent.GetCurrentAction();
				if (IsFiringAction(action))
					SKM_Exposure.OnFiring(utility, agent, nowMs, action);
			}
		}

		if (!state.IsExposed())
			return;

		// 露呈した位置から離れたら、解ける。撃たれた場所に留まっている間は、解けない
		vector pos;
		if (SKM_Exposure.GetPos(utility, pos))
		{
			float movedM = vector.DistanceXZ(pos, state.GetExposedPos());
			if (movedM > SKM_AlertTuning.s_fUnexposeMoveM)
			{
				state.Unexpose(SKM_EExposeReason.MOVED, movedM);
				return;
			}
		}

		// 留まっていても、遮蔽物に隠れたまま、きっかけのない時間が続いたら、解ける。
		// 時間は、隠れ始めた時刻と、最後のきっかけの時刻の、遅いほうから数える。開けた場所で過ごした時間は、数えない
		int active;
		int hiding;
		CountHiding(utility, active, hiding);
		state.TrackHiding(active > 0 && hiding * 2 > active, nowMs);
		float hidingSinceMs = state.GetHidingSinceMs();
		if (hidingSinceMs < 0)
			return;

		if (nowMs - Math.Max(hidingSinceMs, state.GetExposedMs()) >= SKM_AlertTuning.s_iUnexposeCoverMs)
			state.Unexpose(SKM_EExposeReason.COVERED);
	}

	//------------------------------------------------------------------------------------------------
	//! 行動を選び直している兵士の数と、そのうち、遮蔽物に隠れている兵士の数。
	//! 「隠れている」は、この Mod が隠れさせている兵士か、本体の IsHidingInValidCover で読む。遮蔽物に着いていても、身を出して撃っている間は、数えない
	//! (本体の「遮蔽物に着いている」の印 m_bInCover は、身を出している間も、真のまま。1.9.0.37、2026-12-03 に、本体のスクリプトで確かめた)
	static void CountHiding(notnull SCR_AIGroupUtilityComponent utility, out int active, out int hiding)
	{
		active = 0;
		hiding = 0;
		foreach (SCR_AIInfoComponent info : utility.m_aInfoComponents)
		{
			SCR_ChimeraAIAgent agent = GetActiveAgent(info);
			if (!agent)
				continue;

			active++;
			SCR_AICombatMoveState moveState = agent.m_UtilityComponent.m_CombatMoveState;
			if ((moveState && moveState.IsHidingInValidCover()) || utility.SKM_GetEngage().IsHiding(agent))
				hiding++;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊の目的地が、味方が戦っている場所なら、警戒に上げる。そこに近づいたら、接敵間近に上げる。
	//! ウェイポイントが足された時点ではなく、数秒おきに見る。命令の後で、目的地で戦闘が始まった場合も、拾うため
	protected void CheckFightDestination(notnull SCR_AIGroupUtilityComponent utility, float nowMs)
	{
		// 戦闘が起きていない間 (ほとんどの時間) は、ウェイポイントを読まずに戻る
		if (!utility.m_Owner || !utility.IsMilitary())
			return;

		if (!SKM_FightSites.HasAny(nowMs))
		{
			m_aReactions.Clear();
			return;
		}

		Faction faction = utility.m_Owner.GetFaction();
		if (!faction)
			return;

		array<AIWaypoint> waypoints = {};
		GetDestinations(utility.m_Owner, waypoints);
		// 分隊から外れたウェイポイントの記録は、忘れる。同じウェイポイントを、後で命令し直されたときに、新しい命令として反応するため
		ForgetGoneReactions(waypoints);
		if (waypoints.IsEmpty())
			return;

		vector pos;
		bool hasPos = SKM_AlertEvents.GetSquadPos(utility, pos);

		bool heading;
		bool near;
		SKM_FightSite newestNear;
		array<SKM_FightSite> sites = {};
		foreach (AIWaypoint wp : waypoints)
		{
			// もう着いているウェイポイント (守っている場所など) は、目的地として数えない。味方の戦闘を、命令で知らされるのは、
			// そこへ向かう分隊。着いている分隊は、銃声、叫び声、敵の発見など、自分で知ったことでだけ、段階を上げる
			if (!wp || (hasPos && HasArrivedAt(wp, pos)))
				continue;

			SKM_FightSites.FindNear(faction, wp.GetOrigin(), SKM_AlertTuning.s_fFightAreaM, nowMs, sites);
			foreach (SKM_FightSite site : sites)
			{
				SKM_FightReaction reaction = GetReaction(site, wp);
				if (site.m_fLastMs > reaction.m_fHeadingMs)
				{
					reaction.m_fHeadingMs = site.m_fLastMs;
					heading = true;
				}

				// 近づいたかは、その戦闘の場所と、分隊の距離で見る。目的地の周りに、戦闘の場所が複数あるときも、それぞれに反応する
				if (hasPos && site.m_fLastMs > reaction.m_fNearMs && vector.DistanceXZ(pos, site.m_vPos) <= SKM_AlertTuning.s_fFightAreaM)
				{
					reaction.m_fNearMs = site.m_fLastMs;
					near = true;
					// 自分が戦った場所は、自分の前の位置。敵がいそうな所として覚えると、先へ進んだ後に、後ろを敵の方向とみなす
					if (site.m_Reporter != utility && (!newestNear || site.m_fLastMs > newestNear.m_fLastMs))
						newestNear = site;
				}
			}
		}

		if (heading)
			utility.SKM_Stimulate(SKM_EAlertStage.WARY, SKM_EAlertReason.HEADING_TO_FIGHT);

		if (newestNear)
			utility.SKM_GetState().SetFriendlyFightPos(newestNear.m_vPos);

		if (near)
			utility.SKM_Stimulate(SKM_EAlertStage.CONTACT_NEAR, SKM_EAlertReason.NEAR_FIGHT);
	}

	//------------------------------------------------------------------------------------------------
	//! その組の記録。なければ、まだ反応していない記録を作って返す
	protected SKM_FightReaction GetReaction(notnull SKM_FightSite site, notnull AIWaypoint wp)
	{
		foreach (SKM_FightReaction known : m_aReactions)
		{
			if (known.m_Site == site && known.m_Waypoint == wp)
				return known;
		}

		SKM_FightReaction added = new SKM_FightReaction();
		added.m_Site = site;
		added.m_Waypoint = wp;
		m_aReactions.Insert(added);
		return added;
	}

	//------------------------------------------------------------------------------------------------
	//! 戦闘の場所の記録が消えた組と、ウェイポイントが、もう分隊の目的地にない組を、忘れる。
	//! 着いているウェイポイントは、目的地の一覧に残っているので、巡回で回っている間は、忘れない
	protected void ForgetGoneReactions(notnull array<AIWaypoint> destinations)
	{
		for (int i = m_aReactions.Count() - 1; i >= 0; i--)
		{
			SKM_FightReaction reaction = m_aReactions[i];
			if (!reaction.m_Site || !reaction.m_Waypoint || !destinations.Contains(reaction.m_Waypoint))
				m_aReactions.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊が、そのウェイポイントに、もう着いているか
	protected bool HasArrivedAt(notnull AIWaypoint wp, vector squadPos)
	{
		return vector.DistanceXZ(wp.GetOrigin(), squadPos) <= Math.Max(wp.GetCompletionRadius(), ARRIVED_MIN_M);
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊のウェイポイントを、outWaypoints に入れる。今向かっているものだけでなく、後の順番のものも入れる。
	//! 途中の経由地を歩いている間も、行き先が戦闘中だと知っている。
	//! 巡回の経路は、開いて入れる。本体は、巡回の経路を、周回のウェイポイント (AIWaypointCycle) 1つの中に持たせて、
	//! 分隊には、その1つだけを渡すことがある (エディターの巡回、巡回の命令。1.9.0.37、2026-12-02 に、本体のスクリプトで確かめた)。
	//! 周回のウェイポイントそのものの位置は、経路と関係がないので、入れない
	protected void GetDestinations(notnull SCR_AIGroup group, notnull array<AIWaypoint> outWaypoints)
	{
		array<AIWaypoint> waypoints = {};
		group.GetWaypoints(waypoints);
		foreach (AIWaypoint wp : waypoints)
		{
			AIWaypointCycle cycle = AIWaypointCycle.Cast(wp);
			if (!cycle)
			{
				if (wp)
					outWaypoints.Insert(wp);

				continue;
			}

			array<AIWaypoint> cycled = {};
			cycle.GetWaypoints(cycled);
			foreach (AIWaypoint inner : cycled)
			{
				// 周回の中に、さらに周回が入っている場合は、開かない。本体のスクリプトに、そう組む場所は、見つからなかった
				if (inner && !AIWaypointCycle.Cast(inner))
					outWaypoints.Insert(inner);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士の攻撃の行動を、「撃っている」と読んでよいか。
	//! 撃ち方が「撃つな」の分隊でも、兵士は、攻撃の行動を選ぶ。選ぶだけで、撃たない (1.9.0.37、2026-12-02 に、専用サーバーで確かめた)。
	//! 指定された撃ち方と、今の実際の撃ち方の、両方を見る。本体は、実際の撃ち方を、分隊の行動を選び直すときにしか更新しないので、
	//! 「撃つな」に変えた直後は、実際の撃ち方が、まだ前の値のまま
	static bool MayFire(notnull SCR_AIGroupUtilityComponent utility)
	{
		return utility.GetCombatModeExternal() != EAIGroupCombatMode.HOLD_FIRE && utility.GetCombatModeActual() != EAIGroupCombatMode.HOLD_FIRE;
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊が、姿を確かめた敵を、今も見ているか
	protected bool SeesEnemy(notnull SCR_AIGroupUtilityComponent utility)
	{
		if (!utility.m_Perception)
			return false;

		// いちばん危険なまとまりだけでは、見ない。銃声だけで知った、数の多いまとまりが、そこに選ばれていると、
		// 別の、今見えている敵を、見落とす
		foreach (SCR_AIGroupTargetCluster cluster : utility.m_Perception.m_aTargetClusters)
		{
			if (!cluster || !cluster.m_State)
				continue;

			if (cluster.m_State.m_iCountIdentified > 0 && cluster.m_State.GetTimeSinceLastNewInformation() < ENEMY_SEEN_RECENT_S)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊の兵士の誰かが、撃つ行動を取っているか
	protected bool IsAttacking(notnull SCR_AIGroupUtilityComponent utility)
	{
		if (!MayFire(utility))
			return false;

		foreach (SCR_AIInfoComponent info : utility.m_aInfoComponents)
		{
			SCR_ChimeraAIAgent agent = GetActiveAgent(info);
			if (agent && IsFiringAction(agent.m_UtilityComponent.GetCurrentAction()))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 撃つ行動か。本体では、見えている敵を撃つ行動 (SCR_AIAttackBehavior) と、敵のいそうな場所を撃つ、制圧射撃の行動
	//! (SCR_AISuppressBehavior) が、別のクラスで、どちらも、もう一方を継いでいない (1.9.0.37、2026-12-02 に、本体のスクリプトで確かめた)
	static bool IsFiringAction(AIActionBase action)
	{
		return SCR_AIAttackBehavior.Cast(action) != null || SCR_AISuppressBehavior.Cast(action) != null;
	}

	//------------------------------------------------------------------------------------------------
	//! 行動を選び直している兵士だけを返す。休止している兵士 (LOD が最大) と、意識のない兵士は、行動を選び直さないので、
	//! 最後に選んだ行動が、そのまま残る。それを読むと、撃ち合いが終わった後も、撃っている、と読み続ける
	static SCR_ChimeraAIAgent GetActiveAgent(SCR_AIInfoComponent info)
	{
		if (!info || info.HasUnitState(EUnitState.UNCONSCIOUS))
			return null;

		SCR_ChimeraAIAgent agent = SCR_ChimeraAIAgent.Cast(info.GetOwner());
		if (!agent || !agent.m_UtilityComponent || agent.GetLOD() >= AIAgent.GetMaxLOD())
			return null;

		return agent;
	}
}
