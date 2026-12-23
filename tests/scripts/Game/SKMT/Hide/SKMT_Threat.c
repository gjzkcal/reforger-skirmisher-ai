//! 位置を指定して作る敵。本体の側では、分隊が知らない位置を使わせないように、作る手段を、わざと置いていない
class SKMT_Threat : SKM_Threat
{
	//------------------------------------------------------------------------------------------------
	static SKM_Threat At(vector pos)
	{
		SKMT_Threat threat = new SKMT_Threat();
		threat.m_aPositions.Insert(pos);
		return threat;
	}

	//------------------------------------------------------------------------------------------------
	static SKM_Threat AtAll(notnull array<vector> positions)
	{
		SKMT_Threat threat = new SKMT_Threat();
		threat.m_aPositions.Copy(positions);
		return threat;
	}
}
