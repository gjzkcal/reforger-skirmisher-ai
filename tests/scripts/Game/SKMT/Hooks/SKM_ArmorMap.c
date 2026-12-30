//! 決まった並びの部品で、場所の選び方を見られるようにする
modded class SKM_ArmorMap
{
	//------------------------------------------------------------------------------------------------
	//! \param before 同じ線の手前にある、同じ種類の部品
	void SKMT_Put(int side, SKM_EVehiclePart part, string zone, vector local, float armor, string before = string.Empty)
	{
		while (m_aSides.Count() < SIDES)
		{
			m_aSides.Insert({});
		}

		SKM_ArmorHit hit = new SKM_ArmorHit();
		hit.m_ePart = part;
		hit.m_sZone = zone;
		hit.m_vLocal = local;
		hit.m_fKinetic = armor;
		hit.m_fChemical = armor;
		if (before != string.Empty)
			hit.m_aBefore.Insert(before);

		m_aSides[side].Insert(hit);
	}

	//------------------------------------------------------------------------------------------------
	//! どこまで測ったか。測り進むほど大きい
	int SKMT_GetProgress()
	{
		return m_aSides.Count() * 1000000 + m_iRow * 1000 + m_iColumn;
	}

	//------------------------------------------------------------------------------------------------
	void SKMT_SetMeasured(bool readable)
	{
		m_bReady = true;
		m_bReadable = readable;
	}
}
