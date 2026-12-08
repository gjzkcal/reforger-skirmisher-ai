//! テストの間だけ、分隊が敵を1人も知らないように見せる。兵士が見つけた敵を、分隊が知る前に撃つ場面の代わり。
//! あわせて、露呈の判定が、どちらの距離を引いたかを、記録する
modded class SKM_Exposure
{
	//------------------------------------------------------------------------------------------------
	static override float GetNearestKnownEnemyM(notnull SCR_AIGroupUtilityComponent utility, vector from)
	{
		SKMT_VoiceCase voice = SKMT_VoiceCase.Cast(SKMT_Runner.GetCurrentCase());
		if (voice && voice.m_bHideSquadEnemies)
		{
			voice.m_iHiddenHits++;
			return float.MAX;
		}

		float squadM = super.GetNearestKnownEnemyM(utility, from);
		if (voice && squadM < float.MAX && (voice.m_fSquadEnemyM < 0 || squadM < voice.m_fSquadEnemyM))
			voice.m_fSquadEnemyM = squadM;

		return squadM;
	}

	//------------------------------------------------------------------------------------------------
	static override float GetOwnTargetM(vector from, AIActionBase action)
	{
		float ownM = super.GetOwnTargetM(from, action);
		SKMT_VoiceCase voice = SKMT_VoiceCase.Cast(SKMT_Runner.GetCurrentCase());
		if (ownM == float.MAX || !voice)
			return ownM;

		if (voice.m_bInSelection)
			voice.m_iOwnAtSelection++;

		float nearestM = voice.NearestEnemySoldierM(from);
		if (nearestM < float.MAX && ownM - nearestM < voice.m_fOwnMinusNearestM)
			voice.m_fOwnMinusNearestM = ownM - nearestM;

		return ownM;
	}
}
