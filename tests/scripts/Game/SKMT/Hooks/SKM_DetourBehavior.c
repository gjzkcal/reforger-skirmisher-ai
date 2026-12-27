//! 残りの曲がり角の数を、ケースから読めるようにする
modded class SKM_DetourBehavior
{
	//------------------------------------------------------------------------------------------------
	//! \return いま向かっている曲がり角を含む
	int SKMT_CountCorners()
	{
		return m_aRest.Count() + 1;
	}
}
