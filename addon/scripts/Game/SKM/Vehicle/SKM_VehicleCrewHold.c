//! 武装のない車両の乗組員を、撃たれるまで車内に留める。
//! 本体は、分隊が敵を認識した時点で、武装のない車両の乗組員を全員降ろす (SCR_AIVehicleCombatActivity.VehicleUsageLogic)。
//! この Mod は、車両か乗組員が撃たれるまで、降ろすのを待つ。
//! 1台の車両につき1つ作り、撃たれたら、車両の戦闘の処理に知らせる
class SKM_VehicleCrewHold
{
	protected SCR_AIVehicleCombatActivity m_Activity;
	protected SCR_AIGroupVehicle m_Vehicle;
	protected ref array<SCR_DamageManagerComponent> m_aWatched = {};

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
	void SKM_VehicleCrewHold(SCR_AIVehicleCombatActivity activity, SCR_AIGroupVehicle vehicle, notnull array<AIAgent> crew)
	{
		m_Activity = activity;
		m_Vehicle = vehicle;

		IEntity vehicleEntity = vehicle.GetEntity();
		if (vehicleEntity)
			Watch(vehicleEntity);

		// 屋根や装甲のない車両では、車体に当たらずに、乗組員だけが撃たれることがある
		foreach (AIAgent agent : crew)
		{
			if (!agent)
				continue;

			IEntity soldier = agent.GetControlledEntity();
			if (soldier)
				Watch(soldier);
		}

		SKM_Log.Line(string.Format("VEHICLE,HOLD,crew=%1", crew.Count()));
	}

	//------------------------------------------------------------------------------------------------
	void ~SKM_VehicleCrewHold()
	{
		Unwatch();
	}

	//------------------------------------------------------------------------------------------------
	protected void Watch(notnull IEntity entity)
	{
		SCR_DamageManagerComponent damageManager = SCR_DamageManagerComponent.GetDamageManager(entity);
		if (!damageManager)
			return;

		damageManager.GetOnDamage().Insert(OnDamage);
		m_aWatched.Insert(damageManager);
	}

	//------------------------------------------------------------------------------------------------
	protected void Unwatch()
	{
		foreach (SCR_DamageManagerComponent damageManager : m_aWatched)
		{
			if (damageManager)
				damageManager.GetOnDamage().Remove(OnDamage);
		}

		m_aWatched.Clear();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnDamage(BaseDamageContext damageContext)
	{
		if (!IsFromWeapon(damageContext.damageType))
			return;

		Unwatch();
		if (!m_Vehicle)
			return;

		m_Vehicle.SKM_SetShot();
		SKM_Log.Line("VEHICLE,RELEASE,reason=shot");
		if (m_Activity)
			m_Activity.SKM_OnHeldVehicleShot(m_Vehicle);
	}

	//------------------------------------------------------------------------------------------------
	//! 武器によるダメージか。ぶつけた、出血が続いている、などでは「撃たれた」と見ない
	protected bool IsFromWeapon(EDamageType type)
	{
		return type == EDamageType.KINETIC
			|| type == EDamageType.FRAGMENTATION
			|| type == EDamageType.PROCESSED_FRAGMENTATION
			|| type == EDamageType.EXPLOSIVE
			|| type == EDamageType.INCENDIARY;
	}
}
