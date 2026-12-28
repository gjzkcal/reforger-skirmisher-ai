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

		// すでに選んだ兵士は、投げている途中かもしれないので、止めない
		SCR_AICombatComponent combat = soldier.m_UtilityComponent.m_CombatComponent;
		return combat.GetSelectedWeaponType() == EWeaponType.WT_FRAGGRENADE || !combat.SKM_UsesOwnBush();
	}
}
