//! 車両の砲手に、相手の装甲に合った弾の砲を選ばせる。砲手1人に1つ
// 本体は、弾の種類ごとに決まった優先度で選び、相手の装甲も、弾の炸薬も見ない。装甲のない車両にも徹甲弾を撃ち、弾が尽きると、
// 装甲車両に榴弾を撃っていた。ミサイルのある車両では、機関砲で足りる相手にも、先にミサイルを撃っていた (1.9.0.42、2026-12-31)。
// 替える先は、同じ砲塔の別の砲だけ。確かめた車両では、すぐに替わる。1つの砲の弾倉を入れ替えると、
// 装填に 35秒かかる車両があり、撃てない時間が延びる
class SKM_AmmoChoice
{
	// 相手や自分の向きが少し変わるたびに、砲を行き来させない
	protected static const float KEEP_MS = 5000;
	// 抜ける所が、いちばん抜ける弾のこの割合より多ければ、抜ける弾とみる。装甲の薄い所が1か所あるだけの弾を、抜けるとは見ない
	protected static const float MIN_OPEN = 0.5;
	// 貫通力 1 mm を、炸薬 1 g の何倍の価値とみるか。約 18 より小さいと、戦車砲で、成形炸薬弾で足りる装甲車両に、徹甲弾を使ってしまう
	protected static const float REACH_WEIGHT = 30;
	// 値を読めないミサイルの、貫通力 (mm) と炸薬 (g)。どの装甲も抜け、いちばん惜しい弾とみれば、機関砲で十分に足りる相手にだけ、機関砲に替わる
	protected static const float UNREADABLE_REACH = 100000;
	protected static const float UNREADABLE_TNT = 1;
	protected static const int HARMLESS = EAmmoType.SMOKE | EAmmoType.ILLUMINATION | EAmmoType.TRAINING;

	protected IEntity m_Shooter;
	protected BaseTarget m_Target;
	protected BaseWeaponComponent m_Plain;
	protected BaseWeaponComponent m_Better;
	protected float m_fChosenMs;
	protected bool m_bChosenLoaded;
	// 装甲の表がまだなくて、本体の弾のままにしたか
	protected bool m_bWaitsForArmor;
	// 主砲のほかに撃てる武器がなく、撃つと味方を傷つけるおそれがあるか
	protected bool m_bUnsafe;
	// 固まっている歩兵を主砲で撃つときの、弾の爆発の範囲 (m)。そうでなければ 0
	protected float m_fCrowdRange;
	// 見えている間に、最後に選んだときの、相手から見た自分の位置と、相手の壊れた部品。見えない間は、今の向きも壊れ具合も分からない
	protected bool m_bSeen;
	protected bool m_bVisible;
	protected vector m_vShooterLocal;
	protected ref set<string> m_aBroken = new set<string>();

	protected ref array<BaseWeaponComponent> m_aGuns = {};
	protected ref array<ref SKM_ShellPower> m_aPowers = {};
	protected ref array<SKM_ArmorHit> m_aOpen = {};
	protected ref SKM_CrowdFire m_CrowdFire = new SKM_CrowdFire();
	protected ref SKM_CrowdAim m_CrowdAim = new SKM_CrowdAim();

	//------------------------------------------------------------------------------------------------
	//! 戦車砲も、種類は機関砲と同じ (1.9.0.42、2026-12-30)
	static bool IsCannon(BaseWeaponComponent weapon)
	{
		return weapon && weapon.GetWeaponType() == EWeaponType.WT_AUTOCANNON;
	}

	//------------------------------------------------------------------------------------------------
	//! 選び直してよい武器か
	static bool CanReplace(BaseWeaponComponent weapon)
	{
		return IsCannon(weapon) || weapon && weapon.GetWeaponType() == EWeaponType.WT_ROCKETLAUNCHER;
	}

	//------------------------------------------------------------------------------------------------
	//! \return その相手に、選び直してよい武器か
	static bool CanReplaceFor(notnull BaseTarget target, BaseWeaponComponent weapon)
	{
		return CanReplace(weapon) || IsGunForCrowd(target, weapon);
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
		if (target && target.GetTargetEntity() && CanReplaceFor(target, plain) && Replication.IsServer() && SKM_Settings.Get().m_bVehicle)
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
		if (isSame && !ranOut && !isFirstSeen && !IsArmorReady(target) && !IsGunForCrowd(target, plain) && !WasForCrowd() && nowMs - m_fChosenMs < KEEP_MS)
			return;

		if (isVisible)
			Look(shooter, target);

		m_bVisible = isVisible;
		m_Shooter = shooter;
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
	// 歩兵は動き、味方も近づくので、主砲を撃つかは、待たずに見直す
	protected static bool IsGunForCrowd(notnull BaseTarget target, BaseWeaponComponent plain)
	{
		return SKM_CrowdFire.IsOnFoot(target) && (IsMachineGun(plain) || SKM_CrowdFire.IsMainGun(plain));
	}

	//------------------------------------------------------------------------------------------------
	// 歩兵が車両に乗ったら、歩兵として決めたことを、残さない
	protected bool WasForCrowd()
	{
		return m_fCrowdRange > 0 || m_bUnsafe;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsMachineGun(BaseWeaponComponent weapon)
	{
		return weapon && weapon.GetWeaponType() == EWeaponType.WT_MACHINEGUN;
	}

	//------------------------------------------------------------------------------------------------
	// 待つ間に、本体が選んだミサイルを撃つので、表ができたら、待たずに選ぶ
	protected bool IsArmorReady(notnull BaseTarget target)
	{
		if (!m_bWaitsForArmor)
			return false;

		Vehicle vehicle = Vehicle.Cast(target.GetTargetEntity());
		return vehicle && SKM_ArmorMaps.Find(vehicle);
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
		m_bWaitsForArmor = false;
		m_bUnsafe = false;
		m_fCrowdRange = 0;
	}

	//------------------------------------------------------------------------------------------------
	protected BaseWeaponComponent Choose(notnull TurretControllerComponent turret, notnull BaseTarget target, notnull BaseWeaponComponent plain)
	{
		m_bWaitsForArmor = false;
		m_bUnsafe = false;
		m_fCrowdRange = 0;
		bool isForCrowd = IsGunForCrowd(target, plain);
		if (isForCrowd && !HasMainGun(turret))
			return plain;

		CollectGuns(turret, plain);
		if (isForCrowd)
			return ChooseForCrowd(turret, target, plain);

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
		m_bWaitsForArmor = !armor;
		if (!armor || !armor.IsUsable())
			return plain;

		array<int> opens = {};
		CountOpen(armor, opens);
		return m_aGuns[Pick(m_aPowers, opens, m_aGuns.Find(plain), !IsLoaded(plain))];
	}

	//------------------------------------------------------------------------------------------------
	//! 固まっている歩兵には主砲、そうでなければ機関銃
	protected BaseWeaponComponent ChooseForCrowd(notnull TurretControllerComponent turret, notnull BaseTarget target, notnull BaseWeaponComponent plain)
	{
		int best = -1;
		foreach (int i, BaseWeaponComponent gun : m_aGuns)
		{
			if (!SKM_CrowdFire.IsMainGun(gun) || m_aPowers[i].m_fTnt <= 0 || !IsLoaded(gun) || !SKM_CrowdFire.HasSpare(gun))
				continue;

			if (best < 0 || IsBetter(m_aPowers[i], m_aPowers[best], true))
				best = i;
		}

		// 狙う所を決められないまま隠れた敵を撃つと、本体のとおり、横に散らして撃ってしまう
		bool canAim = m_bVisible || m_CrowdAim.CanFireAtHidden();
		if (best >= 0 && canAim && m_CrowdFire.ShouldFire(m_Shooter, target, m_aPowers[best]))
		{
			m_fCrowdRange = m_aPowers[best].GetBlastRange();
			return m_aGuns[best];
		}

		if (IsMachineGun(plain))
			return plain;

		BaseWeaponComponent machineGun = FindMachineGun(turret);
		if (machineGun)
			return machineGun;

		m_bUnsafe = !plain.GetCurrentMagazine() || !m_CrowdFire.IsSafe(m_Shooter, target, ReadPower(plain));
		return plain;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool HasMainGun(notnull TurretControllerComponent turret)
	{
		array<BaseWeaponComponent> slots = {};
		turret.GetWeaponManager().GetWeapons(slots);
		foreach (BaseWeaponComponent slot : slots)
		{
			if (SKM_CrowdFire.IsMainGun(GetGun(slot)))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! \return 同じ砲塔の、弾の入った機関銃。なければ null
	static BaseWeaponComponent FindMachineGun(notnull TurretControllerComponent turret)
	{
		array<BaseWeaponComponent> slots = {};
		turret.GetWeaponManager().GetWeapons(slots);
		foreach (BaseWeaponComponent slot : slots)
		{
			BaseWeaponComponent gun = GetGun(slot);
			if (IsMachineGun(gun) && IsLoaded(gun))
				return gun;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! \return 固まっている歩兵を主砲で撃つときの、弾の爆発の範囲 (m)。そうでなければ 0
	float GetCrowdRange()
	{
		return m_fCrowdRange;
	}

	//------------------------------------------------------------------------------------------------
	SKM_CrowdAim GetCrowdAim()
	{
		return m_CrowdAim;
	}

	//------------------------------------------------------------------------------------------------
	//! 今の相手を撃つと、味方を傷つけるおそれがあるか
	bool IsUnsafe()
	{
		return m_bUnsafe;
	}

	//------------------------------------------------------------------------------------------------
	//! 同じ砲塔の、弾が入っていて、その弾の設定が読める砲と、本体が選んだミサイルを集める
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
	// 本体が選んでいないミサイルには、替えない。近すぎるなど、本体が避けた理由があるかもしれない
	protected void AddGun(BaseWeaponComponent gun, notnull BaseWeaponComponent plain)
	{
		if (!IsCannon(gun) && (!gun || gun != plain) || !gun.GetCurrentMagazine() || !IsHarmful(gun.GetCurrentMagazine()) || (gun != plain && !IsLoaded(gun)))
			return;

		SKM_ShellPower power = ReadPower(gun);
		if (!power.IsKnown() && power.m_fTnt <= 0)
		{
			if (IsCannon(gun))
				return;

			power = MakeUnreadableMissile();
		}

		m_aGuns.Insert(gun);
		m_aPowers.Insert(power);
	}

	//------------------------------------------------------------------------------------------------
	protected static SKM_ShellPower MakeUnreadableMissile()
	{
		SKM_ShellPower power = new SKM_ShellPower();
		power.m_fChemical = UNREADABLE_REACH;
		power.m_fTnt = UNREADABLE_TNT;
		return power;
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_ShellPower ReadPower(notnull BaseWeaponComponent gun)
	{
		return SKM_ShellPower.OfMagazine(gun.GetCurrentMagazine());
	}

	//------------------------------------------------------------------------------------------------
	// 砲塔から得られるのは、武器を付ける場所。本体の選んだ武器は、そこに付いた武器のほうを指す (1.9.0.42、2026-12-31)
	protected static BaseWeaponComponent GetGun(notnull BaseWeaponComponent weapon)
	{
		WeaponSlotComponent slot = WeaponSlotComponent.Cast(weapon);
		if (!slot)
			return weapon;

		if (!slot.GetWeaponEntity())
			return null;

		return BaseWeaponComponent.Cast(slot.GetWeaponEntity().FindComponent(BaseWeaponComponent));
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsLoaded(notnull BaseWeaponComponent gun)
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
	//! 足りる弾のうち、いちばん弱い弾。強い弾は、それでなければ倒せない相手に残す。どれも抜けなければ、貫通力がいちばん高い弾。
	//! 差がなければ、本体が選んだ弾のままにする
	//! \param opens 弾ごとの、装甲を抜ける所の数。装甲のない相手なら null
	//! \param plain 本体が選んだ弾
	//! \param isPlainEmpty 本体が選んだ砲が、装填を待っているか。足りる弾の入った砲があれば、待たずに、そちらを撃つ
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
			if (isBestWaiting || !IsThrough(opens, best, mostOpen) || IsBetter(power, powers[best], !opens))
				best = i;
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsThrough(array<int> opens, int index, int mostOpen)
	{
		return !opens || opens[index] > mostOpen * MIN_OPEN;
	}

	//------------------------------------------------------------------------------------------------
	//! どちらも相手に効くときに、使うのが惜しくない弾か
	//! \param isSoft 相手に装甲がないか。どの弾でも抜けるので、破片の出る、炸薬のある弾を先にする
	protected static bool IsBetter(notnull SKM_ShellPower power, notnull SKM_ShellPower other, bool isSoft)
	{
		bool explodes = power.m_fTnt > 0;
		if (isSoft && explodes != (other.m_fTnt > 0))
			return explodes;

		return GetWorth(power) < GetWorth(other);
	}

	//------------------------------------------------------------------------------------------------
	protected static float GetWorth(notnull SKM_ShellPower power)
	{
		return power.GetReach() * REACH_WEIGHT + power.m_fTnt;
	}
}
