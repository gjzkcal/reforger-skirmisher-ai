//! 選んだ場所を、ケースに伝える。弾が見えない間や、弾倉が替わった後の動きを見るケースでは、弾を隠すか替える
modded class SKM_WeakSpotAim
{
	protected ref array<vector> m_aSKMT_Points;

	//------------------------------------------------------------------------------------------------
	override bool Find(notnull IEntity shooter, BaseTarget target, notnull AimPoint point, float spread, out vector outPos)
	{
		SKMT_WeakSpotCase spotCase = SKMT_WeakSpotCase.Cast(SKMT_Runner.GetCurrentCase());
		// 別の相手や武器から、替わってきたところに見せる
		if (spotCase && spotCase.TakesNewTarget(shooter))
			m_Target = null;

		if (spotCase && spotCase.TakesNewWeapon(shooter))
			m_Weapon = null;

		if (spotCase && spotCase.TakesNewMagazine(shooter))
			m_Magazine = null;

		if (spotCase && (spotCase.TakesSecondSpot(shooter) || spotCase.TakesBroken(shooter)))
			m_fChosenMs = -1;

		// 砲塔が回って、席が動いたところに見せる。初めは、選び直しを待たずに付いて行くかを、次は、選び直すときに同じ高さを保つかを見る。
		// いちばん良い高さや、最初の高さを選び直しただけでないと分かるように、高い所を狙っていたことにする
		if (spotCase && m_Spot && spotCase.TakesMovedSeat(shooter))
		{
			m_Spot.m_vLocal = m_Spot.m_vLocal + Vector(0, 0, SKMT_WeakSpotCase.SEAT_MOVED_M);
			m_fChosenMs = GetGame().GetWorld().GetWorldTime();
			if (spotCase.WantsSeatChosen())
			{
				m_Spot.m_sZone = SKMT_WeakSpotCase.HIGH_SEAT;
				m_fChosenMs = -1;
			}
		}

		bool moved = super.Find(shooter, target, point, spread, outPos);
		if (spotCase)
		{
			spotCase.NoteAim(shooter, target, point, spread, moved, outPos, m_sFirstAmmo, m_Power);
			if (moved)
				spotCase.NoteZone(shooter, m_Spot.m_sZone);
		}

		return moved;
	}

	//------------------------------------------------------------------------------------------------
	override protected ResourceName GetAmmo(notnull BaseMagazineComponent magazine, int index)
	{
		SKMT_WeakSpotCase spotCase = SKMT_WeakSpotCase.Cast(SKMT_Runner.GetCurrentCase());
		if (spotCase && spotCase.HidesAmmo())
			return ResourceName.Empty;

		if (spotCase && spotCase.GetLentAmmo(index) != ResourceName.Empty)
			return spotCase.GetLentAmmo(index);

		return super.GetAmmo(magazine, index);
	}

	//------------------------------------------------------------------------------------------------
	override protected BaseMagazineComponent GetMagazine(notnull TurretControllerComponent turret)
	{
		BaseMagazineComponent magazine = super.GetMagazine(turret);
		// 見ている間に、本当に弾倉を撃ち切ると、弾が見えないはずのない段階で見えなくなる
		SKMT_WeakSpotCase spotCase = SKMT_WeakSpotCase.Cast(SKMT_Runner.GetCurrentCase());
		if (!magazine && spotCase && spotCase.IsStaged())
			return m_Magazine;

		return magazine;
	}

	//------------------------------------------------------------------------------------------------
	override protected SKM_ArmorHit Choose(notnull Vehicle vehicle, notnull TurretControllerComponent turret, notnull SKM_ShellPower power, EAimPointType type, float spread)
	{
		SKM_ArmorHit chosen = super.Choose(vehicle, turret, power, type, spread);
		SKMT_WeakSpotCase spotCase = SKMT_WeakSpotCase.Cast(SKMT_Runner.GetCurrentCase());
		if (!spotCase || !spotCase.IsGun(turret))
			return chosen;

		spotCase.NoteChoose();
		foreach (SKM_ArmorHit hit : m_aOpen)
		{
			spotCase.NoteOpen(hit.m_sZone);
		}

		if (!chosen || !spotCase.WantsSecondSpot())
			return chosen;

		// 2番目より後の場所を選んでいたことにして、いちばん良い場所へ戻さないかを見る
		m_Spot = null;
		SKM_ArmorHit best = super.Choose(vehicle, turret, power, type, spread);
		int first;
		array<ref SKM_ArmorHit> spots = {};
		foreach (SKM_ArmorHit spot : m_aSpots)
		{
			spots.Insert(spot);
			// これより前の場所は、今の位置からは撃てない
			if (spot == best)
				first = spots.Count();
		}

		for (int i = first, count = spots.Count(); i < count; i++)
		{
			m_Spot = spots[i];
			if (super.Choose(vehicle, turret, power, type, spread) == spots[i])
			{
				spotCase.NoteSecondSpot(i, SKMT_IsAverage(vehicle, turret, spots[i]));
				return spots[i];
			}
		}

		spotCase.NoteSecondSpot(-1, false);
		return chosen;
	}

	//------------------------------------------------------------------------------------------------
	//! 本体の点が2つあり、片方が部品から遠ければ、点が1つのときの半分になるか
	protected bool SKMT_IsAverage(notnull Vehicle vehicle, notnull TurretControllerComponent turret, notnull SKM_ArmorHit spot)
	{
		vector shooterLocal = vehicle.CoordToLocal(turret.GetOwner().GetOrigin());
		m_aSKMT_Points = {vehicle.CoordToParent(spot.m_vLocal)};
		float one = GetPlainValue(vehicle, EAimPointType.NORMAL, shooterLocal, 0.5);
		m_aSKMT_Points.Insert(vehicle.CoordToParent(spot.m_vLocal + Vector(0, 50, 0)));
		float two = GetPlainValue(vehicle, EAimPointType.NORMAL, shooterLocal, 0.5);
		m_aSKMT_Points = null;
		return one > 0 && Math.AbsFloat(two / one - 0.5) < 0.01;
	}

	//------------------------------------------------------------------------------------------------
	override protected void GetPlainPoints(notnull Vehicle vehicle, EAimPointType type, notnull array<vector> outPoints)
	{
		if (m_aSKMT_Points)
			outPoints.Copy(m_aSKMT_Points);
		else
			super.GetPlainPoints(vehicle, type, outPoints);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool IsOpen(vector from, notnull SKM_ArmorHit spot, notnull Vehicle vehicle, notnull array<IEntity> own, notnull SKM_ShellPower power)
	{
		SKMT_WeakSpotCase spotCase = SKMT_WeakSpotCase.Cast(SKMT_Runner.GetCurrentCase());
		if (spotCase && spotCase.HidesZone(spot.m_sZone))
			return false;

		return super.IsOpen(from, spot, vehicle, own, power);
	}

	//------------------------------------------------------------------------------------------------
	//! \param open 選び直すときに、抜ける所として見つかったもの
	SKM_ArmorHit SKMT_Follow(SKM_ArmorHit spot, notnull array<ref SKM_ArmorHit> open)
	{
		m_aOpen.Clear();
		foreach (SKM_ArmorHit hit : open)
		{
			m_aOpen.Insert(hit);
		}

		return Follow(spot);
	}

	//------------------------------------------------------------------------------------------------
	bool SKMT_IsOpen(vector from, notnull SKM_ArmorHit spot, notnull Vehicle vehicle, notnull SKM_ShellPower power)
	{
		return IsOpen(from, spot, vehicle, {}, power);
	}

	//------------------------------------------------------------------------------------------------
	void SKMT_GetBroken(notnull Vehicle vehicle, notnull set<string> outBroken)
	{
		GetBroken(vehicle, outBroken);
	}
}
