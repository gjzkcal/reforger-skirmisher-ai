//! 分隊が移動を組み立てるときに、動けない車両から、乗っている兵士を降ろす処理
modded class SCR_AILeaveStaticVehicles
{
	//------------------------------------------------------------------------------------------------
	// 本体は、降車を伝えた全員が、車両から出るまで、ここで待つ。車内に残る銃手を待つと、分隊の移動が、いつまでも始まらない。
	// 残る銃手を、待つ相手から外す
	protected override ENodeResult Waiting_State()
	{
		for (int i = m_aInformedAgents.Count() - 1; i >= 0; i--)
		{
			if (SKM_VehicleGunnerHold.ShouldStay(m_aInformedAgents[i]))
				m_aInformedAgents.Remove(i);
		}

		return super.Waiting_State();
	}
}
