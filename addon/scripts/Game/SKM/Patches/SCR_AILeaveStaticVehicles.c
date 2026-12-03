//! 分隊が移動を組み立てるときに、動けない車両から、乗っている兵士を降ろす処理
modded class SCR_AILeaveStaticVehicles
{
	//------------------------------------------------------------------------------------------------
	// 本体は、降車を伝えた全員が、車両から出るまで、待つ。本体は、依頼が届いたかを見ずに、その車両の全員を、待つ相手に入れる
	// (1.9.0.37、2026-12-03 に読んで確かめた)。車内に残る銃手を待つと、分隊の移動が、いつまでも始まらない。
	// この Mod が依頼を届けなかった兵士を、送った直後に、待つ相手から外す。
	// 待っている間に、留める条件を見直して外す形にはしない。送った時点と、見直す時点の間に条件が変わると (段階が下がる、など)、
	// 依頼が届いていない兵士が、待つ相手に残る
	protected override ENodeResult SendingMessages_State()
	{
		array<AIAgent> refused = {};
		SKM_VehicleGunnerHold.TakeRefused(refused);
		ENodeResult result = super.SendingMessages_State();
		SKM_VehicleGunnerHold.TakeRefused(refused);
		foreach (AIAgent agent : refused)
		{
			m_aInformedAgents.RemoveItem(agent);
		}

		return result;
	}
}
