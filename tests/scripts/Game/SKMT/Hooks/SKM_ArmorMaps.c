//! 表は、ケースをまたいで残る。ケースごとに、測る前から始められるようにする
modded class SKM_ArmorMaps
{
	//------------------------------------------------------------------------------------------------
	static void SKMT_Forget()
	{
		s_mReady.Clear();
		s_aJobs.Clear();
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
}
