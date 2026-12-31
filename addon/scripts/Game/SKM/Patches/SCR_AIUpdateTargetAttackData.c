//! 見えている敵を撃つ行動の、撃ち方の選び方。自分のそばの茂み越しに、敵を最後に見た場所を撃てるようにする。
//! 装填を待つ砲手には、撃とうとさせない。攻撃の途中で砲を替えたら、替えた砲に合う撃ち方をさせる
modded class SCR_AIUpdateTargetAttackData
{
	protected BaseWeaponComponent m_SKM_Replacement;

	//------------------------------------------------------------------------------------------------
	// 本体は、見えない敵を撃つのを、遮る物が、敵までの半分より向こうにあるときに限る。目の前の壁を撃たないため。
	// 葉は弾を止めないが、自分の茂みも、壁と同じに扱われる (1.9.0.42、2026-12-28)。撃つかの判断は SKM_OwnBushSight
	override int ResolveFireTree(BaseTarget target, bool visible, bool weaponReady, out float fireRate)
	{
		// 目標を選ぶ処理は、0.5秒より間が空くことがある。それだけに任せると、見えている敵を、本体がときどき見失う。見えるかは、この前に決まっているので、効くのは次の回から
		m_CombatComponent.SKM_UpdateOwnBush();
		SKM_RefreshForReplacement(target);
		int tree = super.ResolveFireTree(target, visible, weaponReady, fireRate);
		bool fires = tree == FIRE_TREE_SINGLE || tree == FIRE_TREE_BURST || tree == FIRE_TREE_SUPPRESSIVE;

		// 目標を保つだけだと、砲手は装填の間も撃とうとし続け、弾が入った瞬間に、砲が狙いに戻る前に撃つ。戦車の Mod で、2発目からが、
		// 低く外れた (1.9.0.42、2026-12-30)。砲が戻るまで、見るだけにする
		if (fires && m_CombatComponent.SKM_IsWaitingForReload())
			return FIRE_TREE_LOOK;

		SKM_OwnBushSight ownBush = m_CombatComponent.SKM_GetOwnBush();
		if (!ownBush)
			return tree;

		if (fires && ownBush.MustHoldFire(target, m_CombatComponent))
			return FIRE_TREE_LOOK;

		if (tree != FIRE_TREE_LOOK || visible || !weaponReady || !ownBush.MayFireAtLastSeen(target, m_CombatComponent, m_UtilityComponent.m_ThreatSystem.GetThreatMeasure(), fireRate))
			return tree;

		return FIRE_TREE_SUPPRESSIVE;
	}

	//------------------------------------------------------------------------------------------------
	// 本体は、連射できる武器かと、狙う点の種類を、攻撃の始めに1回だけ決める。途中でミサイルから機関砲に替わると、近い相手にも
	// 1発ずつ撃ち、ミサイルの狙う点を狙い続ける (1.9.0.42、2027-01-01 に、本体のスクリプトで確かめた)
	protected void SKM_RefreshForReplacement(BaseTarget target)
	{
		BaseWeaponComponent replacement = m_CombatComponent.SKM_GetReplacement();
		if (replacement == m_SKM_Replacement)
			return;

		m_SKM_Replacement = replacement;
		BaseWeaponComponent weapon;
		int muzzle;
		m_CombatComponent.GetSelectedWeapon(weapon, muzzle);
		if (weapon)
			m_bWeaponHasBurstOrAuto = WeaponHasBurstOrAutoMode(weapon, muzzle);

		if (!target)
			return;

		EAimPointType first;
		EAimPointType second;
		ResolveAimpointTypes(target, first, second);
		SetVariableOut(PORT_AIMPOINT_TYPE_0, first);
		SetVariableOut(PORT_AIMPOINT_TYPE_1, second);
	}
}
