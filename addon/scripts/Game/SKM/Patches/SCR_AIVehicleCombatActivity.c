//! 車両を持つ分隊の戦闘の処理。武装のない車両の乗組員を、撃たれるまで降ろさない
modded class SCR_AIVehicleCombatActivity
{
	protected ref array<ref SKM_VehicleCrewHold> m_SKM_aHolds = {};

	//------------------------------------------------------------------------------------------------
	override void VehicleUsageLogic(SCR_AIGroupVehicle vehicle)
	{
		if (!SKM_VehicleCrewHold.ShouldHold(vehicle))
		{
			super.VehicleUsageLogic(vehicle);
			return;
		}

		// 元の処理は、降ろした兵士を、乗組員の組から外す。留める乗組員は、元の処理の前に控えておく
		array<AIAgent> crew = {};
		SKM_GetCrew(vehicle, crew);

		vehicle.SKM_SetTreatAsArmed(true);
		super.VehicleUsageLogic(vehicle);
		vehicle.SKM_SetTreatAsArmed(false);

		m_SKM_aHolds.Insert(new SKM_VehicleCrewHold(this, vehicle, crew));
	}

	//------------------------------------------------------------------------------------------------
	//! 留めていた車両が撃たれた。元の処理に戻して、乗組員を降ろす
	void SKM_OnHeldVehicleShot(SCR_AIGroupVehicle vehicle)
	{
		// 分隊が戦闘をやめていれば、何もしない。次に敵を認識したときに、元の処理が働く
		if (GetActionState() != EAIActionState.RUNNING)
			return;

		VehicleUsageLogic(vehicle);
	}

	//------------------------------------------------------------------------------------------------
	override void OnActionDeselected()
	{
		super.OnActionDeselected();
		m_SKM_aHolds.Clear();
	}

	//------------------------------------------------------------------------------------------------
	protected void SKM_GetCrew(SCR_AIGroupVehicle vehicle, notnull array<AIAgent> outCrew)
	{
		SCR_AIVehicleUsageComponent vehicleComp = vehicle.GetVehicleUsageComponent();
		if (!vehicleComp)
			return;

		array<ref SCR_AIGroupFireteam> fireteams = {};
		m_Utility.m_FireteamMgr.FindFireteamsOfVehicle(fireteams, vehicleComp, SCR_AIGroupFireteamVehicleCrew);
		array<AIAgent> members = {};
		foreach (SCR_AIGroupFireteam fireteam : fireteams)
		{
			fireteam.GetMembers(members);
			foreach (AIAgent agent : members)
			{
				outCrew.Insert(agent);
			}
		}
	}
}
