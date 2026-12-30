//! 実際の車両に線を通して、装甲の数え方と、撃つ前の確かめ直しを見る (ARMORMAP_LINE)
class SKMT_ArmorLineCase : SKMT_CannonSiteCase
{
	protected static const ResourceName SHELL = "{A8835B5EA92F1CE1}Prefabs/Weapons/Ammo/Ammo_25x137/Ammo_25x137_APDST_M791.et";
	protected static const ResourceName SHELL_WEAK = "{A47C098284929418}Prefabs/Weapons/Ammo/Ammo_25x137/Ammo_25x137_HEIT_M792.et";
	// 燃料の部品に、手前の装甲がない車両
	protected static const ResourceName TRUCK = "{259EE7B78C51B624}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469.et";
	protected static const int SETTLE_MS = 5000;
	protected static const float GRID_M = 0.15;
	protected static const int GRID_STEPS = 6;
	protected static const float NEAR_M = 10;
	// 席から、車両のいちばん高い所を越えるまで
	protected static const float ABOVE_M = 4;
	// 遠くから聞くと、斜面に置いた車両では、地面に遮られる
	protected static const float BARE_M = 2;
	// 席と、その後ろの壁の間。部品の後ろまで伸ばす線なら、壁に当たる
	protected static const float WALL_GAP_M = 0.25;
	// 足す装甲が1枚もないうちに終わらない、小さい上限
	protected static const int FEW_PLATES = 1;

	protected ref array<float> m_aWithDriver = {};
	protected vector m_vDriver;
	protected Vehicle m_Truck;
	protected int m_iSoldierPlates;
	protected IEntity m_Carrier;

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		m_bSavedVehicle = SKM_Settings.Get().m_bVehicle;
		SKM_Settings.Get().m_bVehicle = true;
		vector from, to;
		if (!FindOpenPair(GetSite(), from, to))
		{
			Fail("no open place");
			return;
		}

		m_Target = SpawnTowards(TARGET_ARMORED, from, to);
		m_Truck = SpawnTowards(TRUCK, to, from);
		if (!m_Target || !m_Truck)
		{
			Fail("no vehicle");
			return;
		}

		m_Queue.CallLater(SeatDriverIn, 1000, false);
	}

	//------------------------------------------------------------------------------------------------
	override void Cleanup()
	{
		SKM_ArmorLine.s_bSKMT_HidesPlates = false;
		SKM_ArmorLine.s_iSKMT_MaxPlates = 0;
		if (m_Carrier)
			SCR_EntityHelper.DeleteEntityAndChildren(m_Carrier);

		super.Cleanup();
	}

	//------------------------------------------------------------------------------------------------
	protected void SeatDriverIn()
	{
		if (!SeatOne(m_Target, false, CREW_USSR, m_TargetCrew))
			Fail("cannot seat the driver");
		else
			m_Queue.CallLater(CheckWithDriver, SETTLE_MS, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckWithDriver()
	{
		m_vDriver = m_Target.CoordToLocal(m_Driver.GetOrigin()) + Vector(0, 0.9, 0);
		int soldiers = SumArmor(m_aWithDriver);
		SKMT_Log.Line(string.Format("ARMORMAP,%1,lines through the driver=%2/%3", m_sName, soldiers, m_aWithDriver.Count()));
		if (soldiers == 0)
		{
			Fail("no line hits the driver");
			return;
		}

		if (m_iSoldierPlates > 0)
		{
			Fail("adds the armor of a soldier");
			return;
		}

		SCR_EntityHelper.DeleteEntityAndChildren(m_Driver);
		m_Queue.CallLater(CheckEmpty, 1000, false);
	}

	//------------------------------------------------------------------------------------------------
	//! 運転席のまわりを横に貫く線の、装甲の合計。下に広げると、降りるときに向きの変わる前輪に当たる
	//! \return 兵士に当たった線の数
	protected int SumArmor(notnull array<float> outArmor)
	{
		SKM_ArmorLine line = new SKM_ArmorLine();
		int soldiers;
		for (int i = 0; i < GRID_STEPS * GRID_STEPS; i++)
		{
			int row = i / GRID_STEPS - GRID_STEPS / 2;
			int column = i % GRID_STEPS - GRID_STEPS / 2;
			vector at = m_vDriver + Vector(0, row * GRID_M, column * GRID_M);
			line.Trace(m_Target.CoordToParent(at + Vector(5, 0, 0)), m_Target.CoordToParent(at - Vector(5, 0, 0)), m_Target);
			outArmor.Insert(line.m_fSKMT_Armor);
			m_iSoldierPlates += line.m_iSKMT_SoldierPlates;
			if (line.m_iSKMT_Soldiers > 0)
				soldiers++;
		}

		return soldiers;
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckEmpty()
	{
		array<float> empty = {};
		if (SumArmor(empty) > 0)
		{
			Fail("the driver is still there");
			return;
		}

		foreach (int i, float armor : empty)
		{
			if (Math.AbsFloat(armor - m_aWithDriver[i]) > 1)
			{
				Fail(string.Format("the driver counts as armor: %1 and %2", m_aWithDriver[i], armor));
				return;
			}
		}

		string wrong = CheckRepeats();
		if (wrong == string.Empty)
			wrong = CheckReadable();

		if (wrong == string.Empty)
			wrong = CheckOpen();

		if (wrong == string.Empty)
			wrong = CheckSeat();

		if (wrong == string.Empty)
			wrong = CheckWall();

		if (wrong == string.Empty)
			wrong = CheckUnfinished();

		if (wrong == string.Empty)
			wrong = CheckBehind();

		if (wrong == string.Empty)
			wrong = CheckBare();

		// 車両の位置が変わりうるので、最後に見る
		if (wrong == string.Empty)
			wrong = CheckCarried();

		if (wrong == string.Empty)
			Finish();
		else
			Fail(wrong);
	}

	//------------------------------------------------------------------------------------------------
	//! 中身の詰まった塊の装甲を、何度も足さないか。後ろから、機関部を貫く
	protected string CheckRepeats()
	{
		SKM_ArmorLine line = new SKM_ArmorLine();
		int engines;
		for (int i = 0; i < 100; i++)
		{
			int row = i / 10;
			int column = i % 10 - 5;
			vector at = Vector(column * 0.25, 0.8 + row * 0.12, 0);
			line.Trace(m_Target.CoordToParent(at - Vector(0, 0, 7)), m_Target.CoordToParent(at + Vector(0, 0, 7)), m_Target);
			if (line.m_iSKMT_Repeated > 0)
				return "adds the same plate again";

			foreach (SKM_ArmorHit hit : line.m_aHits)
			{
				if (hit.m_ePart == SKM_EVehiclePart.ENGINE)
					engines++;
			}
		}

		SKMT_Log.Line(string.Format("ARMORMAP,%1,lines through an engine=%2", m_sName, engines));
		if (engines == 0)
			return "no line hits an engine";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_ArmorMap MeasureAll(notnull Vehicle vehicle)
	{
		SKM_ArmorMap armor = new SKM_ArmorMap();
		while (!armor.IsReady())
		{
			armor.Measure(vehicle, 100);
		}

		return armor;
	}

	//------------------------------------------------------------------------------------------------
	protected string CheckReadable()
	{
		SKM_ArmorLine.s_bSKMT_HidesPlates = true;
		bool usable = MeasureAll(m_Target).IsUsable();
		SKM_ArmorLine.s_bSKMT_HidesPlates = false;
		if (usable)
			return "uses a vehicle whose armor cannot be read";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! 横から撃つときに、貫通力、部品の種類、壊れ具合を、実際の車両で確かめるか
	protected string CheckOpen()
	{
		vector fromLocal = Vector(NEAR_M, 1.5, 0);
		vector from = m_Target.CoordToParent(fromLocal);
		SKM_ShellPower power = SKM_ShellPower.Of(SHELL);
		array<SKM_ArmorHit> hits = {};
		SKM_ArmorMap armor = MeasureAll(m_Target);
		armor.GetOpen(fromLocal, power, new set<string>(), hits);
		SKMT_WeakSpotProbe probe = new SKMT_WeakSpotProbe(from, m_Target);
		int open, weak, otherPart, broken;
		foreach (SKM_ArmorHit hit : hits)
		{
			if (!probe.IsOpen(hit, power))
				continue;

			open++;
			if (probe.IsOpen(hit, SKM_ShellPower.Of(SHELL_WEAK)))
				weak++;

			if (!probe.IsOpenAs(hit, SKM_EVehiclePart.NONE, power))
				otherPart++;

			if (!probe.IsOpenBroken(hit, power))
				broken++;
		}

		SKMT_Log.Line(string.Format("ARMORMAP,%1,open=%2/%3,weak=%4,refused as another part=%5,refused when broken=%6", m_sName, open, hits.Count(), weak, otherPart, broken));
		if (open == 0)
			return "no open part from the side";

		if (weak > 0)
			return "a weak round gets through";

		if (otherPart < open)
			return "takes a part of another kind";

		if (broken < open)
			return "takes a broken part";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! 武器のない車長席ではなく、砲手の席を見つけるか。席までの装甲だけを、弾の貫通力と比べるか
	protected string CheckSeat()
	{
		BaseCompartmentSlot seat = SKM_GunnerSeat.Find(m_Target);
		if (!seat || !HasGun(TurretControllerComponent.Cast(seat.GetController())))
			return "cannot find the seat of the gunner";

		if (SKM_GunnerSeat.Find(m_Truck))
			return "finds a gunner in a truck";

		vector from = seat.GetPosition() + m_Target.VectorToParent(Vector(NEAR_M, 0.4, 0));
		SKM_GunnerSeat gunner = new SKM_GunnerSeat();
		array<SKM_ArmorHit> open = {};
		array<SKM_ArmorHit> weak = {};
		gunner.AddOpen(m_Target, from, SKM_ShellPower.Of(SHELL_WEAK), weak);
		int weakCount = weak.Count();
		gunner.AddOpen(m_Target, from, SKM_ShellPower.Of(SHELL), open);
		SKMT_WeakSpotProbe probe = new SKMT_WeakSpotProbe(from, m_Target);
		SKM_ArmorLine line = new SKM_ArmorLine();
		int seen, through;
		float before, whole;
		foreach (SKM_ArmorHit hit : open)
		{
			if (probe.IsOpen(hit, SKM_ShellPower.Of(SHELL)))
				seen++;

			vector at = m_Target.CoordToParent(hit.m_vLocal);
			line.Trace(from, at + (at - from), m_Target);
			before = hit.m_fKinetic;
			whole = line.m_fKinetic;
			if (whole > before + 1)
				through++;
		}

		SKMT_Log.Line(string.Format("ARMORMAP,%1,seat open=%2,seen=%3,weak=%4,armor=%5,through the vehicle=%6", m_sName, open.Count(), seen, weakCount, before, whole));
		if (open.IsEmpty() || seen < open.Count())
			return "cannot aim at the seat from the side";

		if (weakCount > 0)
			return "a weak round reaches the seat";

		if (before <= 0 || through < open.Count())
			return "counts the armor behind the seat";

		// 囲いのない、空の席の代わり。車両の上の、何もない所を通す
		SKM_ArmorHit bare = new SKM_ArmorHit();
		bare.m_ePart = SKM_EVehiclePart.GUNNER;
		bare.m_vLocal = open[0].m_vLocal + Vector(0, ABOVE_M, 0);
		probe = new SKMT_WeakSpotProbe(from + m_Target.VectorToParent(Vector(0, ABOVE_M, 0)), m_Target);
		if (!probe.IsOpen(bare, SKM_ShellPower.Of(SHELL)))
			return "refuses a seat with nothing around it";

		if (probe.IsOpenAs(bare, SKM_EVehiclePart.ENGINE, SKM_ShellPower.Of(SHELL)))
			return "takes an engine in the empty air";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! 席のすぐ後ろに壁があっても、席まで見通せれば撃つか。壁の前に、囲いのない席があることにする
	protected string CheckWall()
	{
		vector to = m_Truck.CoordToParent(Vector(0, 1, 0));
		vector from = to + m_Truck.VectorToParent(Vector(BARE_M * 2, 0, 0));
		TraceParam trace = new TraceParam();
		trace.Start = from;
		trace.End = to;
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		trace.LayerMask = EPhysicsLayerDefs.Projectile;
		float part = GetGame().GetWorld().TraceMove(trace, null);
		if (part >= 1 || !trace.TraceEnt || !SKM_ArmorLine.IsPartOf(trace.TraceEnt, m_Truck))
			return "no wall to put a seat in front of";

		vector dir = vector.Direction(from, to).Normalized();
		SKM_ArmorHit seat = new SKM_ArmorHit();
		seat.m_ePart = SKM_EVehiclePart.GUNNER;
		seat.m_vLocal = m_Target.CoordToLocal(from + (to - from) * part - dir * WALL_GAP_M);
		SKMT_WeakSpotProbe probe = new SKMT_WeakSpotProbe(from, m_Target);
		SKM_ShellPower power = SKM_ShellPower.Of(SHELL);
		if (!probe.IsOpen(seat, power))
			return "refuses a seat because of the wall behind it";

		seat.m_vLocal = m_Target.CoordToLocal(to);
		if (probe.IsOpen(seat, power))
			return "takes a seat behind a wall";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! 面が多すぎて、終わりまで調べきれない線を、抜けるとみないか
	protected string CheckUnfinished()
	{
		BaseCompartmentSlot seat = SKM_GunnerSeat.Find(m_Target);
		vector from = seat.GetPosition() + m_Target.VectorToParent(Vector(NEAR_M, 0.4, 0));
		SKM_GunnerSeat gunner = new SKM_GunnerSeat();
		array<SKM_ArmorHit> open = {};
		SKM_ArmorLine.s_iSKMT_MaxPlates = FEW_PLATES;
		gunner.AddOpen(m_Target, from, SKM_ShellPower.Of(SHELL), open);
		SKM_ArmorLine.s_iSKMT_MaxPlates = 0;
		if (!open.IsEmpty())
			return "takes a line that was not followed to its end";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasGun(TurretControllerComponent turret)
	{
		array<BaseWeaponComponent> weapons = {};
		turret.GetWeaponManager().GetWeapons(weapons);
		foreach (BaseWeaponComponent weapon : weapons)
		{
			if (weapon.GetWeaponType() == EWeaponType.WT_MACHINEGUN)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 手前の部品が壊れたら、その後ろにあった、同じ種類の部品が出てくるか
	protected string CheckBehind()
	{
		SKM_ShellPower power = SKM_ShellPower.Of(SHELL);
		SKM_ArmorMap armor = MeasureAll(m_Target);
		int behind;
		for (int side = 0; side < SKM_ArmorMap.SIDES; side++)
		{
			float yaw = side * Math.PI2 / SKM_ArmorMap.SIDES;
			vector from = Vector(Math.Sin(yaw), 0, Math.Cos(yaw)) * NEAR_M;
			array<SKM_ArmorHit> whole = {};
			armor.GetOpen(from, power, new set<string>(), whole);
			foreach (SKM_ArmorHit hit : whole)
			{
				set<string> broken = new set<string>();
				broken.Insert(hit.m_sZone);
				array<SKM_ArmorHit> left = {};
				armor.GetOpen(from, power, broken, left);
				foreach (SKM_ArmorHit other : left)
				{
					if (!whole.Contains(other))
						behind++;
				}
			}
		}

		SKMT_Log.Line(string.Format("ARMORMAP,%1,parts behind a broken one=%2", m_sName, behind));
		if (behind == 0)
			return "no part behind a broken one";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! ほかの物に付いた車両でも、同じ部品を読むか
	protected string CheckCarried()
	{
		array<SKM_ArmorHit> before = {};
		array<SKM_ArmorHit> after = {};
		SKM_ShellPower power = SKM_ShellPower.Of(SHELL);
		vector side = Vector(NEAR_M, 0, 0);
		SKM_ArmorMap free = MeasureAll(m_Target);
		free.GetOpen(side, power, new set<string>(), before);
		vector hullAt = m_Target.CoordToParent(Vector(1, 2, 3));

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.AnglesToMatrix(Vector(30, 0, 0), params.Transform);
		params.Transform[3] = m_Target.GetOrigin() + Vector(5, 0, 5);
		m_Carrier = GetGame().SpawnEntity(GenericEntity, GetGame().GetWorld(), params);
		m_Carrier.AddChild(m_Target, -1, EAddChildFlags.AUTO_TRANSFORM | EAddChildFlags.RECALC_LOCAL_TRANSFORM);
		float moved = vector.Distance(hullAt, m_Target.CoordToParent(Vector(1, 2, 3)));
		SKM_ArmorMap carried = MeasureAll(m_Target);
		carried.GetOpen(side, power, new set<string>(), after);
		SKMT_Log.Line(string.Format("ARMORMAP,%1,carried: parts=%2/%3,moved=%4,has parent=%5", m_sName, after.Count(), before.Count(), moved, m_Target.GetParent() != null));
		if (!m_Target.GetParent())
			return "cannot attach the vehicle";

		if (moved > 0.01)
			return "the vehicle moved when attached";

		if (after.Count() != before.Count())
			return "reads a carried vehicle differently";

		// 撃つ前の確かめ直しも、同じ場所を見るか
		SKMT_WeakSpotProbe probe = new SKMT_WeakSpotProbe(m_Target.CoordToParent(Vector(NEAR_M, 1.5, 0)), m_Target);
		foreach (SKM_ArmorHit hit : after)
		{
			if (probe.IsOpen(hit, power))
				return string.Empty;
		}

		return "cannot aim at a carried vehicle";
	}

	//------------------------------------------------------------------------------------------------
	//! 手前に装甲のない部品を、撃てないとみないか
	protected string CheckBare()
	{
		SKM_ShellPower power = SKM_ShellPower.Of(SHELL);
		SKM_ArmorMap armor = MeasureAll(m_Truck);
		int bare, open;
		for (int side = 0; side < SKM_ArmorMap.SIDES; side++)
		{
			float yaw = side * Math.PI2 / SKM_ArmorMap.SIDES;
			vector away = Vector(Math.Sin(yaw), 0, Math.Cos(yaw));
			array<SKM_ArmorHit> hits = {};
			armor.GetOpen(away * NEAR_M, power, new set<string>(), hits);
			foreach (SKM_ArmorHit hit : hits)
			{
				if (hit.m_fKinetic > 0)
					continue;

				bare++;
				SKMT_WeakSpotProbe probe = new SKMT_WeakSpotProbe(m_Truck.CoordToParent(hit.m_vLocal + away * BARE_M), m_Truck);
				if (probe.IsOpen(hit, power))
					open++;
			}
		}

		SKMT_Log.Line(string.Format("ARMORMAP,%1,bare parts open=%2/%3", m_sName, open, bare));
		if (bare == 0)
			return "no part without armor";

		if (open < bare)
			return "cannot aim at a part without armor";

		return string.Empty;
	}
}

//! 1つの場所から、1台の車両の部品を撃てるかを聞く
class SKMT_WeakSpotProbe
{
	protected ref SKM_WeakSpotAim m_Aim = new SKM_WeakSpotAim();
	protected vector m_vFrom;
	protected Vehicle m_Vehicle;

	//------------------------------------------------------------------------------------------------
	void SKMT_WeakSpotProbe(vector from, Vehicle vehicle)
	{
		m_vFrom = from;
		m_Vehicle = vehicle;
	}

	//------------------------------------------------------------------------------------------------
	bool IsOpen(notnull SKM_ArmorHit hit, notnull SKM_ShellPower power)
	{
		return m_Aim.SKMT_IsOpen(m_vFrom, hit, m_Vehicle, power);
	}

	//------------------------------------------------------------------------------------------------
	bool IsOpenAs(notnull SKM_ArmorHit hit, SKM_EVehiclePart part, notnull SKM_ShellPower power)
	{
		SKM_ArmorHit other = new SKM_ArmorHit();
		other.m_ePart = part;
		other.m_vLocal = hit.m_vLocal;
		return IsOpen(other, power);
	}

	//------------------------------------------------------------------------------------------------
	//! 部品を壊している間に聞く
	bool IsOpenBroken(notnull SKM_ArmorHit hit, notnull SKM_ShellPower power)
	{
		array<HitZone> zones = {};
		HitZoneContainerComponent.Cast(m_Vehicle.FindComponent(HitZoneContainerComponent)).GetAllHitZonesInHierarchy(zones);
		foreach (HitZone zone : zones)
		{
			if (zone.GetName() != hit.m_sZone || SKM_ArmorLine.GetPart(zone, true) != hit.m_ePart)
				continue;

			zone.SetHealthScaled(0);
			set<string> broken = new set<string>();
			m_Aim.SKMT_GetBroken(m_Vehicle, broken);
			bool open = IsOpen(hit, power) || !broken.Contains(hit.m_sZone);
			zone.SetHealthScaled(1);
			return open;
		}

		return true;
	}
}
