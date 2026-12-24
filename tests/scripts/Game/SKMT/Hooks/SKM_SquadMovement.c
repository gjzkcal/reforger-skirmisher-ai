//! 専用サーバーにはプレイヤーがいないので、ケースが選んだ兵士を、プレイヤーと答える。
//! あわせて、武器の構えや移動の組み立て直しが、本体ではなく、この Mod によるものだったことを、ケースに伝える
modded class SKM_SquadMovement
{
	//------------------------------------------------------------------------------------------------
	override bool Update(notnull SCR_AIGroupUtilityComponent utility, SCR_AIActionBase activity, bool starting, float nowMs)
	{
		bool restart = super.Update(utility, activity, starting, nowMs);
		SKMT_Case current = SKMT_Runner.GetCurrentCase();
		if (current && restart)
			current.OnMoveRestartedByMod(utility.m_Owner);

		return restart;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool IsPlayer(IEntity entity)
	{
		SKMT_Case current = SKMT_Runner.GetCurrentCase();
		if (current && entity && current.ActsAsPlayer(entity))
			return true;

		return super.IsPlayer(entity);
	}

	//------------------------------------------------------------------------------------------------
	override protected void SetWeaponRaised(notnull SCR_ChimeraAIAgent soldier, notnull CharacterControllerComponent controller, bool raise)
	{
		super.SetWeaponRaised(soldier, controller, raise);
		SKMT_Case current = SKMT_Runner.GetCurrentCase();
		if (current)
			current.OnWeaponSetByMod(soldier, raise);
	}

	//------------------------------------------------------------------------------------------------
	override protected void UpdateWeapon(notnull SCR_ChimeraAIAgent soldier, bool raise)
	{
		ChimeraCharacter body = ChimeraCharacter.Cast(soldier.GetControlledEntity());
		bool markedWhileLowered = soldier.m_SKM_bRaisedWeapon && body && !body.GetCharacterController().IsWeaponRaised();
		super.UpdateWeapon(soldier, raise);
		SKMT_Case current = SKMT_Runner.GetCurrentCase();
		if (current && markedWhileLowered && !soldier.m_SKM_bRaisedWeapon)
			current.OnMarkClearedByMod(soldier);
	}

	//------------------------------------------------------------------------------------------------
	bool SKMT_HasPlayer(IEntity entity)
	{
		return HasPlayer(entity);
	}

	//------------------------------------------------------------------------------------------------
	ResourceName SKMT_FindOriginalCosts(notnull IEntity body)
	{
		return FindOriginalCosts(body);
	}
}
