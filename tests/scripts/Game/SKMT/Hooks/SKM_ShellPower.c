//! 固まっている歩兵のケースで、機関砲の榴弾を、戦車砲の榴弾と同じ広さで爆発する弾に見せる
modded class SKM_ShellPower
{
	//------------------------------------------------------------------------------------------------
	override float GetBlastRange()
	{
		if (SKM_CrowdFire.s_bSKMT_FakeMainGun && m_fTnt > 0)
			return SKMT_CrowdCase.RANGE_M;

		return super.GetBlastRange();
	}
}
