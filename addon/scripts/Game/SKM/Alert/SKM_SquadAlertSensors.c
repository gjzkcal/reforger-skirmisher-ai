//! 分隊の、今も続いている状況を読んで、警戒の段階を保つ。分隊ごとに1つ持つ。
//! 本体の通知は、状況が始まったときに1回しか来ない (敵を見つけた、など)。状況が続いている間、段階が時間で下がらないように、
//! 数秒おきに、本体の値を読み直す
class SKM_SquadAlertSensors
{
	// 敵の情報が、これより新しければ、「今も見えている」と見る。本体の、知覚の更新の周期 (約2秒) の2回分より、長くしてある
	protected static const float ENEMY_SEEN_RECENT_S = 6;
	// NOTE: 分隊の兵士の制圧の値の合計が、「何も起きなければ、ここまで減っているはず」の値より、これ以上大きければ、その間に撃たれた、と見る。
	// 本体は、至近弾と、近くへの着弾の1発ごとに 0.1 を足し、1秒に 10% ずつ減らす (SCR_AIThreatSystem.Update。1.9.0.37、2026-12-02 に読んで確かめた)。
	// 値そのものの大きさでは見ない。1発分の 0.1 が、0.01 を下回るまでに 20秒以上かかり、撃たれなくなった後も、撃たれていると読んでしまう。
	// 前に読んだ値そのものとも比べない。撃たれ続けて値が高いと、減る分が、増える分を打ち消して、増えたように見えなくなる
	protected static const float SUPPRESSION_RISE_MIN = 0.02;
	// 本体の、制圧の値の減り方 (1秒あたりの割合)
	protected static const float SUPPRESSION_DROP_PER_S = 0.1;

	protected float m_fLastSuppression;
	protected float m_fLastSuppressionMs;

	//------------------------------------------------------------------------------------------------
	//! 続いている状況を読んで、段階に伝える
	void Update(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadState state, float nowMs)
	{
		// 敵が見えている間は、接敵間近より下げない
		if (SeesEnemy(utility))
			state.Stimulate(SKM_EAlertStage.CONTACT_NEAR, SKM_EAlertReason.ENEMY_FOUND, nowMs);

		// 兵士が攻撃の行動を取っている間は、交戦より下げない
		if (IsAttacking(utility))
			state.Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.FIRING, nowMs);

		// 至近弾は、兵士ごとにしか伝わらない。分隊長でない兵士が撃たれた場合も拾うために、兵士の制圧の値を読む
		if (WasSuppressedSinceLastUpdate(utility, nowMs))
			state.Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT, nowMs);
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士の攻撃の行動を、「撃っている」と読んでよいか。
	//! 撃ち方が「撃つな」の分隊でも、兵士は、攻撃の行動を選ぶ。選ぶだけで、撃たない (1.9.0.37、2026-12-02 に、専用サーバーで確かめた)
	static bool MayFire(notnull SCR_AIGroupUtilityComponent utility)
	{
		return utility.GetCombatModeActual() != EAIGroupCombatMode.HOLD_FIRE;
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊が、姿を確かめた敵を、今も見ているか
	protected bool SeesEnemy(notnull SCR_AIGroupUtilityComponent utility)
	{
		if (!utility.m_Perception)
			return false;

		SCR_AIGroupTargetCluster cluster = utility.m_Perception.m_MostDangerousCluster;
		if (!cluster || !cluster.m_State)
			return false;

		return cluster.m_State.m_iCountIdentified > 0 && cluster.m_State.GetTimeSinceLastNewInformation() < ENEMY_SEEN_RECENT_S;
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
	//! 前に読んだときから今までに、分隊の兵士の誰かが、至近弾や、近くへの着弾を受けたか
	protected bool WasSuppressedSinceLastUpdate(notnull SCR_AIGroupUtilityComponent utility, float nowMs)
	{
		float total;
		foreach (SCR_AIInfoComponent info : utility.m_aInfoComponents)
		{
			if (!info)
				continue;

			SCR_AIThreatSystem threat = info.GetThreatSystem();
			if (threat)
				total += threat.GetSuppressionMeasure();
		}

		// 前に読んでから、何も起きていなければ、合計は、この値まで減っている。兵士が倒れた場合は、それより小さくなる。
		// これより大きいのは、その間に、誰かの値が足されたときだけ
		float elapsedS = (nowMs - m_fLastSuppressionMs) / 1000;
		float expected = m_fLastSuppression * Math.Pow(1 - SUPPRESSION_DROP_PER_S, elapsedS);
		bool rose = total - expected >= SUPPRESSION_RISE_MIN;
		m_fLastSuppression = total;
		m_fLastSuppressionMs = nowMs;
		return rose;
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
