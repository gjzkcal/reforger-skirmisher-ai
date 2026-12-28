//! 見えている敵を撃つ行動の、撃ち方の選び方。自分のそばの茂み越しに、敵を最後に見た場所を撃てるようにする
modded class SCR_AIUpdateTargetAttackData
{
	//------------------------------------------------------------------------------------------------
	// 本体は、見えない敵を撃つのを、遮る物が、敵までの半分より向こうにあるときに限る。目の前の壁を撃たないため。
	// 葉は弾を止めないが、自分の茂みも、壁と同じに扱われる (1.9.0.42、2026-12-28)。撃つ長さと速さの決め方は、本体に合わせる
	override int ResolveFireTree(BaseTarget target, bool visible, bool weaponReady, out float fireRate)
	{
		// 目標を選ぶ処理は、0.5秒より間が空くことがある。それだけに任せると、見えている敵を、本体がときどき見失う。見えるかは、この前に決まっているので、効くのは次の回から
		m_CombatComponent.SKM_UpdateOwnBush();
		int tree = super.ResolveFireTree(target, visible, weaponReady, fireRate);
		bool isGun = m_CombatComponent.SKM_IsGunSelected();
		// 手りゅう弾は、選ぶ前に止める (SCR_AIGroupInfoComponent)。選んだ後は、投げている途中かもしれないので、止めない
		bool isGrenade = m_CombatComponent.GetSelectedWeaponType() == EWeaponType.WT_FRAGGRENADE;
		if (!isGun && !isGrenade && (tree == FIRE_TREE_SINGLE || tree == FIRE_TREE_BURST) && m_CombatComponent.SKM_SeesThroughOwnBush(target))
			return FIRE_TREE_LOOK;

		if (!isGun || tree != FIRE_TREE_LOOK || visible || !weaponReady || !m_CombatComponent.SKM_CanFireThroughOwnBush(target))
			return tree;

		if (m_CombatComponent.GetCombatMode() == EAIGroupCombatMode.HOLD_FIRE || m_PerceptionComponent.GetFriendlyInLineOfFire())
			return tree;

		float distance = target.GetDistance();
		bool directDamage;
		float minM, maxM;
		m_CombatComponent.GetSelectedWeaponProperties(minM, maxM, directDamage);
		if (distance < minM || distance > maxM)
			return tree;

		float threat = m_UtilityComponent.m_ThreatSystem.GetThreatMeasure();
		EWeaponType weapon = m_CombatComponent.GetSelectedWeaponType();
		if (target.GetTimeSinceSeen() >= SKM_OwnBushSight.GetFireLimitS(weapon, distance, threat))
			return tree;

		fireRate = Math.Max(1, Math.Map(distance, 0, SCR_AICombatComponent.LONG_RANGE_COMBAT_DISTANCE, 2, 1)) * threat;
		return FIRE_TREE_SUPPRESSIVE;
	}
}
