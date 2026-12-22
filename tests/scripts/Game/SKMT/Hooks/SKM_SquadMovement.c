//! 専用サーバーにはプレイヤーがいないので、ケースが選んだ兵士を、プレイヤーと答える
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
}
