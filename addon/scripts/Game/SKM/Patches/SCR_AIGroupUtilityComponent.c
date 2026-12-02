//! 分隊の判断の中心になるコンポーネントに、この Mod の状態を持たせる
modded class SCR_AIGroupUtilityComponent
{
	// 本体が、分隊の知覚を更新する周期と同じ。段階は、それより細かく見ても、変わらない
	protected static const float SKM_UPDATE_INTERVAL_MS = 2000;
	// 敵の情報が、これより新しければ、「今も見えている」と見る。知覚の更新の周期の2回分より、長くしてある
	protected static const float SKM_ENEMY_SEEN_RECENT_S = 6;
	// 兵士の制圧の値が、これ以上なら、撃たれている、と見る。本体は、至近弾の1発ごとに 0.1 を足し、1秒に 0.1 ずつ減らす。
	// 数秒おきにしか読まないので、残り少しでも拾えるように、低くしてある
	protected static const float SKM_SUPPRESSED_MIN = 0.01;

	protected ref SKM_SquadState m_SKM_State;
	protected float m_fSKM_NextUpdateMs;

	//------------------------------------------------------------------------------------------------
	//! この分隊の状態。最初に呼ばれたときに作る
	SKM_SquadState SKM_GetState()
	{
		if (!m_SKM_State)
		{
			string label;
			if (m_Owner)
				label = m_Owner.ToString();

			m_SKM_State = new SKM_SquadState(label);
		}

		return m_SKM_State;
	}

	//------------------------------------------------------------------------------------------------
	//! 段階を上げるきっかけを、この分隊に伝える
	void SKM_Stimulate(SKM_EAlertStage stage, SKM_EAlertReason reason)
	{
		SKM_GetState().Stimulate(stage, reason, GetGame().GetWorld().GetWorldTime());
	}

	//------------------------------------------------------------------------------------------------
	//! 敵の銃声が、分隊に届いた
	//! param endangering 弾が分隊長のすぐ近くを通ったか、ごく近くで撃たれた
	void SKM_OnGunshot(vector worldPos, bool endangering)
	{
		if (endangering)
		{
			SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT);
			return;
		}

		if (!m_Owner)
			return;

		// 本体は、距離を分隊に渡さないので、音の位置と、分隊の位置から出す
		float distance = vector.DistanceXZ(m_Owner.GetCenterOfMass(), worldPos);
		if (distance <= SKM_AlertTuning.s_fNearGunshotM)
			SKM_Stimulate(SKM_EAlertStage.CONTACT_NEAR, SKM_EAlertReason.GUNSHOT_NEAR);
		else
			SKM_Stimulate(SKM_EAlertStage.WARY, SKM_EAlertReason.GUNSHOT_FAR);
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士の分隊に、きっかけを伝える。分隊に入っていない兵士では、何もしない
	static void SKM_StimulateSquadOf(AIAgent agent, SKM_EAlertStage stage, SKM_EAlertReason reason)
	{
		if (!agent)
			return;

		SCR_AIGroup group = SCR_AIGroup.Cast(agent.GetParentGroup());
		if (!group)
			return;

		SCR_AIGroupUtilityComponent utility = group.GetGroupUtilityComponent();
		if (utility)
			utility.SKM_Stimulate(stage, reason);
	}

	//------------------------------------------------------------------------------------------------
	// 本体が、分隊の行動を選び直すたびに呼ぶ (1秒に数回)。段階の更新は、その中で、数秒おきに間引いて行う。
	// 本体の、知覚を更新する処理の中に入れないのは、そちらが、軍事の陣営でない分隊や、敵のまとまりを知らない分隊では、
	// 動かないため。段階は、敵を知らない間にも、時間で下げる必要がある
	override SCR_AIActionBase EvaluateActivity(out bool restartActivity)
	{
		SCR_AIActionBase activity = super.EvaluateActivity(restartActivity);

		float nowMs = GetGame().GetWorld().GetWorldTime();
		if (nowMs >= m_fSKM_NextUpdateMs)
		{
			m_fSKM_NextUpdateMs = nowMs + SKM_UPDATE_INTERVAL_MS;
			SKM_UpdateStage(nowMs);
		}

		return activity;
	}

	//------------------------------------------------------------------------------------------------
	// 本体が、分隊の知らなかった敵を、新しく知ったときに呼ぶ。銃声で先に知っていた相手では、呼ばれない
	// (その場合は、銃声の側で段階を上げている)
	override void OnEnemyDetectedFiltered(SCR_AIGroup group, SCR_AITargetInfo target, AIAgent reporter)
	{
		super.OnEnemyDetectedFiltered(group, target, reporter);
		SKM_Stimulate(SKM_EAlertStage.CONTACT_NEAR, SKM_EAlertReason.ENEMY_FOUND);
	}

	//------------------------------------------------------------------------------------------------
	protected void SKM_UpdateStage(float nowMs)
	{
		SKM_SquadState state = SKM_GetState();

		// 続いている状況は、通知が1回しか来ないので、ここで見て、段階を保つ。
		// 敵が見えている間は、接敵間近より下げない。兵士が攻撃の行動を取っている間は、交戦より下げない
		if (SKM_SeesEnemy())
			state.Stimulate(SKM_EAlertStage.CONTACT_NEAR, SKM_EAlertReason.ENEMY_FOUND, nowMs);

		if (SKM_IsAttacking())
			state.Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.FIRING, nowMs);

		// 至近弾は、兵士ごとにしか伝わらない。分隊長でない兵士が撃たれた場合も拾うために、兵士の制圧の値を、ここで読む
		if (SKM_IsSuppressed())
			state.Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT, nowMs);

		state.Update(nowMs);
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊が、姿を確かめた敵を、今も見ているか
	protected bool SKM_SeesEnemy()
	{
		if (!m_Perception)
			return false;

		SCR_AIGroupTargetCluster cluster = m_Perception.m_MostDangerousCluster;
		if (!cluster || !cluster.m_State)
			return false;

		return cluster.m_State.m_iCountIdentified > 0 && cluster.m_State.GetTimeSinceLastNewInformation() < SKM_ENEMY_SEEN_RECENT_S;
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊の兵士の誰かが、至近弾や、近くへの着弾を受けているか
	protected bool SKM_IsSuppressed()
	{
		foreach (SCR_AIInfoComponent info : m_aInfoComponents)
		{
			if (!info)
				continue;

			SCR_AIThreatSystem threat = info.GetThreatSystem();
			if (threat && threat.GetSuppressionMeasure() >= SKM_SUPPRESSED_MIN)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士の攻撃の行動を、「撃っている」と読んでよいか。
	//! 撃ち方が「撃つな」の分隊でも、兵士は、攻撃の行動を選ぶ。選ぶだけで、撃たない (1.9.0.37、2026-12-02 に、専用サーバーで確かめた)
	bool SKM_MayFire()
	{
		return GetCombatModeActual() != EAIGroupCombatMode.HOLD_FIRE;
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士が、攻撃の行動を選んだ。撃ってよい分隊なら、撃ち始めた、と見る
	static void SKM_OnAttackSelected(AIAgent agent)
	{
		if (!agent)
			return;

		SCR_AIGroup group = SCR_AIGroup.Cast(agent.GetParentGroup());
		if (!group)
			return;

		SCR_AIGroupUtilityComponent utility = group.GetGroupUtilityComponent();
		if (utility && utility.SKM_MayFire())
			utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.FIRING);
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊の兵士の誰かが、敵を攻撃する行動を取っているか
	protected bool SKM_IsAttacking()
	{
		if (!SKM_MayFire())
			return false;

		foreach (SCR_AIInfoComponent info : m_aInfoComponents)
		{
			if (!info)
				continue;

			SCR_ChimeraAIAgent agent = SCR_ChimeraAIAgent.Cast(info.GetOwner());
			if (!agent || !agent.m_UtilityComponent)
				continue;

			if (SCR_AIAttackBehavior.Cast(agent.m_UtilityComponent.GetCurrentAction()))
				return true;
		}

		return false;
	}
}
