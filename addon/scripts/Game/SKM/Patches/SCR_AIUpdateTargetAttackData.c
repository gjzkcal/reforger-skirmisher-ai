//! 見えている敵を撃つ行動の、撃ち方の選び方。自分のそばの茂み越しに、敵を最後に見た場所を撃てるようにする
modded class SCR_AIUpdateTargetAttackData
{
	//------------------------------------------------------------------------------------------------
	// 本体は、見えない敵を撃つのを、遮る物が、敵までの半分より向こうにあるときに限る。目の前の壁を撃たないため。
	// 葉は弾を止めないが、自分の茂みも、壁と同じに扱われる (1.9.0.42、2026-12-28)。撃つかの判断は SKM_OwnBushSight
	override int ResolveFireTree(BaseTarget target, bool visible, bool weaponReady, out float fireRate)
	{
		// 目標を選ぶ処理は、0.5秒より間が空くことがある。それだけに任せると、見えている敵を、本体がときどき見失う。見えるかは、この前に決まっているので、効くのは次の回から
		m_CombatComponent.SKM_UpdateOwnBush();
		int tree = super.ResolveFireTree(target, visible, weaponReady, fireRate);
		SKM_OwnBushSight ownBush = m_CombatComponent.SKM_GetOwnBush();
		if (!ownBush)
			return tree;

		bool fires = tree == FIRE_TREE_SINGLE || tree == FIRE_TREE_BURST || tree == FIRE_TREE_SUPPRESSIVE;
		if (fires && ownBush.MustHoldFire(target, m_CombatComponent))
			return FIRE_TREE_LOOK;

		if (tree != FIRE_TREE_LOOK || visible || !weaponReady || !ownBush.MayFireAtLastSeen(target, m_CombatComponent, m_UtilityComponent.m_ThreatSystem.GetThreatMeasure(), fireRate))
			return tree;

		return FIRE_TREE_SUPPRESSIVE;
	}
}
