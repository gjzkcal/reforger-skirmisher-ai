//! 分隊が知っている敵の1つ。姿を見た時刻を、別に覚える。
//! 本体は、10秒知覚しなかった敵を「見失った」(LOST) にするが、姿を見た敵か、銃声で知っただけの敵かは、そこで分からなくなる
//! (1.9.0.37、2026-12-25 に読んで確かめた)
modded class SCR_AITargetInfo
{
	//! 姿を見た時刻 (PerceptionManager の時刻、秒)。見ていなければ、負の値
	float m_SKM_fSeenS = -1;

	//------------------------------------------------------------------------------------------------
	override void InitFromBaseTarget(BaseTarget tgt)
	{
		super.InitFromBaseTarget(tgt);
		SKM_NoteSeen(tgt);
	}

	//------------------------------------------------------------------------------------------------
	override void UpdateFromBaseTarget(BaseTarget baseTarget)
	{
		super.UpdateFromBaseTarget(baseTarget);
		SKM_NoteSeen(baseTarget);
	}

	//------------------------------------------------------------------------------------------------
	override void CopyFrom(SCR_AITargetInfo other)
	{
		super.CopyFrom(other);
		m_SKM_fSeenS = other.m_SKM_fSeenS;
	}

	//------------------------------------------------------------------------------------------------
	protected void SKM_NoteSeen(BaseTarget target)
	{
		if (target.GetTargetCategory() == ETargetCategory.ENEMY)
			m_SKM_fSeenS = target.GetTimeLastSeen();
	}
}
