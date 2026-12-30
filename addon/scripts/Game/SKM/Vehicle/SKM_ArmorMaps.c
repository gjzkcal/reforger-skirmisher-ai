//! 測っている途中の車両と、その車種の表
class SKM_ArmorJob
{
	Vehicle m_Vehicle;
	ResourceName m_sPrefab;
	ref SKM_ArmorMap m_Map = new SKM_ArmorMap();
}

//! 車種ごとの装甲の表。装甲車両が現れたときに、少しずつ測る。表はメモリにだけ置く。Mod の版が変わると装甲も変わるので、
//! ファイルに残すと、古い表を使ってしまう
class SKM_ArmorMaps
{
	// 1本に 0.1 ms ほどかかる (1.9.0.42、2026-12-30)
	protected static const int LINES_PER_FRAME = 3;
	// 出した直後は、部品の当たり判定がそろっていないことがある
	protected static const int SPAWN_WAIT_MS = 3000;

	protected static ref map<ResourceName, ref SKM_ArmorMap> s_mReady = new map<ResourceName, ref SKM_ArmorMap>();
	protected static ref array<ref SKM_ArmorJob> s_aJobs = {};
	// 出した直後の車両。待つ間に狙われても、まだ測らない
	protected static ref array<IEntity> s_aFresh = {};

	//------------------------------------------------------------------------------------------------
	//! ミッションが始まるときに呼ぶ。前のミッションの車両は、もうない。表は、同じ Mod のままなので残す
	static void Restart()
	{
		s_aJobs.Clear();
		s_aFresh.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! 車両が現れたときに呼ぶ
	static void OnSpawned(notnull IEntity vehicle)
	{
		if (!Replication.IsServer() || !GetGame().InPlayMode())
			return;

		s_aFresh.Insert(vehicle);
		GetGame().GetCallqueue().CallLater(OnSettled, SPAWN_WAIT_MS, false, vehicle);
	}

	//------------------------------------------------------------------------------------------------
	// 待つ間に消えた車両は、null で残っている
	protected static void OnSettled(IEntity vehicle)
	{
		for (int i = s_aFresh.Count() - 1; i >= 0; i--)
		{
			if (!s_aFresh[i] || s_aFresh[i] == vehicle)
				s_aFresh.Remove(i);
		}

		Request(vehicle, false);
	}

	//------------------------------------------------------------------------------------------------
	//! \return 測り終えた表。まだなら、測る順番に入れて null
	static SKM_ArmorMap Find(notnull Vehicle vehicle)
	{
		SKM_ArmorMap armor = s_mReady.Get(GetPrefab(vehicle));
		if (!armor)
			Request(vehicle, true);

		return armor;
	}

	//------------------------------------------------------------------------------------------------
	//! \param urgent 狙われている車種。先に測る
	protected static void Request(IEntity entity, bool urgent)
	{
		Vehicle vehicle = Vehicle.Cast(entity);
		if (!vehicle || !SKM_Settings.Get().m_bVehicle || s_aFresh.Contains(vehicle) || !IsArmored(vehicle) || !IsWhole(vehicle))
			return;

		ResourceName prefab = GetPrefab(vehicle);
		if (prefab.IsEmpty() || s_mReady.Contains(prefab))
			return;

		foreach (int i, SKM_ArmorJob job : s_aJobs)
		{
			if (job.m_sPrefab != prefab)
				continue;

			if (urgent && i > 0)
				s_aJobs.SwapItems(0, i);

			return;
		}

		SKM_ArmorJob added = new SKM_ArmorJob();
		added.m_Vehicle = vehicle;
		added.m_sPrefab = prefab;
		if (urgent)
			s_aJobs.InsertAt(added, 0);
		else
			s_aJobs.Insert(added);

		// 測り終えた直後に足すと、前の予約がまだ残っている。二重に呼ばせない
		GetGame().GetCallqueue().Remove(Measure);
		GetGame().GetCallqueue().CallLater(Measure, 0, true);
	}

	//------------------------------------------------------------------------------------------------
	protected static void Measure()
	{
		if (s_aJobs.IsEmpty())
		{
			GetGame().GetCallqueue().Remove(Measure);
			return;
		}

		SKM_ArmorJob job = s_aJobs[0];
		// 壊れた車両は、部品の形が変わる。途中までの結果も捨てて、同じ車種の次の車両で測る
		if (!job.m_Vehicle || !IsWhole(job.m_Vehicle))
		{
			s_aJobs.RemoveOrdered(0);
			return;
		}

		job.m_Map.Measure(job.m_Vehicle, LINES_PER_FRAME);
		if (!job.m_Map.IsReady())
			return;

		s_mReady.Set(job.m_sPrefab, job.m_Map);
		s_aJobs.RemoveOrdered(0);
	}

	//------------------------------------------------------------------------------------------------
	protected static ResourceName GetPrefab(notnull IEntity vehicle)
	{
		EntityPrefabData data = vehicle.GetPrefabData();
		if (!data)
			return ResourceName.Empty;

		return data.GetPrefabName();
	}

	//------------------------------------------------------------------------------------------------
	static bool IsArmored(notnull IEntity vehicle)
	{
		PerceivableComponent perceivable = PerceivableComponent.Cast(vehicle.FindComponent(PerceivableComponent));
		if (!perceivable)
			return false;

		EAIUnitType type = perceivable.GetUnitType();
		return type == EAIUnitType.UnitType_VehicleMedium || type == EAIUnitType.UnitType_VehicleHeavy;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsWhole(notnull Vehicle vehicle)
	{
		DamageManagerComponent health = vehicle.GetDamageManager();
		return health && health.GetState() != EDamageState.DESTROYED;
	}
}
