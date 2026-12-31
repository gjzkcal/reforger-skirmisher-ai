//! 表は、ケースをまたいで残る。ケースごとに、測る前から始められるようにする
modded class SKM_ArmorMaps
{
	//------------------------------------------------------------------------------------------------
	//! 出したばかりの車両の、待つ時間が過ぎたのに、待ち終わりの予約が来ていないことにする
	static void SKMT_LoseWait()
	{
		foreach (SKM_FreshVehicle fresh : s_aFresh)
		{
			fresh.m_iSpawnedMs = fresh.m_iSpawnedMs - SPAWN_WAIT_MS;
		}
	}

	//------------------------------------------------------------------------------------------------
	static void SKMT_Forget()
	{
		s_mReady.Clear();
		s_aJobs.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! 表を取り上げて、まだ測っていないことにする。SKMT_Put で戻す
	static SKM_ArmorMap SKMT_Take(notnull IEntity vehicle)
	{
		SKM_ArmorMap armor = s_mReady.Get(GetPrefab(vehicle));
		s_mReady.Remove(GetPrefab(vehicle));
		return armor;
	}

	//------------------------------------------------------------------------------------------------
	static void SKMT_Put(notnull IEntity vehicle, notnull SKM_ArmorMap armor)
	{
		s_aJobs.Clear();
		s_mReady.Set(GetPrefab(vehicle), armor);
	}

	//------------------------------------------------------------------------------------------------
	static bool SKMT_IsMeasuring()
	{
		return !s_aJobs.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	//! Find と違って、測る順番に入れない
	static bool SKMT_IsReady(notnull IEntity vehicle)
	{
		return s_mReady.Contains(GetPrefab(vehicle));
	}

	//------------------------------------------------------------------------------------------------
	//! 今、測っている車両。なければ null
	static Vehicle SKMT_GetMeasured()
	{
		if (s_aJobs.IsEmpty())
			return null;

		return s_aJobs[0].m_Vehicle;
	}

	//------------------------------------------------------------------------------------------------
	//! 今の車両を、どこまで測ったか
	static int SKMT_GetProgress()
	{
		if (s_aJobs.IsEmpty())
			return 0;

		return s_aJobs[0].m_Map.SKMT_GetProgress();
	}

	//------------------------------------------------------------------------------------------------
	//! この車種が、測る順番に入っているか
	static bool SKMT_IsWaiting(notnull IEntity vehicle)
	{
		foreach (SKM_ArmorJob job : s_aJobs)
		{
			if (job.m_sPrefab == GetPrefab(vehicle))
				return true;
		}

		return false;
	}
}
