//! 分隊から兵士へ、依頼を送る処理。動けない車両の銃手に、本体の「動けない車両から降ろす」依頼を送らないようにする
modded class SCR_AIMessageHandling
{
	//------------------------------------------------------------------------------------------------
	// 止めるのは、分隊が移動を組み立てるときに、動けない車両から降ろす処理 (SCR_AILeaveStaticVehicles) が出す依頼だけ。出し元は、名前で渡ってくる。
	// 本体で、このメソッドを呼ぶのは、その処理と、車両の戦闘の処理の2つ (1.9.0.37、2026-12-03 に確かめた)。
	// 降車のウェイポイントや、プレイヤーの命令による降車は、ここを通らないので、そのまま通る。
	// 兵士の側の入口 (SCR_AIGoalReaction_GetOutVehicle) では、止めない。そのクラスを書き換えると、降車の依頼そのものが、誰にも働かなくなった
	// (2026-12-03 に、専用サーバーで確かめた)
	static override void SendDismountMessage(notnull AIAgent agent, notnull IEntity vehicleEntity, int soldierId, SCR_AIActivityBase relatedActivity, notnull AICommunicationComponent myComms, string sendFrom = string.Empty)
	{
		if (sendFrom == SCR_AILeaveStaticVehicles.NODE_NAME && SKM_VehicleGunnerHold.RefuseLeaveOrder(agent))
			return;

		super.SendDismountMessage(agent, vehicleEntity, soldierId, relatedActivity, myComms, sendFrom);
	}
}
