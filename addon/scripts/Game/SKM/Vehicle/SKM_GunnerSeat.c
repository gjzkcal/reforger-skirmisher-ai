//! 弾が届く、砲手の席の1つの高さ
class SKM_SeatHit : SKM_ArmorHit
{
	BaseCompartmentSlot m_Slot;
	float m_fHeight;

	//------------------------------------------------------------------------------------------------
	//! 席は砲塔と一緒に回るので、選び直しを待たずに、今の位置に合わせる
	void Refresh(notnull Vehicle vehicle)
	{
		if (m_Slot)
			m_vLocal = vehicle.CoordToLocal(m_Slot.GetPosition() + vehicle.GetTransformAxis(1) * m_fHeight);
	}
}

//! 車両の主な砲を撃つ席と、そこに座る体に、弾が届くか。人が乗っているかは、見ない
// 部品と違って、車種ごとの表には入れない。席は砲塔と一緒に回り、砲塔が向きを変えると、手前の装甲も変わる
class SKM_GunnerSeat
{
	// 席の位置から上へ、腰、胸、頭。表の線の間隔 (縦 0.3 m) にそろえて、体の広さを部品と同じように数える (1.9.0.42、2026-12-30)
	protected static const float LOWEST_M = 0.1;
	protected static const float STEP_M = 0.28;
	protected static const int HEIGHTS = 3;

	protected ref SKM_ArmorLine m_Line = new SKM_ArmorLine();
	protected ref array<ref SKM_ArmorHit> m_aHits = {};

	//------------------------------------------------------------------------------------------------
	//! \param from 撃つ位置
	//! \param outOpen 装甲を抜けて席に届く所を、ここに足す。次に呼ぶまで使える
	void AddOpen(notnull Vehicle vehicle, vector from, notnull SKM_ShellPower power, notnull array<SKM_ArmorHit> outOpen)
	{
		m_aHits.Clear();
		BaseCompartmentSlot seat = Find(vehicle);
		if (!seat)
			return;

		vector mins, maxs;
		vehicle.GetBounds(mins, maxs);
		float reach = vector.Distance(mins, maxs);
		for (int i = 0; i < HEIGHTS; i++)
		{
			SKM_SeatHit hit = new SKM_SeatHit();
			hit.m_Slot = seat;
			hit.m_fHeight = LOWEST_M + STEP_M * i;
			hit.Refresh(vehicle);
			vector at = vehicle.CoordToParent(hit.m_vLocal);
			float before = Math.Min(reach, vector.Distance(from, at));
			m_Line.Trace(at - vector.Direction(from, at).Normalized() * before, at, vehicle);
			if (!power.Pierces(m_Line.m_fKinetic, m_Line.m_fChemical))
				continue;

			hit.m_ePart = SKM_EVehiclePart.GUNNER;
			hit.m_sZone = "SKM_Seat" + i;
			hit.m_fKinetic = m_Line.m_fKinetic;
			hit.m_fChemical = m_Line.m_fChemical;
			m_aHits.Insert(hit);
			outOpen.Insert(hit);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! いちばん強い武器を撃つ席。武器の順番は GetRank。
	//! 武器のない車長席も、本体では銃座として扱われる (1.9.0.42、2026-12-30)。
	//! 操縦席や車長席に砲塔をつなぐ作り (GetAutoConnectTurret) もあるが、本体、RHS、WCS の装甲車両では、煙幕か、武器のない砲塔だけだったので、見ない (2026-12-31)
	static BaseCompartmentSlot Find(notnull Vehicle vehicle)
	{
		BaseCompartmentManagerComponent seats = BaseCompartmentManagerComponent.Cast(vehicle.FindComponent(BaseCompartmentManagerComponent));
		if (!seats)
			return null;

		array<BaseCompartmentSlot> slots = {};
		seats.GetCompartments(slots);
		BaseCompartmentSlot best;
		int bestRank;
		foreach (BaseCompartmentSlot slot : slots)
		{
			int rank = GetGunRank(slot);
			// 位置のない席は、マップの原点にあるように見える。装甲がないので、いちばん狙いやすい場所になってしまう
			if (rank <= bestRank || slot.GetPosition() == vector.Zero)
				continue;

			best = slot;
			bestRank = rank;
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	//! \return 撃てる武器のうち、いちばん強いものの順位。なければ 0
	protected static int GetGunRank(notnull BaseCompartmentSlot slot)
	{
		TurretControllerComponent turret = TurretControllerComponent.Cast(slot.GetController());
		if (!turret || !turret.GetWeaponManager())
			return 0;

		int best;
		array<BaseWeaponComponent> weapons = {};
		turret.GetWeaponManager().GetWeapons(weapons);
		foreach (BaseWeaponComponent weapon : weapons)
		{
			best = Math.Max(best, GetRank(weapon.GetWeaponType()));
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	//! \return 強いほど大きい。武器とみないものは 0
	protected static int GetRank(EWeaponType type)
	{
		switch (type)
		{
			case EWeaponType.WT_AUTOCANNON: return 4;
			case EWeaponType.WT_ROCKETLAUNCHER: return 3;
			case EWeaponType.WT_MACHINEGUN: return 2;
			// 煙幕の発射機も、この種類を返す Mod がある (RHS、2026-12-31)。機関銃のある席があれば、そちらを選ぶ
			case EWeaponType.WT_GRENADELAUNCHER: return 1;
		}

		return 0;
	}
}
