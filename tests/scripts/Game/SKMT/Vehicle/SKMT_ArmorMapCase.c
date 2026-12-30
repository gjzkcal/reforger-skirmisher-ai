//! 装甲の表の測り方 (ARMORMAP_*)。WRECK は、測っている間に壊れた車両の結果を使わないか。LIGHT は、装甲のない車両を測らないか。
//! QUEUE は、測る順番と、使い回し。POWER は、弾の貫通力を読めるか。RULES は、決まった並びの部品から、場所を選ぶ計算
class SKMT_ArmorMapCase : SKMT_Case
{
	protected static const ResourceName LIGHT = "{259EE7B78C51B624}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469.et";
	protected static const ResourceName SHELL_AP = "{A8835B5EA92F1CE1}Prefabs/Weapons/Ammo/Ammo_25x137/Ammo_25x137_APDST_M791.et";
	protected static const ResourceName SHELL_HEDP = "{1663496AE5B9F10B}Prefabs/Weapons/Ammo/Ammo_Grenade_HEDP_M433.et";
	// SHELL_HEDP の、装甲を抜く効果を切ったもの
	protected static const ResourceName SHELL_CUT = "{6B2E8D41A7C35FA9}Prefabs/SKMT/Ammo_Grenade_HEDP_Cut.et";
	protected static const ResourceName TARGET_OTHER = "{0FBF8F010F81A4E5}Prefabs/Vehicles/Wheeled/LAV25/LAV25.et";
	protected static const int STEP_MS = 100;
	protected static const int WAIT_MS = 60000;
	protected static const int QUIET_MS = 8000;
	// 出した車両を測り始めるまでの3秒に、余りを足したもの
	protected static const int SETTLED_MS = 5000;
	// 1つの車種を測るのに、8秒ほどかかる。壊れた車両を測り続けていれば、この間に終わる
	protected static const int WRECK_WAIT_MS = 20000;

	protected bool m_bSavedVehicle;
	protected Vehicle m_First;
	protected Vehicle m_Second;
	protected Vehicle m_Other;
	protected int m_iClockMs;
	protected int m_iWreckedMs = -1;
	protected int m_iPhase;
	protected int m_iPhaseMs;
	protected Vehicle m_Wreck;
	protected int m_iWreckProgress;

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		m_bSavedVehicle = SKM_Settings.Get().m_bVehicle;
		SKM_Settings.Get().m_bVehicle = true;
		if (m_sName == "ARMORMAP_POWER")
		{
			CheckPower();
			return;
		}

		if (m_sName == "ARMORMAP_RULES")
		{
			string wrong = CheckRules();
			if (wrong == string.Empty)
				Finish();
			else
				Fail(wrong);

			return;
		}

		SKM_ArmorMaps.SKMT_Forget();
		ResourceName prefab = SKMT_CannonSiteCase.TARGET_ARMORED;
		if (m_sName == "ARMORMAP_LIGHT")
			prefab = LIGHT;

		m_First = Vehicle.Cast(SpawnAt(prefab, GetSite() + Vector(0, 0.5, 0)));
		if (!m_First)
		{
			Fail("no vehicle");
			return;
		}

		if (m_sName == "ARMORMAP_QUEUE")
		{
			m_Other = Vehicle.Cast(SpawnAt(TARGET_OTHER, m_First.GetOrigin() + Vector(15, 1, 0)));
			m_Second = Vehicle.Cast(SpawnAt(SKMT_CannonSiteCase.TARGET_ARMORED, m_First.GetOrigin() + Vector(30, 1, 0)));
			if (!m_Other || !m_Second)
			{
				Fail("no vehicle");
				return;
			}
		}

		// 出した直後に狙われても、当たり判定がそろうまで測らない
		SKM_ArmorMaps.Find(m_First);
		if (SKM_ArmorMaps.SKMT_IsMeasuring())
			Fail("measures a vehicle that has just appeared");
		else
			m_Queue.CallLater(Watch, STEP_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	override void Cleanup()
	{
		SKM_Settings.Get().m_bVehicle = m_bSavedVehicle;
		super.Cleanup();
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckPower()
	{
		SKM_ShellPower solid = SKM_ShellPower.Of(SHELL_AP);
		SKM_ShellPower shaped = SKM_ShellPower.Of(SHELL_HEDP);
		SKMT_Log.Line(string.Format("ARMORMAP,%1,ap=%2/%3,hedp=%4/%5", m_sName, solid.m_fKinetic, solid.m_fChemical, shaped.m_fKinetic, shaped.m_fChemical));
		if (!solid.IsKnown() || solid.m_fKinetic <= solid.m_fChemical || shaped.m_fChemical <= shaped.m_fKinetic)
			Fail("wrong shell power");
		else if (!solid.Pierces(solid.m_fKinetic * 0.5, 9999) || solid.Pierces(solid.m_fKinetic, 9999))
			Fail("no margin");
		else if (SKM_ShellPower.Of(ResourceName.Empty).IsKnown())
			Fail("knows a shell that does not exist");
		else if (!Resource.Load(SHELL_CUT).IsValid())
			Fail("no shell with a cut effect");
		else if (SKM_ShellPower.Of(SHELL_CUT).m_fChemical >= shaped.m_fChemical)
			Fail("reads an effect that is turned off");
		else
			CheckBelt(solid, shaped);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckBelt(notnull SKM_ShellPower solid, notnull SKM_ShellPower shaped)
	{
		SKM_ShellPower belt = SKM_ShellPower.OfAll({SHELL_HEDP, SHELL_AP});
		if (belt.m_fKinetic != solid.m_fKinetic || belt.m_fChemical != shaped.m_fChemical)
			Fail("a mixed belt loses a round");
		else if (belt.IsSame(solid) || !belt.IsSame(SKM_ShellPower.OfAll({SHELL_AP, SHELL_HEDP})))
			Fail("cannot compare belts");
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	//! 砲手の席を選ぶときの、武器の順番
	protected string CheckGunRanks()
	{
		array<EWeaponType> weaker = {EWeaponType.WT_NONE, EWeaponType.WT_GRENADELAUNCHER, EWeaponType.WT_MACHINEGUN, EWeaponType.WT_ROCKETLAUNCHER, EWeaponType.WT_AUTOCANNON};
		if (SKM_GunnerSeat.SKMT_GetRank(weaker[0]) != 0)
			return "takes a seat without a weapon";

		for (int i = 1, count = weaker.Count(); i < count; i++)
		{
			if (SKM_GunnerSeat.SKMT_GetRank(weaker[i]) <= SKM_GunnerSeat.SKMT_GetRank(weaker[i - 1]))
				return "wrong order of weapons at " + typename.EnumToString(EWeaponType, weaker[i]);
		}

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! 選び直すときに、席は同じ高さの新しいものに替え、もう届かなければ捨てるか
	protected string CheckFollow()
	{
		SKM_WeakSpotAim aim = new SKM_WeakSpotAim();
		SKM_ArmorHit old = MakeHit(SKM_EVehiclePart.GUNNER, SKMT_WeakSpotCase.HIGH_SEAT);
		array<ref SKM_ArmorHit> open = {MakeHit(SKM_EVehiclePart.ENGINE, SKMT_WeakSpotCase.HIGH_SEAT), MakeHit(SKM_EVehiclePart.GUNNER, SKMT_WeakSpotCase.LOW_SEAT)};
		if (aim.SKMT_Follow(old, open))
			return "keeps a seat that cannot be reached any more";

		open.Insert(MakeHit(SKM_EVehiclePart.GUNNER, SKMT_WeakSpotCase.HIGH_SEAT));
		if (aim.SKMT_Follow(old, open) != open[2])
			return "does not follow the seat at the same height";

		SKM_ArmorHit engine = MakeHit(SKM_EVehiclePart.ENGINE, "Engine");
		if (aim.SKMT_Follow(engine, open) != engine)
			return "drops a part that does not move";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! 弾薬が遮蔽に隠れていても、そのすぐそばの席を試せるか
	protected string CheckNeighbor()
	{
		array<ref SKM_ArmorHit> hits = {MakeHit(SKM_EVehiclePart.AMMO, "Ammo"), MakeHit(SKM_EVehiclePart.GUNNER, SKMT_WeakSpotCase.LOW_SEAT)};
		hits[1].m_vLocal = Vector(0, 0.2, 0);
		array<SKM_ArmorHit> open = {hits[0], hits[1]};
		array<SKM_ArmorHit> spots = {};
		SKM_ArmorMap.GetSpots(open, Vector(0, 0, 100), 0.5, 4, spots);
		if (!spots.Contains(hits[1]))
			return "drops a seat next to another part";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_ArmorHit MakeHit(SKM_EVehiclePart part, string zone)
	{
		SKM_ArmorHit hit = new SKM_ArmorHit();
		hit.m_ePart = part;
		hit.m_sZone = zone;
		return hit;
	}

	//------------------------------------------------------------------------------------------------
	//! \return 間違っていた所。なければ空
	protected string CheckRules()
	{
		SKM_ShellPower power = SKM_ShellPower.Of(SHELL_AP);
		set<string> broken = new set<string>();
		array<SKM_ArmorHit> open = {};
		SKM_ArmorMap armor = new SKM_ArmorMap();
		armor.SKMT_SetMeasured(true);
		if (armor.IsUsable())
			return "uses a map without parts";

		string wrong = CheckGunRanks();
		if (wrong == string.Empty)
			wrong = CheckFollow();

		if (wrong == string.Empty)
			wrong = CheckNeighbor();

		if (wrong != string.Empty)
			return wrong;

		for (int i = 0; i < SKM_ArmorMap.SIDES; i++)
		{
			armor.SKMT_Put(i, SKM_EVehiclePart.ENGINE, i.ToString(), vector.Zero, 0);
		}

		if (!armor.IsUsable())
			return "does not use a readable map";

		armor.SKMT_SetMeasured(false);
		if (armor.IsUsable())
			return "uses a map without readable armor";

		for (int i = 0; i < SKM_ArmorMap.SIDES; i++)
		{
			float yaw = (i + 0.4) * Math.PI2 / SKM_ArmorMap.SIDES;
			armor.GetOpen(Vector(Math.Sin(yaw), 0, Math.Cos(yaw)) * 100, power, broken, open);
			if (open.Count() != 1 || open[0].m_sZone != i.ToString())
				return "wrong side " + i;
		}

		vector front = Vector(0, 0, 100);
		armor.SKMT_Put(0, SKM_EVehiclePart.FUEL, "fuel", Vector(0.2, 0, 0), 0);
		armor.SKMT_Put(0, SKM_EVehiclePart.AMMO, "ammo", Vector(2, 0, 0), 0);
		armor.SKMT_Put(0, SKM_EVehiclePart.AMMO, "thick", Vector(4, 0, 0), power.m_fKinetic);
		armor.GetOpen(front, power, broken, open);
		if (open.Count() != 3)
			return "wrong parts behind the armor";

		array<SKM_ArmorHit> spots = {};
		SKM_ArmorMap.GetSpots(open, front, 0, 4, spots);
		if (spots.Count() != 2 || spots[0].m_sZone != "ammo" || spots[1].m_sZone != "fuel")
			return "wrong order of spots";

		broken.Insert("ammo");
		armor.GetOpen(front, power, broken, open);
		if (open.Count() != 2 || open[0].m_sZone == "ammo" || open[1].m_sZone == "ammo")
			return "aims at a broken part";

		// 手前の部品が壊れるまで、その後ろの部品には当たらない
		vector side = Vector(100, 0, 0);
		armor.SKMT_Put(2, SKM_EVehiclePart.FUEL, "near", vector.Zero, 0);
		armor.SKMT_Put(2, SKM_EVehiclePart.FUEL, "behind", Vector(-1, 0, 0), 0, "near");
		array<SKM_ArmorHit> tanks = {};
		armor.GetOpen(side, power, broken, tanks);
		if (tanks.Count() != 2 || tanks[1].m_sZone != "near")
			return "counts a part behind another one";

		broken.Insert("near");
		armor.GetOpen(side, power, broken, tanks);
		if (tanks.Count() != 2 || tanks[1].m_sZone != "behind")
			return "forgets the part behind a broken one";

		array<SKM_ArmorHit> engine = {open[0]};
		array<SKM_ArmorHit> fuel = {open[1]};
		if (SKM_ArmorMap.GetValue(vector.Zero, front, 1, engine) >= SKM_ArmorMap.GetValue(Vector(0.2, 0, 0), front, 1, fuel))
			return "an engine is worth more than fuel";

		SKM_ArmorMap crewed = new SKM_ArmorMap();
		crewed.SKMT_Put(0, SKM_EVehiclePart.FUEL, "fuel", vector.Zero, 0);
		crewed.SKMT_Put(0, SKM_EVehiclePart.GUNNER, "gunner", Vector(3, 0, 0), 0);
		crewed.SKMT_Put(0, SKM_EVehiclePart.AMMO, "ammo", Vector(6, 0, 0), 0);
		array<SKM_ArmorHit> all = {};
		crewed.GetOpen(front, power, new set<string>(), all);
		SKM_ArmorMap.GetSpots(all, front, 0, 4, spots);
		if (spots.Count() != 3 || spots[0].m_sZone != "ammo" || spots[1].m_sZone != "gunner")
			return "the gunner is not between the ammo and the fuel";

		// 席は3つの高さで数えるので、弾薬は、その合計より重くないと、狙われなくなる
		SKM_ArmorMap crowded = new SKM_ArmorMap();
		for (int i = 0; i < 3; i++)
		{
			crowded.SKMT_Put(0, SKM_EVehiclePart.GUNNER, "seat" + i, Vector(3, 0.28 * i, 0), 0);
		}
		crowded.SKMT_Put(0, SKM_EVehiclePart.AMMO, "ammo", vector.Zero, 0);
		array<SKM_ArmorHit> both = {};
		crowded.GetOpen(front, power, new set<string>(), both);
		SKM_ArmorMap.GetSpots(both, front, 1, 1, spots);
		if (spots.IsEmpty() || spots[0].m_sZone != "ammo")
			return "a whole gunner is worth more than ammo";

		vector near = Vector(0.3, 0, 0);
		vector far = Vector(1, 0, 0);
		if (SKM_ArmorMap.GetValue(near, front, 0, engine) <= 0.1 || SKM_ArmorMap.GetValue(far, front, 0.3, engine) >= SKM_ArmorMap.GetValue(far, front, 1, engine))
			return "the spread does not matter";

		// 狙う向きの奥行きは、ずれに関わらない
		if (SKM_ArmorMap.GetValue(Vector(0, 0, 3), front, 1, engine) != SKM_ArmorMap.GetValue(vector.Zero, front, 1, engine))
			return "counts the depth as a miss";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	protected void Watch()
	{
		m_iClockMs += STEP_MS;
		if (m_sName == "ARMORMAP_LIGHT")
			WatchLight();
		else if (m_sName == "ARMORMAP_QUEUE")
			WatchQueue();
		else
			WatchWreck();
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchLight()
	{
		if (SKM_ArmorMaps.SKMT_IsMeasuring())
			Fail("measures a vehicle without armor");
		else if (m_iClockMs >= QUIET_MS)
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected void NextPhase()
	{
		m_iPhase++;
		m_iPhaseMs = m_iClockMs;
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchQueue()
	{
		int waitedMs = m_iClockMs - m_iPhaseMs;
		Vehicle measured = SKM_ArmorMaps.SKMT_GetMeasured();
		if (waitedMs > WAIT_MS)
			Fail("phase not finished in time: " + m_iPhase);
		else if (m_iPhase == 0)
		{
			// 先に出した車種を測っている間に、もう1つの車種を狙う
			if (!measured || !SKM_ArmorMaps.SKMT_IsWaiting(m_First) || !SKM_ArmorMaps.SKMT_IsWaiting(m_Other))
				return;

			Vehicle aimed = m_Other;
			if (measured == m_Other)
				aimed = m_Second;

			SKM_ArmorMaps.Find(aimed);
			if (SKM_ArmorMaps.SKMT_GetMeasured() == measured)
				Fail("does not measure the aimed vehicle first");

			// この後の段階は、2台ある車種で見る
			SKM_ArmorMaps.Find(m_Second);
			NextPhase();
		}
		else if (m_iPhase == 1)
		{
			// 2台目も、待ち終わって、控えに入ってから壊す
			if (waitedMs < 1000)
				return;

			if (measured != m_First && measured != m_Second)
			{
				Fail("measures another vehicle");
				return;
			}

			m_Wreck = measured;
			m_iWreckProgress = SKM_ArmorMaps.SKMT_GetProgress();
			measured.GetDamageManager().SetHealthScaled(0);
			if (measured.GetDamageManager().GetState() != EDamageState.DESTROYED)
				Fail("cannot wreck");

			NextPhase();
		}
		else if (m_iPhase == 2)
		{
			if (waitedMs == STEP_MS && (!measured || measured == m_Wreck || SKM_ArmorMaps.SKMT_GetProgress() >= m_iWreckProgress))
				Fail("does not start again with the other vehicle");

			if (SKM_ArmorMaps.SKMT_IsReady(m_Other))
				Fail("the wreck took the place of the other vehicle of its type");

			if (!SKM_ArmorMaps.SKMT_IsReady(m_First))
				return;

			Vehicle third = Vehicle.Cast(SpawnAt(SKMT_CannonSiteCase.TARGET_ARMORED, m_First.GetOrigin() + Vector(0, 1, 20)));
			if (!third)
				Fail("no vehicle");

			NextPhase();
		}
		else if (m_iPhase == 3)
		{
			if (SKM_ArmorMaps.SKMT_IsWaiting(m_First))
				Fail("measures a type twice");
			else if (waitedMs >= SETTLED_MS)
				CheckRestart();
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckRestart()
	{
		SKM_ArmorMaps.SKMT_Forget();
		SKM_ArmorMaps.Find(m_Other);
		if (!SKM_ArmorMaps.SKMT_IsMeasuring())
		{
			Fail("does not measure an aimed vehicle");
			return;
		}

		Vehicle fresh = Vehicle.Cast(SpawnAt(TARGET_OTHER, m_First.GetOrigin() + Vector(0, 1, 40)));
		if (!fresh)
		{
			Fail("no vehicle");
			return;
		}

		SKM_ArmorMaps.Restart();
		if (SKM_ArmorMaps.SKMT_IsMeasuring())
		{
			Fail("keeps measuring after a restart");
			return;
		}

		SKM_ArmorMaps.Find(fresh);
		if (SKM_ArmorMaps.SKMT_IsMeasuring())
		{
			Fail("measures a vehicle that appeared just before a restart");
			return;
		}

		SKM_ArmorMaps.SKMT_LoseWait();
		SKM_ArmorMaps.Find(fresh);
		if (SKM_ArmorMaps.SKMT_IsMeasuring())
			Finish();
		else
			Fail("never measures a vehicle whose wait was lost");
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchWreck()
	{
		if (m_iClockMs > WAIT_MS)
		{
			Fail("not measured in time");
			return;
		}

		if (m_iWreckedMs < 0)
		{
			if (!SKM_ArmorMaps.SKMT_IsMeasuring())
				return;

			DamageManagerComponent health = m_First.GetDamageManager();
			health.SetHealthScaled(0);
			if (health.GetState() != EDamageState.DESTROYED)
			{
				Fail("cannot wreck");
				return;
			}

			m_iWreckedMs = m_iClockMs;
			return;
		}

		if (m_Second)
		{
			if (SKM_ArmorMaps.SKMT_IsReady(m_Second))
				Finish();

			return;
		}

		if (SKM_ArmorMaps.SKMT_IsReady(m_First))
			Fail("used the wreck");
		else if (m_iClockMs - m_iWreckedMs >= WRECK_WAIT_MS)
			m_Second = Vehicle.Cast(SpawnAt(SKMT_CannonSiteCase.TARGET_ARMORED, m_First.GetOrigin() + Vector(15, 1, 0)));
	}
}
