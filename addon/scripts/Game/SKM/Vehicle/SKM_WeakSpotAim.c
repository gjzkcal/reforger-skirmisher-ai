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
	protected ResourceName m_sAmmo;
	protected float m_fChosenMs = -1;
	protected ref SKM_ArmorHit m_Spot;
	protected ref SKM_ArmorLine m_Line = new SKM_ArmorLine();
	protected ref array<SKM_ArmorHit> m_aSpots = {};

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

		// 相手が替わっても、弾は忘れない。弾帯の次の1発で決め直すと、替わるたびに狙いが揺れる
		if (!turret || vehicle != m_Target)
			ForgetSpot();

		if (!turret)
			return false;

		NoteAmmo(turret);
		if (m_sAmmo.IsEmpty())
			return false;

		m_Target = vehicle;
		float nowMs = GetGame().GetWorld().GetWorldTime();
		if (m_fChosenMs < 0 || nowMs - m_fChosenMs >= REUSE_MS)
		{
			m_fChosenMs = nowMs;
			m_Spot = Choose(vehicle, turret, SKM_ShellPower.Of(m_sAmmo), point.GetType(), spread);
		}

		if (!m_Spot)
			return false;

		outPos = vehicle.CoordToParent(m_Spot.m_vLocal);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	// 弾帯には、貫通力の違う弾を混ぜられる。次の1発で決めると、選び直すたびに狙いが行き来する。
	// 同じ弾倉の間は、いちばん抜ける弾で決める
	protected void NoteAmmo(notnull TurretControllerComponent turret)
	{
		BaseWeaponComponent weapon = turret.GetWeaponManager().GetCurrentWeapon();
		if (weapon != m_Weapon)
		{
			m_Weapon = weapon;
			m_Magazine = null;
			m_sAmmo = ResourceName.Empty;
		}

		// 装填の間は、弾が見えない。撃っていた弾のつもりで狙い続ける
		ResourceName ammo = GetAmmo(turret);
		if (ammo.IsEmpty())
			return;

		BaseMagazineComponent magazine = GetMagazine(turret);
		if (magazine == m_Magazine && SKM_ShellPower.Of(ammo).GetBest() <= SKM_ShellPower.Of(m_sAmmo).GetBest())
			return;

		// 前の弾で決めた場所は、この弾では抜けないことがあり、場所がないと決めていても、この弾なら抜けることがある
		if (ammo != m_sAmmo)
			m_fChosenMs = -1;

		m_Magazine = magazine;
		m_sAmmo = ammo;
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

		vector shooterLocal = vehicle.CoordToLocal(muzzle[3]);
		float plain = GetPlainValue(vehicle, armor, type, shooterLocal, power, spread);
		// 撃つたびに場所を替えると、砲を振り直す。まだ抜けて、本体の点の平均より良ければ、同じ場所を撃ち続ける
		if (m_Spot && armor.GetValue(m_Spot.m_vLocal, shooterLocal, power, spread) > plain && IsOpen(muzzle[3], m_Spot, vehicle, own, power))
			return m_Spot;

		armor.GetSpots(shooterLocal, power, spread, MAX_SPOTS, m_aSpots);
		foreach (SKM_ArmorHit spot : m_aSpots)
		{
			if (armor.GetValue(spot.m_vLocal, shooterLocal, power, spread) >= plain * MIN_GAIN && IsOpen(muzzle[3], spot, vehicle, own, power))
				return spot;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! 本体の点を狙ったときの、部品への当たりやすさ
	protected float GetPlainValue(notnull Vehicle vehicle, notnull SKM_ArmorMap armor, EAimPointType type, vector shooterLocal, notnull SKM_ShellPower power, float spread)
	{
		array<ref AimPoint> points = {};
		PerceivableComponent.Cast(vehicle.FindComponent(PerceivableComponent)).GetAimpointsOfType(points, type);
		float sum;
		foreach (AimPoint point : points)
		{
			sum += armor.GetValue(vehicle.CoordToLocal(point.GetPosition()), shooterLocal, power, spread);
		}

		return sum / Math.Max(points.Count(), 1);
	}

	//------------------------------------------------------------------------------------------------
	//! 今の位置から撃って、途中の物に遮られず、装甲を抜けて部品に届くか
	//! \param own 撃つ側の車両と砲塔
	protected bool IsOpen(vector from, notnull SKM_ArmorHit spot, notnull Vehicle vehicle, notnull array<IEntity> own, notnull SKM_ShellPower power)
	{
		vector to = vehicle.CoordToParent(spot.m_vLocal);
		vector dir = vector.Direction(from, to).Normalized();
		TraceParam trace = new TraceParam();
		trace.Start = from;
		trace.End = to;
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		trace.LayerMask = EPhysicsLayerDefs.Projectile;
		trace.ExcludeArray = own;
		float part = GetGame().GetWorld().TraceMove(trace, null);
		if (part >= 1 || !trace.TraceEnt || trace.TraceEnt.GetRootParent() != vehicle)
			return false;

		m_Line.Trace(from + (to - from) * part - dir * LINE_BEFORE_M, to + dir * LINE_AFTER_M, vehicle);
		foreach (SKM_ArmorHit hit : m_Line.m_aHits)
		{
			if (hit.m_ePart == spot.m_ePart && vector.Distance(hit.m_vLocal, spot.m_vLocal) < SAME_SPOT_M && power.Pierces(hit.m_fKinetic, hit.m_fChemical))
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
	//! 今の武器で次に出る弾。弾倉がなければ空
	protected ResourceName GetAmmo(notnull TurretControllerComponent turret)
	{
		BaseMagazineComponent magazine = GetMagazine(turret);
		if (!magazine)
			return ResourceName.Empty;

		return magazine.GetAmmoType(0);
	}
}
