//! 姿勢と速さの指定を、ケースから読めるようにする
modded class SKM_MoveToSpotBehavior
{
	//------------------------------------------------------------------------------------------------
	bool SKMT_HasSamePace(notnull SKM_MoveToSpotBehavior other)
	{
		return m_eStance == other.m_eStance && m_eSpeed == other.m_eSpeed;
	}
}
