//! 個別の移動の途中で止まったと見た兵士と、回り道を渡した兵士を、ケースに伝える。部品も、ケースから直接呼べるようにする
modded class SKM_SquadDetour
{
	//------------------------------------------------------------------------------------------------
	override protected bool IsBlocked(notnull SCR_ChimeraAIAgent soldier, notnull SCR_AIInfoComponent info, float nowMs)
	{
		bool blocked = super.IsBlocked(soldier, info, nowMs);
		SKMT_Case current = SKMT_Runner.GetCurrentCase();
		if (blocked && current)
			current.OnSoldierBlocked(soldier);

		return blocked;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool StartDetour(notnull SCR_ChimeraAIAgent soldier, float nowMs)
	{
		SKMT_Case current = SKMT_Runner.GetCurrentCase();
		bool before = soldier.m_UtilityComponent.HasActionOfType(SKM_DetourBehavior);
		bool searched = super.StartDetour(soldier, nowMs);
		if (current && !before && soldier.m_UtilityComponent.HasActionOfType(SKM_DetourBehavior))
			current.OnSoldierDetoured(soldier);

		return searched;
	}

	//------------------------------------------------------------------------------------------------
	//! 止まったとみなされた後の、道を探して渡すところ
	bool SKMT_StartDetour(notnull SCR_ChimeraAIAgent soldier, notnull AIActionBase move, float nowMs)
	{
		soldier.m_SKM_StillWatch = new SKM_StillWatch();
		soldier.m_SKM_StillWatch.Restart(move, soldier.GetControlledEntity().GetOrigin(), nowMs);
		return StartDetour(soldier, nowMs);
	}

	//------------------------------------------------------------------------------------------------
	vector SKMT_GetDestination(notnull SCR_AIMoveIndividuallyBehavior move)
	{
		return GetDestination(move);
	}
}
