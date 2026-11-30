//! 武装のない車両の乗組員を、撃たれるまで車内に留める。
//! 本体は、分隊が敵を認識した時点で、武装のない車両の乗組員を全員降ろす (SCR_AIVehicleCombatActivity.VehicleUsageLogic)。
//! この Mod は、車両か乗組員が撃たれるまで、降ろすのを待つ。
//! 1台の車両につき1つ作り、撃たれたら、車両の戦闘の処理に知らせる
class SKM_VehicleCrewHold
{
	protected SCR_AIVehicleCombatActivity m_Activity;
	protected SCR_AIGroupVehicle m_Vehicle;
	protected ref array<SCR_DamageManagerComponent> m_aWatchedCrew = {};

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
	void SKM_VehicleCrewHold(SCR_AIVehicleCombatActivity activity, SCR_AIGroupVehicle vehicle, notnull array<AIAgent> crew)
	{
		m_Activity = activity;
		m_Vehicle = vehicle;
		// 車体が撃たれたことは、車両の記録が見ている
		vehicle.SKM_GetOnShot().Insert(OnVehicleShot);

		// 屋根や装甲のない車両では、車体に当たらずに、乗組員だけが撃たれることがある
		foreach (AIAgent agent : crew)
		{
			if (!agent)
				continue;

			IEntity soldier = agent.GetControlledEntity();
			if (!soldier)
				continue;

			SCR_DamageManagerComponent damageManager = SCR_DamageManagerComponent.GetDamageManager(soldier);
			if (!damageManager)
				continue;

			damageManager.GetOnDamage().Insert(OnCrewDamage);
			m_aWatchedCrew.Insert(damageManager);
		}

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

		foreach (SCR_DamageManagerComponent damageManager : m_aWatchedCrew)
		{
			if (damageManager)
				damageManager.GetOnDamage().Remove(OnCrewDamage);
		}

		m_aWatchedCrew.Clear();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnCrewDamage(BaseDamageContext damageContext)
	{
		// 車両の記録に伝える。そこから、OnVehicleShot が呼ばれる
		if (IsFromWeapon(damageContext.damageType) && m_Vehicle)
			m_Vehicle.SKM_SetShot();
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
