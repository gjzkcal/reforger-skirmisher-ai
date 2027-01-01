//! 開けた場所に、機関砲のある車両と、敵の車両を向かい合わせに出し、砲手に狙わせるケースの土台
class SKMT_CannonSiteCase : SKMT_Case
{
	protected static const ResourceName SHOOTER = "{0FBF8F010F81A4E5}Prefabs/Vehicles/Wheeled/LAV25/LAV25.et";
	static const ResourceName TARGET_ARMORED = "{C012BB3488BEA0C2}Prefabs/Vehicles/Wheeled/BTR70/BTR70.et";
	protected static const ResourceName CREW_US = "{E1CB513B8B9B08F4}Prefabs/Characters/Factions/BLUFOR/US_Army/Character_US_Crew.et";
	protected static const ResourceName CREW_USSR = "{9FFEF10757E742EB}Prefabs/Characters/Factions/OPFOR/USSR_Army/Character_USSR_Crew.et";
	protected static const float DISTANCE_M = 120;
	protected static const float EYE_M = 2;
	protected static const float SPARE_M = 8;
	protected static const int STEP_MS = 250;

	protected bool m_bSavedVehicle;
	protected Vehicle m_Shooter;
	protected Vehicle m_Target;
	protected Vehicle m_Spare;
	protected AIGroup m_ShooterCrew;
	protected AIGroup m_TargetCrew;
	protected ChimeraCharacter m_Gunner;
	protected ChimeraCharacter m_Driver;
	protected TurretControllerComponent m_Turret;
	protected ChimeraCharacter m_TripodGunner;
	protected AIGroup m_TripodCrew;
	protected int m_iClockMs;

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		m_bSavedVehicle = SKM_Settings.Get().m_bVehicle;
		SKM_Settings.Get().m_bVehicle = IsFeatureOn();

		vector from, to;
		if (!FindOpenPair(GetSite(), from, to))
		{
			Fail("no open place");
			return;
		}

		m_Shooter = SpawnTowards(SHOOTER, from, to);
		m_Target = SpawnTowards(GetTargetPrefab(), to, from);
		// 本体の機関砲の車両には、砲塔の席が1つしかない。別の銃座へ移すときは、隣の車両を使う
		if (NeedsSpare())
			m_Spare = SpawnTowards(SHOOTER, SparePlace(from, to), to);

		if (!m_Shooter || !m_Target || (NeedsSpare() && !m_Spare))
		{
			Fail("no vehicle");
			return;
		}

		// 確かめ終わる前に、壊れないように。中の兵士も撃たせない
		m_Target.GetDamageManager().EnableDamageHandling(false);
		m_Queue.CallLater(SeatCrews, 1000, false);
	}

	//------------------------------------------------------------------------------------------------
	override void Cleanup()
	{
		SKM_Settings.Get().m_bVehicle = m_bSavedVehicle;
		super.Cleanup();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsFeatureOn()
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected ResourceName GetTargetPrefab();

	//------------------------------------------------------------------------------------------------
	protected bool NeedsSpare()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 乗員が乗った後、STEP_MS ごとに呼ばれる
	protected void Watch();

	//------------------------------------------------------------------------------------------------
	protected void Step()
	{
		m_iClockMs += STEP_MS;
		if (!m_Gunner || !m_Shooter || !m_Target)
		{
			Fail("crew or vehicle lost");
			return;
		}

		KeepAwake(SCR_AIGroup.Cast(m_ShooterCrew));
		KeepAwake(SCR_AIGroup.Cast(m_TargetCrew));
		Watch();
	}

	//------------------------------------------------------------------------------------------------
	protected Vehicle SpawnTowards(ResourceName prefab, vector at, vector towards)
	{
		Vehicle vehicle = Vehicle.Cast(SpawnAt(prefab, at + Vector(0, 0.5, 0)));
		if (vehicle)
			vehicle.SetYawPitchRoll(Vector(vector.Direction(at, towards).ToYaw(), 0, 0));

		return vehicle;
	}

	//------------------------------------------------------------------------------------------------
	//! 地形と物に遮られずに見通せる、2つの場所を探す
	protected bool FindOpenPair(vector site, out vector from, out vector to)
	{
		for (int ring = 0; ring < 10; ring++)
		{
			for (int turn = 0; turn < 8; turn++)
			{
				from = OnGround(site + Vector(turn * 45 + 10, 0, 0).AnglesToVector() * (ring * 60));
				if (!IsOnLand(from))
					continue;

				for (int way = 0; way < 12; way++)
				{
					to = OnGround(from + Vector(way * 30 + 7, 0, 0).AnglesToVector() * DISTANCE_M);
					if (!IsOnLand(to) || !IsRoomy(from) || !IsRoomy(to) || !IsOpen(from, to))
						continue;

					vector spare = SparePlace(from, to);
					if (!NeedsSpare() || (IsOnLand(spare) && IsRoomy(spare)))
						return true;
				}
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected vector SparePlace(vector from, vector to)
	{
		return OnGround(from + vector.Direction(from, to).Perpend().Normalized() * SPARE_M);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsRoomy(vector pos)
	{
		TraceSphere trace = new TraceSphere();
		trace.Radius = 3;
		trace.Start = pos + Vector(0, 8, 0);
		trace.End = pos + Vector(0, 4, 0);
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		return GetGame().GetWorld().TraceMove(trace, null) >= 1;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsOpen(vector from, vector to)
	{
		TraceSphere trace = new TraceSphere();
		trace.Radius = 0.8;
		trace.Start = from + Vector(0, EYE_M, 0);
		trace.End = to + Vector(0, EYE_M, 0);
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		return GetGame().GetWorld().TraceMove(trace, null) >= 1;
	}

	//------------------------------------------------------------------------------------------------
	protected void SeatCrews()
	{
		// 空の車両は、敵とみられない。運転手だけを乗せて、撃ち返させない
		if (!SeatOne(m_Target, false, CREW_USSR, m_TargetCrew) || !SeatOne(m_Shooter, false, CREW_US, m_ShooterCrew) || !SeatOne(m_Shooter, true, CREW_US, m_ShooterCrew))
		{
			Fail("cannot seat the crews");
			return;
		}

		m_Queue.CallLater(Step, STEP_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	//! \param gunner 運転席ではなく、機関砲のある砲塔に座らせる
	protected bool SeatOne(notnull Vehicle vehicle, bool gunner, ResourceName prefab, inout AIGroup crew)
	{
		array<BaseCompartmentSlot> slots = {};
		BaseCompartmentManagerComponent.Cast(vehicle.FindComponent(BaseCompartmentManagerComponent)).GetCompartments(slots);
		foreach (BaseCompartmentSlot slot : slots)
		{
			TurretControllerComponent turret;
			if (gunner && TurretCompartmentSlot.Cast(slot))
				turret = TurretControllerComponent.Cast(slot.GetController());

			bool wanted = PilotCompartmentSlot.Cast(slot) && !gunner;
			if (turret && FindCannon(turret))
				wanted = true;

			if (!wanted)
				continue;

			IEntity body = slot.SpawnCharacterInCompartment(prefab, crew);
			if (!body)
				return false;

			m_aSpawned.Insert(body);
			if (vehicle == m_Target)
			{
				// 弾は、壊れない車両も貫通する。運転手が倒れると、車両は敵でなくなり、本体が目標から外す
				m_Driver = ChimeraCharacter.Cast(body);
				m_Driver.GetDamageManager().EnableDamageHandling(false);
			}

			if (gunner)
			{
				m_Gunner = ChimeraCharacter.Cast(body);
				m_Turret = turret;
			}

			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool SeatAtTripod(vector pos)
	{
		IEntity tripod = SpawnAt(SKMT_BoundOrderCase.TRIPOD, pos);
		if (!tripod)
			return false;

		array<BaseCompartmentSlot> slots = {};
		BaseCompartmentManagerComponent.Cast(tripod.FindComponent(BaseCompartmentManagerComponent)).GetCompartments(slots);
		foreach (BaseCompartmentSlot slot : slots)
		{
			if (!TurretCompartmentSlot.Cast(slot))
				continue;

			m_TripodGunner = ChimeraCharacter.Cast(slot.SpawnCharacterInCompartment(CREW_US, m_TripodCrew));
			if (m_TripodGunner)
				m_aSpawned.Insert(m_TripodGunner);

			return m_TripodGunner != null;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 席に着く前の兵士は、歩いている兵士と見分けられず、三脚の銃座を確かめたことにならない
	protected bool IsAtTurret(ChimeraCharacter soldier)
	{
		return soldier && soldier.IsInVehicle() && TurretCompartmentSlot.Cast(soldier.GetCompartmentAccessComponent().GetCompartment());
	}

	//------------------------------------------------------------------------------------------------
	protected BaseWeaponComponent FindCannon(notnull TurretControllerComponent turret)
	{
		array<BaseWeaponComponent> weapons = {};
		if (turret.GetWeaponManager())
			turret.GetWeaponManager().GetWeapons(weapons);

		foreach (BaseWeaponComponent weapon : weapons)
		{
			if (weapon.GetWeaponType() == EWeaponType.WT_AUTOCANNON)
				return weapon;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_AICombatComponent GetCombat()
	{
		return SCR_AICombatComponent.Cast(m_Gunner.FindComponent(SCR_AICombatComponent));
	}

	//------------------------------------------------------------------------------------------------
	protected void GetSpares(notnull array<IEntity> spares)
	{
		array<InventoryStorageManagerComponent> managers = {m_Turret.GetInventoryManager(), InventoryStorageManagerComponent.Cast(m_Shooter.FindComponent(InventoryStorageManagerComponent))};
		foreach (InventoryStorageManagerComponent manager : managers)
		{
			if (!manager)
				continue;

			array<IEntity> items = {};
			manager.GetItems(items);
			foreach (IEntity item : items)
			{
				BaseMagazineComponent magazine = BaseMagazineComponent.Cast(item.FindComponent(BaseMagazineComponent));
				if (magazine && !magazine.IsUsed() && !spares.Contains(item))
					spares.Insert(item);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void RemoveSpares()
	{
		array<IEntity> spares = {};
		GetSpares(spares);
		foreach (IEntity spare : spares)
		{
			SCR_EntityHelper.DeleteEntityAndChildren(spare);
		}
	}
}
