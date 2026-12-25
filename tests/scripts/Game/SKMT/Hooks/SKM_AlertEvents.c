//! 露呈の判定が、兵士が攻撃の行動を選んだ処理の中から呼ばれたかを、見分ける。手りゅう弾のケースには、選んだ行動を伝える
modded class SKM_AlertEvents
{
	//------------------------------------------------------------------------------------------------
	static override void OnAttackSelected(AIAgent agent, AIActionBase action)
	{
		SKMT_VoiceCase voice = SKMT_VoiceCase.Cast(SKMT_Runner.GetCurrentCase());
		if (voice)
			voice.m_bInSelection = true;

		SKMT_GrenadeCase grenade = SKMT_GrenadeCase.Cast(SKMT_Runner.GetCurrentCase());
		if (grenade && agent)
			grenade.NoteFiringSelected(agent, action);

		super.OnAttackSelected(agent, action);
		if (voice)
			voice.m_bInSelection = false;
	}
}
