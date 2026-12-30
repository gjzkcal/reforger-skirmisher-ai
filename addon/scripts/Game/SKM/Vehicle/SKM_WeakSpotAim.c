//! 車両の砲手が、装甲車両のどこを撃つかを決める。砲手の、狙う処理1つに1つ
// 本体は、車体の決まった点からくじで選び、装甲の厚さも、相手の向きも見ない。横を向いた相手では、部品のない所を狙う点もあった。
// それでも、点の近くに部品がある向きでは、場所を移しても、部品に当たる弾は増えなかった (1.9.0.42、2026-12-30)
class SKM_WeakSpotAim
{
	// 選んだ場所を使い続ける長さ。相手や自分が動くと、抜けなくなる
	protected static const float REUSE_MS = 2000;
	protected static const int MAX_SPOTS = 4;
	// 表は、近い向きから測ったもの。撃つ前に、実際の向きで確かめたときに、部品がこれより離れていれば、別の場所とみる
	protected static const float SAME_SPOT_M = 0.6;
	protected static const float LINE_BEFORE_M = 1;
	protected static const float LINE_AFTER_M = 0.5;
	// 本体の点より、これだけ当たりやすい場所がなければ、本体の点のままにする。表の見込みは粗い。
	// 本体は、狙うたびに点をくじで選び直すので、同じ種類の点の平均と比べる
	protected static const float MIN_GAIN = 1.5;

	protected IEntity m_Target;
	protected BaseWeaponComponent m_Weapon;
	protected BaseMagazineComponent m_Magazine;
	protected ResourceName m_sFirstAmmo;
	protected ref SKM_ShellPower m_Power;
	protected float m_fChosenMs = -1;
	protected ref SKM_ArmorHit m_Spot;
	protected ref SKM_ArmorLine m_Line = new SKM_ArmorLine();
	protected ref array<SKM_ArmorHit> m_aOpen = {};
	protected ref array<SKM_ArmorHit> m_aSpots = {};
	protected ref SKM_GunnerSeat m_Seat = new SKM_GunnerSeat();

	//------------------------------------------------------------------------------------------------
	//! 狙う場所を選ぶ相手か。歩兵どうしの撃ち合いで、先の計算をさせないために、先に聞く
	static bool IsTarget(BaseTarget target)
	{
		return target && Replication.IsServer() && SKM_Settings.Get().m_bVehicle && Vehicle.Cast(target.GetTargetEntity());
	}

	//------------------------------------------------------------------------------------------------
	//! 狙うたびに呼ぶ。重い確かめは、REUSE_MS ごと
	//! \param point 本体が選んだ、狙う点
	//! \param spread 狙いのずれの標準偏差 (m)
	//! \return point の代わりに狙う場所があるか。outPos は、その今の位置
	bool Find(notnull IEntity shooter, BaseTarget target, notnull AimPoint point, float spread, out vector outPos)
	{
		Vehicle vehicle;
		if (IsTarget(target))
			vehicle = Vehicle.Cast(target.GetTargetEntity());

		TurretControllerComponent turret;
		if (vehicle && SKM_ArmorMaps.IsArmored(vehicle))
			turret = GetTurret(shooter);

		// 相手が替わっても、弾は忘れない。装填の間は、弾が見えない
		if (!turret || vehicle != m_Target)
			ForgetSpot();

		if (!turret)
			return false;

		NoteAmmo(turret);
		if (!m_Power)
			return false;

		m_Target = vehicle;
		float nowMs = GetGame().GetWorld().GetWorldTime();
		if (m_fChosenMs < 0 || nowMs - m_fChosenMs >= REUSE_MS)
		{
			m_fChosenMs = nowMs;
			m_Spot = Choose(vehicle, turret, m_Power, point.GetType(), spread);
		}

		if (!m_Spot)
			return false;

		SKM_SeatHit seat = SKM_SeatHit.Cast(m_Spot);
		if (seat)
			seat.Refresh(vehicle);

		outPos = vehicle.CoordToParent(m_Spot.m_vLocal);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	// 弾帯には、貫通力の違う弾を混ぜられる。1発ごとに決めると、選び直すたびに狙いが行き来するので、弾倉の中の弾を合わせて決める
	protected void NoteAmmo(notnull TurretControllerComponent turret)
	{
		BaseWeaponComponent weapon = turret.GetWeaponManager().GetCurrentWeapon();
		if (weapon != m_Weapon)
		{
			m_Weapon = weapon;
			m_Magazine = null;
			m_Power = null;
		}

		// 装填の間は、弾が見えない。撃っていた弾のつもりで狙い続ける
		BaseMagazineComponent magazine = GetMagazine(turret);
		if (!magazine)
			return;

		// 弾倉を替えずに、中の弾だけを替える砲があっても、気づけるようにする
		ResourceName first = GetAmmo(magazine, 0);
		if (first.IsEmpty() || (magazine == m_Magazine && first == m_sFirstAmmo))
			return;

		m_Magazine = magazine;
		m_sFirstAmmo = first;
		SKM_ShellPower power = ReadPower(magazine);
		// 前の弾で決めた場所は、この弾では抜けないことがあり、場所がないと決めていても、この弾なら抜けることがある
		if (!m_Power || !power.IsSame(m_Power))
			m_fChosenMs = -1;

		m_Power = power;
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_ShellPower ReadPower(notnull BaseMagazineComponent magazine)
	{
		array<ResourceName> rounds = {};
		for (int i = 0, count = magazine.GetMaxAmmoCount(); i < count; i++)
		{
			ResourceName round = GetAmmo(magazine, i);
			if (!round.IsEmpty() && !rounds.Contains(round))
				rounds.Insert(round);
		}

		return SKM_ShellPower.OfAll(rounds);
	}

	//------------------------------------------------------------------------------------------------
	protected void ForgetSpot()
	{
		m_Target = null;
		m_fChosenMs = -1;
		m_Spot = null;
	}

	//------------------------------------------------------------------------------------------------
	//! \param type 本体が選んだ点の種類
	//! \return 狙う場所。なければ null
	protected SKM_ArmorHit Choose(notnull Vehicle vehicle, notnull TurretControllerComponent turret, notnull SKM_ShellPower power, EAimPointType type, float spread)
	{
		SKM_ArmorMap armor = SKM_ArmorMaps.Find(vehicle);
		vector muzzle[4];
		if (!armor || !armor.IsUsable() || !power.IsKnown() || !turret.GetWeaponManager().GetCurrentMuzzleTransform(muzzle))
			return null;

		array<IEntity> own = {};
		for (IEntity part = turret.GetOwner(); part; part = part.GetParent())
		{
			own.Insert(part);
		}

		set<string> broken = new set<string>();
		GetBroken(vehicle, broken);
		vector shooterLocal = vehicle.CoordToLocal(muzzle[3]);
		armor.GetOpen(shooterLocal, power, broken, m_aOpen);
		m_Seat.AddOpen(vehicle, muzzle[3], power, m_aOpen);
		DropHiddenSeats(muzzle[3], vehicle, own, power);
		float plain = GetPlainValue(vehicle, type, shooterLocal, spread);
		// 撃つたびに場所を替えると、砲を振り直す。まだ抜けて、本体の点の平均より良ければ、同じ場所を撃ち続ける
		SKM_ArmorHit kept = Follow(m_Spot);
		if (kept && SKM_ArmorMap.GetValue(kept.m_vLocal, shooterLocal, spread, m_aOpen) > plain && IsOpen(muzzle[3], kept, vehicle, own, power))
			return kept;

		SKM_ArmorMap.GetSpots(m_aOpen, shooterLocal, spread, MAX_SPOTS, m_aSpots);
		foreach (SKM_ArmorHit spot : m_aSpots)
		{
			if (SKM_ArmorMap.GetValue(spot.m_vLocal, shooterLocal, spread, m_aOpen) >= plain * MIN_GAIN && IsOpen(muzzle[3], spot, vehicle, own, power))
				return spot;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! 遮蔽に隠れた高さの席を、候補から外す。残すと、隠れた高さがいちばん良い場所になり、近くにある、見えている高さが、候補に入らない
	protected void DropHiddenSeats(vector from, notnull Vehicle vehicle, notnull array<IEntity> own, notnull SKM_ShellPower power)
	{
		for (int i = m_aOpen.Count() - 1; i >= 0; i--)
		{
			if (m_aOpen[i].m_ePart == SKM_EVehiclePart.GUNNER && !IsOpen(from, m_aOpen[i], vehicle, own, power))
				m_aOpen.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 砲塔が回ると、砲手の席の手前の装甲も変わる。前に選んだ高さを、今の向きで調べ直したものに替える
	//! \return 席に、もう弾が届かなければ null
	protected SKM_ArmorHit Follow(SKM_ArmorHit spot)
	{
		if (!spot || spot.m_ePart != SKM_EVehiclePart.GUNNER)
			return spot;

		foreach (SKM_ArmorHit hit : m_aOpen)
		{
			if (hit.m_ePart == SKM_EVehiclePart.GUNNER && hit.m_sZone == spot.m_sZone)
				return hit;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! もう壊れた部品。煙や、動けなくなった車両から、撃つ側にも分かるものとして扱う
	protected void GetBroken(notnull Vehicle vehicle, notnull set<string> outBroken)
	{
		HitZoneContainerComponent container = HitZoneContainerComponent.Cast(vehicle.FindComponent(HitZoneContainerComponent));
		if (!container)
			return;

		array<HitZone> zones = {};
		container.GetAllHitZonesInHierarchy(zones);
		foreach (HitZone zone : zones)
		{
			// 砲塔に、車体の部品と同じ名前の部品があることがある
			bool onHull = zone.GetHitZoneContainer().GetOwner() == vehicle;
			if (SKM_ArmorLine.GetPart(zone, onHull) != SKM_EVehiclePart.NONE && SKM_ArmorLine.IsBroken(zone))
				outBroken.Insert(zone.GetName());
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 本体の点を狙ったときの、部品か砲手の席への当たりやすさ
	protected float GetPlainValue(notnull Vehicle vehicle, EAimPointType type, vector shooterLocal, float spread)
	{
		array<vector> points = {};
		GetPlainPoints(vehicle, type, points);
		float sum;
		foreach (vector point : points)
		{
			sum += SKM_ArmorMap.GetValue(vehicle.CoordToLocal(point), shooterLocal, spread, m_aOpen);
		}

		return sum / Math.Max(points.Count(), 1);
	}

	//------------------------------------------------------------------------------------------------
	protected void GetPlainPoints(notnull Vehicle vehicle, EAimPointType type, notnull array<vector> outPoints)
	{
		array<ref AimPoint> points = {};
		PerceivableComponent.Cast(vehicle.FindComponent(PerceivableComponent)).GetAimpointsOfType(points, type);
		foreach (AimPoint point : points)
		{
			outPoints.Insert(point.GetPosition());
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 今の位置から撃って、途中の物に遮られず、装甲を抜けて部品に届くか。砲手の席では、遮られないかだけを見る
	//! \param own 撃つ側の車両と砲塔
	protected bool IsOpen(vector from, notnull SKM_ArmorHit spot, notnull Vehicle vehicle, notnull array<IEntity> own, notnull SKM_ShellPower power)
	{
		vector to = vehicle.CoordToParent(spot.m_vLocal);
		vector dir = vector.Direction(from, to).Normalized();
		TraceParam trace = new TraceParam();
		trace.Start = from;
		trace.End = to;
		// 手前に装甲のない部品では、場所が、部品の表面にちょうど乗る。そこで終わる線は、当たらないことがある (1.9.0.42、2026-12-30)
		if (spot.m_ePart != SKM_EVehiclePart.GUNNER)
			trace.End = to + dir * LINE_AFTER_M;

		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		trace.LayerMask = EPhysicsLayerDefs.Projectile;
		trace.ExcludeArray = own;
		float part = GetGame().GetWorld().TraceMove(trace, null);
		// 囲いのない席では、人が座っていないと、何にも当たらずに通り抜ける
		if (part >= 1)
			return spot.m_ePart == SKM_EVehiclePart.GUNNER;

		if (!trace.TraceEnt || !SKM_ArmorLine.IsPartOf(trace.TraceEnt, vehicle))
			return false;

		// 席までの装甲は、選ぶ前に、同じ位置から測ってある
		if (spot.m_ePart == SKM_EVehiclePart.GUNNER)
			return true;

		m_Line.Trace(from + (trace.End - from) * part - dir * LINE_BEFORE_M, trace.End, vehicle, true);
		foreach (SKM_ArmorHit hit : m_Line.m_aHits)
		{
			if (hit.m_ePart == spot.m_ePart && hit.m_aBefore.IsEmpty() && vector.Distance(hit.m_vLocal, spot.m_vLocal) < SAME_SPOT_M && power.Pierces(hit.m_fKinetic, hit.m_fChemical))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected TurretControllerComponent GetTurret(notnull IEntity shooter)
	{
		if (!SKM_AimSpread.IsVehicleGunner(shooter))
			return null;

		BaseCompartmentSlot seat = ChimeraCharacter.Cast(shooter).GetCompartmentAccessComponent().GetCompartment();
		TurretControllerComponent turret = TurretControllerComponent.Cast(seat.GetController());
		if (!turret || !turret.GetWeaponManager())
			return null;

		return turret;
	}

	//------------------------------------------------------------------------------------------------
	protected BaseMagazineComponent GetMagazine(notnull TurretControllerComponent turret)
	{
		BaseWeaponComponent weapon = turret.GetWeaponManager().GetCurrentWeapon();
		if (!weapon)
			return null;

		return weapon.GetCurrentMagazine();
	}

	//------------------------------------------------------------------------------------------------
	//! 弾倉の、index 番目の弾。次に出る弾は分からない。弾を減らしても、返る値は変わらなかった (1.9.0.42、2026-12-30)
	protected ResourceName GetAmmo(notnull BaseMagazineComponent magazine, int index)
	{
		return magazine.GetAmmoType(index);
	}
}
