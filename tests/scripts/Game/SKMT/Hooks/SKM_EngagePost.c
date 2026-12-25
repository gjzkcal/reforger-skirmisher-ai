//! 割り当てた場所に着けない兵士を作る
modded class SKM_EngagePost
{
	static bool s_bSKMT_NeverArrive;

	//------------------------------------------------------------------------------------------------
	override bool HasArrived()
	{
		return !s_bSKMT_NeverArrive && super.HasArrived();
	}
}
