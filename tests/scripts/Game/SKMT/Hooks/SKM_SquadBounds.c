//! この Mod が、開けた場所を渡らせたことを、ケースに伝える
modded class SKM_SquadBounds
{
	protected float m_fSKMT_LastMoveMs;

	//------------------------------------------------------------------------------------------------
	override protected void SetPhase(SKM_EBoundPhase phase, float nowMs)
	{
		if (m_ePhase == SKM_EBoundPhase.MOVE)
			m_fSKMT_LastMoveMs = nowMs - m_fPhaseMs;

		super.SetPhase(phase, nowMs);
	}

	//------------------------------------------------------------------------------------------------
	//! 最後に終わった区切りで、兵士を待った時間が、上限に達したか
	bool SKMT_WaitedTooLong()
	{
		return m_fSKMT_LastMoveMs >= MOVE_MAX_MS;
	}

	//------------------------------------------------------------------------------------------------
	override protected void Dash(notnull SCR_AIGroupUtilityComponent utility, notnull array<SCR_ChimeraAIAgent> soldiers, notnull SKM_Threat threat, vector squadPos, float nowMs)
	{
		super.Dash(utility, soldiers, threat, squadPos, nowMs);
		SKMT_BoundCase current = SKMT_BoundCase.Cast(SKMT_Runner.GetCurrentCase());
		if (current)
			current.OnDash(utility.m_Owner);
	}

	//------------------------------------------------------------------------------------------------
	int SKMT_GetBounds()
	{
		return m_iBounds;
	}
}
