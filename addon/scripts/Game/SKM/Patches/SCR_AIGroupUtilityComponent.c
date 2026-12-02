//! 分隊の判断の中心になるコンポーネントに、この Mod の状態を持たせる
modded class SCR_AIGroupUtilityComponent
{
	// 本体が、分隊の知覚を更新する周期と同じ。段階は、それより細かく見ても、変わらない
	protected static const float SKM_UPDATE_INTERVAL_MS = 2000;

	protected ref SKM_SquadState m_SKM_State;
	protected ref SKM_SquadAlertSensors m_SKM_Sensors;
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
	//! \param endangering 弾が分隊長のすぐ近くを通ったか、ごく近くで撃たれた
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
	//! 兵士の分隊。分隊に入っていない兵士と、準備の済んでいない分隊では、null
	static SCR_AIGroupUtilityComponent SKM_FindFor(AIAgent agent)
	{
		if (!agent)
			return null;

		SCR_AIGroup group = SCR_AIGroup.Cast(agent.GetParentGroup());
		if (!group)
			return null;

		return group.GetGroupUtilityComponent();
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士が、敵から撃たれた
	static void SKM_OnShotAt(AIAgent agent)
	{
		SCR_AIGroupUtilityComponent utility = SKM_FindFor(agent);
		if (utility)
			utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT);
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士が、攻撃の行動を選んだ。撃ってよい分隊なら、撃ち始めた、と見る
	static void SKM_OnAttackSelected(AIAgent agent)
	{
		SCR_AIGroupUtilityComponent utility = SKM_FindFor(agent);
		if (utility && SKM_SquadAlertSensors.MayFire(utility))
			utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.FIRING);
	}

	//------------------------------------------------------------------------------------------------
	// 本体が、分隊の行動を選び直すたびに呼ぶ (1秒に数回)。段階の更新は、その中で、数秒おきに間引いて行う。
	// 本体の、知覚を更新する処理の中に入れないのは、そちらが、軍事の陣営でない分隊や、敵のまとまりを知らない分隊では、
	// 動かないため。段階は、敵を知らない間にも、時間で下げる必要がある。
	// 段階の上げ下げは、設定の切り替えに関わらず、常に行う。段階そのものは、AI の動きを変えない。
	// 動きを変えるのは、段階を読む側の機能で、設定は、そちらが見る
	override SCR_AIActionBase EvaluateActivity(out bool restartActivity)
	{
		SCR_AIActionBase activity = super.EvaluateActivity(restartActivity);

		float nowMs = GetGame().GetWorld().GetWorldTime();
		if (nowMs >= m_fSKM_NextUpdateMs)
		{
			m_fSKM_NextUpdateMs = nowMs + SKM_UPDATE_INTERVAL_MS;
			if (!m_SKM_Sensors)
				m_SKM_Sensors = new SKM_SquadAlertSensors();

			SKM_SquadState state = SKM_GetState();
			m_SKM_Sensors.Update(this, state, nowMs);
			state.Update(nowMs);
		}

		return activity;
	}

	//------------------------------------------------------------------------------------------------
	// 本体が、分隊の知らなかった敵を、新しく知ったときに呼ぶ。姿を見た敵のほか、音で気づいた敵でも呼ばれる。
	// 銃声で先に知っていた相手では、呼ばれない (その場合は、銃声の側で段階を上げている)
	override void OnEnemyDetectedFiltered(SCR_AIGroup group, SCR_AITargetInfo target, AIAgent reporter)
	{
		super.OnEnemyDetectedFiltered(group, target, reporter);
		SKM_Stimulate(SKM_EAlertStage.CONTACT_NEAR, SKM_EAlertReason.ENEMY_FOUND);
	}
}
