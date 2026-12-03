//! 分隊が移動を組み立てるときに、運転手のいない車両へ、運転手を送る処理
modded class SCR_AIOccupyDriversInUsedVehicles
{
	//------------------------------------------------------------------------------------------------
	// 本体は、動けない車両にも、運転手を送る。車両が動けるかを、ここでは見ていない (1.9.0.37、2026-12-03 に読んで確かめた)。
	// 同じ車両に乗っている兵士から先に選ぶので、車内に残した銃手が、運転席に移る。運転席に移った兵士は、
	// 次の「動けない車両から降ろす」判定で、降ろされる (2026-12-03 に、専用サーバーで起きた)。
	// 銃手を留めている車両を、運転手を送る相手から外す
	protected override ENodeResult Testing_State(bool isScheduled)
	{
		ENodeResult result = super.Testing_State(isScheduled);
		if (!m_Utility)
			return result;

		for (int i = m_aVehiclesToOccupy.Count() - 1; i >= 0; i--)
		{
			if (SKM_VehicleGunnerHold.IsHolding(m_Utility, m_aVehiclesToOccupy[i]))
				m_aVehiclesToOccupy.Remove(i);
		}

		return result;
	}
}
