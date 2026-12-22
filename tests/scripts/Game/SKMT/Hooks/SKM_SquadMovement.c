//! 専用サーバーにはプレイヤーがいないので、ケースが選んだ兵士を、プレイヤーと答える。
//! あわせて、武器を下ろしたのが、本体ではなく、この Mod だったことを、ケースに伝える
modded class SKM_SquadMovement
{
	//------------------------------------------------------------------------------------------------
	override protected bool IsPlayer(IEntity entity)
	{
		SKMT_RoadFollowCase followCase = SKMT_RoadFollowCase.Cast(SKMT_Runner.GetCurrentCase());
		if (followCase && followCase.IsFollowedPlayer(entity))
			return true;

		return super.IsPlayer(entity);
	}

	//------------------------------------------------------------------------------------------------
	override protected void SetWeaponRaised(notnull SCR_ChimeraAIAgent soldier, notnull CharacterControllerComponent controller, bool raise)
	{
		super.SetWeaponRaised(soldier, controller, raise);
		SKMT_RoadCase roadCase = SKMT_RoadCase.Cast(SKMT_Runner.GetCurrentCase());
		if (roadCase && !raise)
			roadCase.OnLoweredByMod(soldier);
	}
}
