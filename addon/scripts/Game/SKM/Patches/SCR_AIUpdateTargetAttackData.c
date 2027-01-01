//! 見えている敵を撃つ行動の、撃ち方の選び方。自分のそばの茂み越しに、敵を最後に見た場所を撃てるようにする。
//! 装填を待つ砲手には、撃とうとさせない。攻撃の途中で砲を替えたら、替えた砲に合う撃ち方をさせる。
//! 固まっている歩兵を主砲で撃つ間は、1発ごとに狙い直させ、隠れた後も少しの間は撃たせる
modded class SCR_AIUpdateTargetAttackData
{
	// 撃つのをやめたと、本体の撃つ処理が気づく長さ
	protected static const float SKM_REAIM_MS = 300;

	protected BaseWeaponComponent m_SKM_Replacement;
	protected int m_iSKM_CrowdAmmo = -1;
	protected float m_fSKM_ReaimUntilMs;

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
		if (fires && (m_CombatComponent.SKM_IsWaitingForReload() || m_CombatComponent.SKM_IsUnsafeToFire() || SKM_MustReaim()))
			return FIRE_TREE_LOOK;

		if (tree == FIRE_TREE_LOOK && !visible && weaponReady && SKM_MayFireAtHiddenCrowd(target, fireRate))
			return FIRE_TREE_SUPPRESSIVE;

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
	// 本体は、隠れた敵を撃つのを、脅威が低いと2秒でやめる。次の弾まで6秒かかる主砲では、1発も撃てない (1.9.0.42、2027-01-01)
	protected bool SKM_MayFireAtHiddenCrowd(BaseTarget target, out float fireRate)
	{
		if (!target || m_CombatComponent.SKM_GetCrowdRange() <= 0 || SKM_MustReaim())
			return false;

		if (m_CombatComponent.GetCombatMode() == EAIGroupCombatMode.HOLD_FIRE || m_PerceptionComponent.GetFriendlyInLineOfFire())
			return false;

		fireRate = 1;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	// 本体は、狙いのずれを、数発ごとに1回だけ決める。1発に6秒かかる主砲では、外れた所を、20秒ほど撃ち続けた
	// (Mod の M1A1。1.9.0.42、2027-01-01)。1発ごとに、狙い直させる
	protected bool SKM_MustReaim()
	{
		if (m_CombatComponent.SKM_GetCrowdRange() <= 0)
		{
			m_iSKM_CrowdAmmo = -1;
			return false;
		}

		BaseWeaponComponent gun;
		int muzzle;
		m_CombatComponent.GetSelectedWeapon(gun, muzzle);
		if (!gun || !gun.GetCurrentMagazine())
			return false;

		float nowMs = GetGame().GetWorld().GetWorldTime();
		int ammo = gun.GetCurrentMagazine().GetAmmoCount();
		if (ammo < m_iSKM_CrowdAmmo)
			m_fSKM_ReaimUntilMs = nowMs + SKM_REAIM_MS;

		m_iSKM_CrowdAmmo = ammo;
		return nowMs < m_fSKM_ReaimUntilMs;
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
