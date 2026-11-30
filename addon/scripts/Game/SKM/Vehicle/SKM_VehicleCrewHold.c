//! 武装のない車両の乗組員を、撃たれるまで車内に留める。
//! 本体は、分隊が敵を認識した時点で、武装のない車両の乗組員を全員降ろす (SCR_AIVehicleCombatActivity.VehicleUsageLogic)。
//! この Mod は、車両か、乗っている兵士が撃たれるまで、降ろすのを待つ。
//! 1台の車両につき1つ作り、撃たれたら、車両の戦闘の処理に知らせる
class SKM_VehicleCrewHold
{
	protected SCR_AIVehicleCombatActivity m_Activity;
	protected SCR_AIGroupVehicle m_Vehicle;

	//------------------------------------------------------------------------------------------------
	//! この車両の乗組員を、今は降ろさずに留めるか
	static bool ShouldHold(SCR_AIGroupVehicle vehicle)
	{
		if (!vehicle || !SKM_Settings.Get().m_bVehicle)
			return false;

		// 武装のある車両の乗組員は、本体でも降りない
		if (vehicle.HasWeapon())
			return false;

		return !vehicle.SKM_WasShot();
	}

	//------------------------------------------------------------------------------------------------
	//! 武器によるダメージか。ぶつけた、出血が続いている、などでは「撃たれた」と見ない
	static bool IsFromWeapon(EDamageType type)
	{
		return type == EDamageType.KINETIC
			|| type == EDamageType.FRAGMENTATION
			|| type == EDamageType.PROCESSED_FRAGMENTATION
			|| type == EDamageType.EXPLOSIVE
			|| type == EDamageType.INCENDIARY;
	}

	//------------------------------------------------------------------------------------------------
	//! 車両に乗っている兵士が撃たれたことを、その分隊の、車両の記録に残す
	static void MarkShot(AIAgent agent, IEntity vehicleEntity)
	{
		if (!agent || !vehicleEntity)
			return;

		SCR_AIGroup group = SCR_AIGroup.Cast(agent.GetParentGroup());
		if (!group)
			return;

		SCR_AIGroupUtilityComponent utility = group.GetGroupUtilityComponent();
		if (!utility || !utility.m_VehicleMgr)
			return;

		SCR_AIGroupVehicle vehicle = utility.m_VehicleMgr.FindVehicle(vehicleEntity);
		if (vehicle)
			vehicle.SKM_SetShot();
	}

	//------------------------------------------------------------------------------------------------
	void SKM_VehicleCrewHold(SCR_AIVehicleCombatActivity activity, SCR_AIGroupVehicle vehicle, notnull array<AIAgent> crew)
	{
		m_Activity = activity;
		m_Vehicle = vehicle;
		// 車体が撃たれたことは、車両の記録が、乗っている兵士が撃たれたことは、兵士の戦闘のコンポーネントが見ていて、
		// どちらも、車両の記録に集まる
		vehicle.SKM_GetOnShot().Insert(OnVehicleShot);

		SKM_Log.Line(string.Format("VEHICLE,HOLD,crew=%1", crew.Count()));
	}

	//------------------------------------------------------------------------------------------------
	void ~SKM_VehicleCrewHold()
	{
		Unwatch();
	}

	//------------------------------------------------------------------------------------------------
	protected void Unwatch()
	{
		if (m_Vehicle)
			m_Vehicle.SKM_GetOnShot().Remove(OnVehicleShot);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnVehicleShot()
	{
		Unwatch();
		SKM_Log.Line("VEHICLE,RELEASE,reason=shot");
		if (m_Activity && m_Vehicle)
			m_Activity.SKM_OnHeldVehicleShot(m_Vehicle);
	}
}
