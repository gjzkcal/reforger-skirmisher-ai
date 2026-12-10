//! 露呈の判定が、兵士が攻撃の行動を選んだ処理の中から呼ばれたかを、見分ける
modded class SKM_AlertEvents
{
	//------------------------------------------------------------------------------------------------
	static override void OnAttackSelected(AIAgent agent, AIActionBase action)
	{
		SKMT_VoiceCase voice = SKMT_VoiceCase.Cast(SKMT_Runner.GetCurrentCase());
		if (voice)
			voice.m_bInSelection = true;

		super.OnAttackSelected(agent, action);
		if (voice)
			voice.m_bInSelection = false;
	}
}
