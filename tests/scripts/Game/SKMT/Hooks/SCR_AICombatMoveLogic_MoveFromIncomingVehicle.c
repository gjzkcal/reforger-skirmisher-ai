//! SKMT_ShortBehavior の木を、車両を避け続けるときと同じく、成功させて、0.1秒後に終わらせる。
//! 車両がないと、このノードが失敗して、木がその場で終わり、SUPPRESS_RETURN の見たい重なりが起きない
modded class SCR_AICombatMoveLogic_MoveFromIncomingVehicle
{
	//------------------------------------------------------------------------------------------------
	override ENodeResult EOnTaskSimulate(AIAgent owner, float dt)
	{
		if (m_Utility && SKMT_ShortBehavior.Cast(m_Utility.GetExecutedAction()))
			return ENodeResult.SUCCESS;

		return super.EOnTaskSimulate(owner, dt);
	}
}
