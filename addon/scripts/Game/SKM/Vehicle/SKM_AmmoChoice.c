//! 車両の砲手に、相手の装甲に合った弾の砲を選ばせる。砲手1人に1つ
// 本体は、弾の種類ごとに決まった優先度で選び、相手の装甲も、弾の炸薬も見ない。装甲のない車両にも徹甲弾を撃ち、弾が尽きると、
// 装甲車両に榴弾を撃っていた (1.9.0.42、2026-12-31)。
// 替えるのは、同じ砲塔の、弾の種類ごとに分かれた砲の間だけ。確かめた車両では、すぐに替わる。1つの砲の弾倉を入れ替えると、
// 装填に 35秒かかる車両があり、撃てない時間が延びる
class SKM_AmmoChoice
{
	// 相手や自分の向きが少し変わるたびに、砲を行き来させない
	protected static const float KEEP_MS = 5000;
	// 抜ける所が、いちばん抜ける弾のこの割合より多ければ、抜ける弾とみる。装甲の薄い所が1か所あるだけの弾を、抜けるとは見ない
	protected static const float MIN_OPEN = 0.5;
	protected static const int HARMLESS = EAmmoType.SMOKE | EAmmoType.ILLUMINATION | EAmmoType.TRAINING;

	protected BaseTarget m_Target;
	protected BaseWeaponComponent m_Plain;
	protected BaseWeaponComponent m_Better;
	protected float m_fChosenMs;
	protected bool m_bChosenLoaded;
	// 見えている間に、最後に選んだときの、相手から見た自分の位置と、相手の壊れた部品。見えない間は、今の向きも壊れ具合も分からない
	protected bool m_bSeen;
	protected vector m_vShooterLocal;
	protected ref set<string> m_aBroken = new set<string>();

	protected ref array<BaseWeaponComponent> m_aGuns = {};
	protected ref array<ref SKM_ShellPower> m_aPowers = {};
	protected ref array<SKM_ArmorHit> m_aOpen = {};

	//------------------------------------------------------------------------------------------------
	//! 戦車砲も、種類は機関砲と同じ (1.9.0.42、2026-12-30)
	static bool IsCannon(BaseWeaponComponent weapon)
	{
		return weapon && weapon.GetWeaponType() == EWeaponType.WT_AUTOCANNON;
	}

	//------------------------------------------------------------------------------------------------
	//! 煙幕の発射機にも、武器の種類が機関砲で、煙を散らす炸薬のあるものがある (LAV-25。1.9.0.42、2026-12-31)。炸薬の量だけでは、
	//! 榴弾と見分けられない
	static bool IsHarmful(notnull BaseMagazineComponent magazine)
	{
		MagazineUIInfo info = MagazineUIInfo.Cast(magazine.GetUIInfo());
		return !info || !(info.GetAmmoTypeFlags() & HARMLESS);
	}

	//------------------------------------------------------------------------------------------------
	//! 本体が目標と武器を見直すたびに呼ぶ
	//! \param isVisible 砲手から、今、相手が見えているか
	//! \param plain 本体が選んだ武器
	void Update(float nowMs, notnull IEntity shooter, BaseTarget target, bool isVisible, BaseWeaponComponent plain)
	{
		TurretControllerComponent turret;
		if (target && target.GetTargetEntity() && IsCannon(plain) && Replication.IsServer() && SKM_Settings.Get().m_bVehicle)
			turret = SKM_AimSpread.GetTurret(shooter);

		if (!turret)
		{
			Forget();
			return;
		}

		if (target != m_Target)
			m_bSeen = false;

		// 選んだ時から空の砲では、待っても変わらないので、急がない
		bool ranOut = m_bChosenLoaded && !IsLoaded(GetBetterOr(plain));
		bool isSame = target == m_Target && plain == m_Plain;
		// 見えるまで、装甲車両への弾は選べていない。見えたら、待たずに選ぶ
		bool isFirstSeen = isVisible && !m_bSeen;
		if (isSame && !ranOut && !isFirstSeen && nowMs - m_fChosenMs < KEEP_MS)
			return;

		if (isVisible)
			Look(shooter, target);

		m_Target = target;
		m_Plain = plain;
		m_fChosenMs = nowMs;
		m_Better = null;
		BaseWeaponComponent best = Choose(turret, target, plain);
		if (best != plain)
			m_Better = best;

		m_bChosenLoaded = IsLoaded(best);
	}

	//------------------------------------------------------------------------------------------------
	protected void Look(notnull IEntity shooter, notnull BaseTarget target)
	{
		m_bSeen = true;
		m_aBroken.Clear();
		Vehicle vehicle = Vehicle.Cast(target.GetTargetEntity());
		if (!vehicle)
			return;

		m_vShooterLocal = vehicle.CoordToLocal(shooter.GetOrigin());
		SKM_WeakSpotAim.GetBroken(vehicle, m_aBroken);
	}

	//------------------------------------------------------------------------------------------------
	//! \param plain 本体が選んだ武器
	//! \return 代わりに使う砲。本体のままでよければ null
	BaseWeaponComponent GetBetter(notnull BaseWeaponComponent plain)
	{
		if (plain != m_Plain)
			return null;

		return m_Better;
	}

	//------------------------------------------------------------------------------------------------
	protected BaseWeaponComponent GetBetterOr(notnull BaseWeaponComponent plain)
	{
		if (m_Better)
			return m_Better;

		return plain;
	}

	//------------------------------------------------------------------------------------------------
	protected void Forget()
	{
		m_Target = null;
		m_Plain = null;
		m_Better = null;
		m_bSeen = false;
	}

	//------------------------------------------------------------------------------------------------
	protected BaseWeaponComponent Choose(notnull TurretControllerComponent turret, notnull BaseTarget target, notnull BaseWeaponComponent plain)
	{
		CollectGuns(turret, plain);
		// 本体が選んだ砲の弾が読めなければ、ほかの弾が良いとも言えない
		if (m_aGuns.Count() < 2 || !m_aGuns.Contains(plain))
			return plain;

		EAIUnitType type = target.GetUnitType();
		if (type == EAIUnitType.UnitType_Infantry || type == EAIUnitType.UnitType_VehicleUnarmored)
			return m_aGuns[Pick(m_aPowers, null, m_aGuns.Find(plain), !IsLoaded(plain))];

		Vehicle vehicle = Vehicle.Cast(target.GetTargetEntity());
		if (!vehicle || !m_bSeen || !SKM_ArmorMaps.IsArmoredType(type))
			return plain;

		SKM_ArmorMap armor = SKM_ArmorMaps.Find(vehicle);
		if (!armor || !armor.IsUsable())
			return plain;

		array<int> opens = {};
		CountOpen(armor, opens);
		return m_aGuns[Pick(m_aPowers, opens, m_aGuns.Find(plain), !IsLoaded(plain))];
	}

	//------------------------------------------------------------------------------------------------
	//! 同じ砲塔の、弾が入っていて、その弾の設定が読める砲を集める
	protected void CollectGuns(notnull TurretControllerComponent turret, notnull BaseWeaponComponent plain)
	{
		m_aGuns.Clear();
		m_aPowers.Clear();
		array<BaseWeaponComponent> guns = {};
		turret.GetWeaponManager().GetWeapons(guns);
		foreach (BaseWeaponComponent slot : guns)
		{
			AddGun(GetGun(slot), plain);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void AddGun(BaseWeaponComponent gun, notnull BaseWeaponComponent plain)
	{
		if (!IsCannon(gun) || !gun.GetCurrentMagazine() || !IsHarmful(gun.GetCurrentMagazine()) || (gun != plain && !IsLoaded(gun)))
			return;

		SKM_ShellPower power = ReadPower(gun);
		if (!power.IsKnown() && power.m_fTnt <= 0)
			return;

		m_aGuns.Insert(gun);
		m_aPowers.Insert(power);
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_ShellPower ReadPower(notnull BaseWeaponComponent gun)
	{
		return SKM_ShellPower.OfMagazine(gun.GetCurrentMagazine());
	}

	//------------------------------------------------------------------------------------------------
	// 砲塔から得られるのは、武器を付ける場所。本体の選んだ武器は、そこに付いた武器のほうを指す (1.9.0.42、2026-12-31)
	protected BaseWeaponComponent GetGun(notnull BaseWeaponComponent weapon)
	{
		WeaponSlotComponent slot = WeaponSlotComponent.Cast(weapon);
		if (!slot)
			return weapon;

		if (!slot.GetWeaponEntity())
			return null;

		return BaseWeaponComponent.Cast(slot.GetWeaponEntity().FindComponent(BaseWeaponComponent));
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsLoaded(notnull BaseWeaponComponent gun)
	{
		array<BaseMuzzleComponent> muzzles = {};
		gun.GetMuzzlesList(muzzles);
		return !muzzles.IsEmpty() && SKM_ReloadHold.IsLoaded(muzzles[0]);
	}

	//------------------------------------------------------------------------------------------------
	//! 撃つ側の向きから、それぞれの弾が、装甲を抜けて、まだ壊れていない部品に届く所の数
	protected void CountOpen(notnull SKM_ArmorMap armor, notnull array<int> outCounts)
	{
		foreach (SKM_ShellPower power : m_aPowers)
		{
			armor.GetOpen(m_vShooterLocal, power, m_aBroken, m_aOpen);
			outCounts.Insert(m_aOpen.Count());
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 抜ける弾のうち、炸薬がいちばん多い弾。どれも抜けなければ、貫通力がいちばん高い弾。差がなければ、本体が選んだ弾のままにする
	//! \param opens 弾ごとの、装甲を抜ける所の数。装甲のない相手なら null
	//! \param plain 本体が選んだ弾
	//! \param isPlainEmpty 本体が選んだ砲が、装填を待っているか。抜ける弾の入った砲があれば、待たずに、そちらを撃つ
	//! \return powers の中の位置
	protected static int Pick(notnull array<ref SKM_ShellPower> powers, array<int> opens, int plain, bool isPlainEmpty)
	{
		int mostOpen;
		if (opens)
		{
			foreach (int open : opens)
			{
				mostOpen = Math.Max(mostOpen, open);
			}
		}

		int best = plain;
		foreach (int i, SKM_ShellPower power : powers)
		{
			if (i == plain)
				continue;

			if (opens && mostOpen == 0)
			{
				if (power.GetReach() > powers[best].GetReach())
					best = i;

				continue;
			}

			if (!IsThrough(opens, i, mostOpen))
				continue;

			bool isBestWaiting = isPlainEmpty && best == plain;
			if (isBestWaiting || !IsThrough(opens, best, mostOpen) || power.m_fTnt > powers[best].m_fTnt)
				best = i;
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsThrough(array<int> opens, int index, int mostOpen)
	{
		return !opens || opens[index] > mostOpen * MIN_OPEN;
	}
}
