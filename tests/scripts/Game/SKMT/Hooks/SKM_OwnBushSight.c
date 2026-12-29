//! テストの間だけ、選んだ武器を、榴弾のように、銃ではないと見せる。本体が、兵士に小銃の下のグレネードランチャーを選ばせる場面を、狙って作れないため
modded class SKM_OwnBushSight
{
	//------------------------------------------------------------------------------------------------
	override protected bool IsGunSelected(notnull SCR_AICombatComponent combat)
	{
		SKMT_OwnBushCase bushCase = SKMT_OwnBushCase.Cast(SKMT_Runner.GetCurrentCase());
		return super.IsGunSelected(combat) && !(bushCase && bushCase.PretendsLauncher());
	}
}
