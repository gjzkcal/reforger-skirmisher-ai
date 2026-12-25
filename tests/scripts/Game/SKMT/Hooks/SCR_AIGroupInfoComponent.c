//! 手りゅう弾のケースの分隊では、いつも「今は投げない」と答える。本体は、撃つ相手と武器を選ぶときに、この答えなら、除く武器の種類の一覧を使う。
//! 何を除くかは、SCR_AICombatComponent の書き換えが決める
modded class SCR_AIGroupInfoComponent
{
	//------------------------------------------------------------------------------------------------
	override bool IsGrenadeThrowAllowed(AIAgent soldierAgent)
	{
		SKMT_GrenadeCase grenadeCase = SKMT_GrenadeCase.Cast(SKMT_Runner.GetCurrentCase());
		if (grenadeCase && grenadeCase.LimitsWeapons(soldierAgent))
			return false;

		return super.IsGrenadeThrowAllowed(soldierAgent);
	}
}
