//! 分隊の情報。自分の茂み越しに敵を相手にしている兵士には、手りゅう弾を選ばせない
modded class SCR_AIGroupInfoComponent
{
	//------------------------------------------------------------------------------------------------
	// 投げた手りゅう弾が、目の前の枝葉に当たって、自分のそばに落ちるおそれがある。武器を選ぶ処理の中には、口がない
	override bool IsGrenadeThrowAllowed(AIAgent soldierAgent)
	{
		if (!super.IsGrenadeThrowAllowed(soldierAgent))
			return false;

		SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(soldierAgent);
		if (!soldier || !soldier.m_UtilityComponent || !soldier.m_UtilityComponent.m_CombatComponent)
			return true;

		return !soldier.m_UtilityComponent.m_CombatComponent.SKM_UsesOwnBush() || SKM_HoldsGrenade(soldier);
	}

	//------------------------------------------------------------------------------------------------
	// 手に持った後は、投げている途中かもしれないので、止めない。選んだ武器で見ると、投げ終えて目標がなくなった後も、手りゅう弾のまま残る
	protected bool SKM_HoldsGrenade(notnull SCR_ChimeraAIAgent soldier)
	{
		IEntity body = soldier.GetControlledEntity();
		if (!body)
			return false;

		BaseWeaponManagerComponent weapons = BaseWeaponManagerComponent.Cast(body.FindComponent(BaseWeaponManagerComponent));
		return weapons && weapons.GetCurrentWeapon() && weapons.GetCurrentWeapon().GetWeaponType() == EWeaponType.WT_FRAGGRENADE;
	}
}
