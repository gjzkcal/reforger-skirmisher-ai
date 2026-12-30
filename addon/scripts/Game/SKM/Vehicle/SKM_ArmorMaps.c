//! 測っている途中の車両と、その車種の表
class SKM_ArmorJob
{
	Vehicle m_Vehicle;
	// 同じ車種の、ほかの車両。測っている車両が壊れたら、代わりに測る
	ref array<Vehicle> m_aOthers = {};
	ResourceName m_sPrefab;
	ref SKM_ArmorMap m_Map = new SKM_ArmorMap();
}

//! 出したばかりの車両
class SKM_FreshVehicle
{
	IEntity m_Vehicle;
	int m_iSpawnedMs;
}

//! 車種ごとの装甲の表。装甲車両が現れたときに、少しずつ測る。表はメモリにだけ置く。Mod の版が変わると装甲も変わるので、
//! ファイルに残すと、古い表を使ってしまう
class SKM_ArmorMaps
{
	// 1本に 0.1 ms ほどかかる (1.9.0.42、2026-12-30)
	protected static const int LINES_PER_FRAME = 3;
	// 出したばかりの BTR-70 は、初めのフレームだけ、線の上の装甲が違った。次のフレームからは変わらない (1.9.0.42、2026-12-30)。
	// 部品の多い Mod の車両もあるので、余裕をみて待つ
	protected static const int SPAWN_WAIT_MS = 3000;

	protected static ref map<ResourceName, ref SKM_ArmorMap> s_mReady = new map<ResourceName, ref SKM_ArmorMap>();
	protected static ref array<ref SKM_ArmorJob> s_aJobs = {};
	// 出した直後の車両。待つ間に狙われても、まだ測らない
	protected static ref array<ref SKM_FreshVehicle> s_aFresh = {};

	//------------------------------------------------------------------------------------------------
	//! ミッションが始まるときに呼ぶ。前のミッションの車両は、もうない。表は、同じ Mod のままなので残す。
	//! 出したばかりの車両は、消さない。シナリオに置かれた車両が、これより先に現れているかもしれない
	static void Restart()
	{
		s_aJobs.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! 車両が現れたときに呼ぶ
	static void OnSpawned(notnull IEntity vehicle)
	{
		if (!Replication.IsServer() || !GetGame().InPlayMode())
			return;

		SKM_FreshVehicle fresh = new SKM_FreshVehicle();
		fresh.m_Vehicle = vehicle;
		fresh.m_iSpawnedMs = System.GetTickCount();
		s_aFresh.Insert(fresh);
		GetGame().GetCallqueue().CallLater(OnSettled, SPAWN_WAIT_MS, false, vehicle);
	}

	//------------------------------------------------------------------------------------------------
	protected static void OnSettled(IEntity vehicle)
	{
		for (int i = s_aFresh.Count() - 1; i >= 0; i--)
		{
			if (s_aFresh[i].m_Vehicle == vehicle)
				s_aFresh.Remove(i);
		}

		Request(vehicle, false);
	}

	//------------------------------------------------------------------------------------------------
	// 待ち終わりの予約が消えても、測れないままにならないように、時刻でも見る
	protected static bool IsFresh(notnull IEntity vehicle)
	{
		bool found;
		for (int i = s_aFresh.Count() - 1; i >= 0; i--)
		{
			if (!s_aFresh[i].m_Vehicle || System.GetTickCount(s_aFresh[i].m_iSpawnedMs) >= SPAWN_WAIT_MS)
				s_aFresh.Remove(i);
			else if (s_aFresh[i].m_Vehicle == vehicle)
				found = true;
		}

		return found;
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
		if (!vehicle || !SKM_Settings.Get().m_bVehicle || IsFresh(vehicle) || !IsArmored(vehicle) || !IsWhole(vehicle))
			return;

		ResourceName prefab = GetPrefab(vehicle);
		if (prefab.IsEmpty() || s_mReady.Contains(prefab))
			return;

		foreach (int i, SKM_ArmorJob job : s_aJobs)
		{
			if (job.m_sPrefab != prefab)
				continue;

			if (job.m_Vehicle != vehicle && !job.m_aOthers.Contains(vehicle))
				job.m_aOthers.Insert(vehicle);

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
			if (job.m_aOthers.IsEmpty())
			{
				s_aJobs.RemoveOrdered(0);
				return;
			}

			job.m_Vehicle = job.m_aOthers[0];
			job.m_aOthers.RemoveOrdered(0);
			job.m_Map = new SKM_ArmorMap();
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
		// 置いた後に手を加えた車両でも、元の prefab の名前を返す
		return SCR_ResourceNameUtils.GetPrefabName(vehicle);
	}

	//------------------------------------------------------------------------------------------------
	static bool IsArmored(notnull IEntity vehicle)
	{
		PerceivableComponent perceivable = PerceivableComponent.Cast(vehicle.FindComponent(PerceivableComponent));
		if (!perceivable)
			return false;

		return IsArmoredType(perceivable.GetUnitType());
	}

	//------------------------------------------------------------------------------------------------
	static bool IsArmoredType(EAIUnitType type)
	{
		return type == EAIUnitType.UnitType_VehicleMedium || type == EAIUnitType.UnitType_VehicleHeavy;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsWhole(notnull Vehicle vehicle)
	{
		DamageManagerComponent health = vehicle.GetDamageManager();
		return health && health.GetState() != EDamageState.DESTROYED;
	}
}
