//! 分隊から兵士への依頼を、テストの記録に控える。依頼そのものは、変えない
modded class SCR_AIMessageHandling
{
	//------------------------------------------------------------------------------------------------
	static override void SendDismountMessage(notnull AIAgent agent, notnull IEntity vehicleEntity, int soldierId, SCR_AIActivityBase relatedActivity, notnull AICommunicationComponent myComms, string sendFrom = string.Empty)
	{
		SKMT_GunnerEnemyCase gunnerCase = SKMT_GunnerEnemyCase.Cast(SKMT_Runner.GetCurrentCase());
		if (gunnerCase)
			gunnerCase.NoteSquadMessage("DISMOUNT", agent, sendFrom);

		super.SendDismountMessage(agent, vehicleEntity, soldierId, relatedActivity, myComms, sendFrom);
	}

	//------------------------------------------------------------------------------------------------
	static override void SendGetInMessage(notnull AIAgent agent, notnull IEntity vehicleEntity, EAICompartmentType roleInVehicle, SCR_AIActivityBase relatedActivity, notnull AICommunicationComponent myComms, string sendFrom = string.Empty)
	{
		SKMT_GunnerEnemyCase gunnerCase = SKMT_GunnerEnemyCase.Cast(SKMT_Runner.GetCurrentCase());
		if (gunnerCase)
			gunnerCase.NoteSquadMessage("GETIN_" + typename.EnumToString(EAICompartmentType, roleInVehicle), agent, sendFrom);

		super.SendGetInMessage(agent, vehicleEntity, roleInVehicle, relatedActivity, myComms, sendFrom);
	}

	//------------------------------------------------------------------------------------------------
	static override void SendMoveMessage(notnull AIAgent agent, IEntity moveToEntity, SCR_AIActivityBase relatedActivity, notnull AICommunicationComponent myComms, string sendFrom = string.Empty)
	{
		SKMT_GunnerEnemyCase gunnerCase = SKMT_GunnerEnemyCase.Cast(SKMT_Runner.GetCurrentCase());
		if (gunnerCase)
			gunnerCase.NoteSquadMessage("MOVE", agent, sendFrom);

		super.SendMoveMessage(agent, moveToEntity, relatedActivity, myComms, sendFrom);
	}
}
