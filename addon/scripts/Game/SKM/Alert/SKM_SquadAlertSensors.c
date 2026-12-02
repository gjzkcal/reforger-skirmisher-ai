//! 分隊の、今も続いている状況を読んで、警戒の段階を保ち、時間による下がり方を進める。分隊ごとに1つ持つ。
//! 本体の通知は、状況が始まったときに1回しか来ない (敵を見つけた、攻撃の行動を選んだ)。状況が続いている間、
//! 段階が時間で下がらないように、数秒おきに、本体の値を読み直す。
//! 撃たれたことは、ここでは読まない。至近弾と被弾は、起きるたびに、通知で届く (SKM_AlertEvents.OnShotAt)
class SKM_SquadAlertSensors
{
	// 本体が、分隊の知覚を更新する周期と同じ。段階は、それより細かく見ても、変わらない
	protected static const float UPDATE_INTERVAL_MS = 2000;
	// 敵の情報が、これより新しければ、「今も見えている」と見る。本体の、知覚の更新の周期 (約2秒) の2回分より、長くしてある
	protected static const float ENEMY_SEEN_RECENT_S = 6;

	protected float m_fNextUpdateMs;

	//------------------------------------------------------------------------------------------------
	//! 本体が、分隊の行動を選び直すたびに呼ぶ (1秒に数回)。数秒おきに間引いて、段階を更新する
	void Tick(notnull SCR_AIGroupUtilityComponent utility, float nowMs)
	{
		if (nowMs < m_fNextUpdateMs || !Replication.IsServer())
			return;

		m_fNextUpdateMs = nowMs + UPDATE_INTERVAL_MS;
		SKM_SquadState state = utility.SKM_GetState();

		// 敵が見えている間は、接敵間近より下げない
		if (SeesEnemy(utility))
			state.Stimulate(SKM_EAlertStage.CONTACT_NEAR, SKM_EAlertReason.ENEMY_FOUND, nowMs);

		// 兵士が攻撃の行動を取っている間は、交戦より下げない
		if (IsAttacking(utility))
			state.Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.FIRING, nowMs);

		state.Update(nowMs);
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
	//! 分隊の兵士の誰かが、敵を攻撃する行動を取っているか
	protected bool IsAttacking(notnull SCR_AIGroupUtilityComponent utility)
	{
		if (!MayFire(utility))
			return false;

		foreach (SCR_AIInfoComponent info : utility.m_aInfoComponents)
		{
			SCR_ChimeraAIAgent agent = GetActiveAgent(info);
			if (agent && SCR_AIAttackBehavior.Cast(agent.m_UtilityComponent.GetCurrentAction()))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 行動を選び直している兵士だけを返す。休止している兵士 (LOD が最大) と、意識のない兵士は、行動を選び直さないので、
	//! 最後に選んだ行動が、そのまま残る。それを読むと、撃ち合いが終わった後も、撃っている、と読み続ける
	protected SCR_ChimeraAIAgent GetActiveAgent(SCR_AIInfoComponent info)
	{
		if (!info || info.HasUnitState(EUnitState.UNCONSCIOUS))
			return null;

		SCR_ChimeraAIAgent agent = SCR_ChimeraAIAgent.Cast(info.GetOwner());
		if (!agent || !agent.m_UtilityComponent || agent.GetLOD() >= AIAgent.GetMaxLOD())
			return null;

		return agent;
	}
}
