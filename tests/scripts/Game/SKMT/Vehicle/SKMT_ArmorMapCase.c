//! 装甲の表の測り方 (ARMORMAP_*)。WRECK は、測っている間に壊れた車両の結果を使わないか。LIGHT は、装甲のない車両を測らないか。
//! POWER は、弾の貫通力を読めるか
class SKMT_ArmorMapCase : SKMT_Case
{
	protected static const ResourceName LIGHT = "{259EE7B78C51B624}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469.et";
	protected static const ResourceName SHELL_AP = "{A8835B5EA92F1CE1}Prefabs/Weapons/Ammo/Ammo_25x137/Ammo_25x137_APDST_M791.et";
	protected static const ResourceName SHELL_HEDP = "{1663496AE5B9F10B}Prefabs/Weapons/Ammo/Ammo_Grenade_HEDP_M433.et";
	protected static const int STEP_MS = 100;
	protected static const int WAIT_MS = 60000;
	protected static const int QUIET_MS = 8000;
	// 1つの車種を測るのに、8秒ほどかかる。壊れた車両を測り続けていれば、この間に終わる
	protected static const int WRECK_WAIT_MS = 20000;

	protected bool m_bSavedVehicle;
	protected Vehicle m_First;
	protected Vehicle m_Second;
	protected int m_iClockMs;
	protected int m_iWreckedMs = -1;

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
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected void Watch()
	{
		m_iClockMs += STEP_MS;
		if (m_sName == "ARMORMAP_LIGHT")
			WatchLight();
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
