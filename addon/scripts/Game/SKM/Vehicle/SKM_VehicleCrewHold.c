//! 武装のない車両の乗組員を、撃たれるまで車内に留める。
//! 本体は、分隊が敵を認識した時点で、武装のない車両の乗組員を全員降ろす (SCR_AIVehicleCombatActivity.VehicleUsageLogic)。
//! この Mod は、車両か、乗っている兵士が撃たれるまで、降ろすのを待つ。
//! 1台の車両につき1つ作り、撃たれたら、車両の戦闘の処理に知らせる
class SKM_VehicleCrewHold
{
	protected SCR_AIVehicleCombatActivity m_Activity;
	protected SCR_AIGroupVehicle m_Vehicle;
	protected SCR_AIVehicleUsageComponent m_Usage;

	//------------------------------------------------------------------------------------------------
	//! この車両の乗組員を、今は降ろさずに留めるか
	static bool ShouldHold(SCR_AIGroupVehicle vehicle)
	{
		if (!vehicle || !SKM_Settings.Get().m_bVehicle)
			return false;

		// 武装のある車両の乗組員は、本体でも降りない
		if (vehicle.HasWeapon())
			return false;

		// 武装がなく、動けもしない車両では、何もできない。本体と同じく、降ろす
		if (!vehicle.CanMove())
			return false;

		// 留めるために、元の処理を「武装がある車両」として呼ぶ (SCR_AIGroupVehicle.HasWeapon の注記)。
		// 元の処理は、武装がある車両の運転手が、負傷しているか、意識がないと、運ばれている歩兵を運転席に呼ぶ。
		// 本体が武装のない車両ではしない動きなので、その場合は留めずに、本体の処理に任せる
		// (本体の SCR_AIVehicleCombatActivity.VehicleUsageLogic を読んで確かめた。1.9.0.37、2026-12-02)
		if (!IsFit(vehicle.GetDriver()))
			return false;

		// AI が操縦できない車両 (ヘリコプターなど) は、対象にしない。操縦席が複数あると、運転手を1人に決められない
		SCR_AIVehicleUsageComponent usage = vehicle.GetVehicleUsageComponent();
		return usage && usage.CanBePiloted() && !usage.SKM_WasShot();
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士が、負傷しておらず、意識があるか
	protected static bool IsFit(IEntity soldier)
	{
		if (!soldier || !SCR_AIDamageHandling.IsConscious(soldier))
			return false;

		// 負傷の状態は、AI の兵士にしかない。プレイヤーが運転しているときは、意識があるかだけで見る
		AIControlComponent control = AIControlComponent.Cast(soldier.FindComponent(AIControlComponent));
		if (!control)
			return true;

		SCR_ChimeraAIAgent agent = SCR_ChimeraAIAgent.Cast(control.GetControlAIAgent());
		if (!agent || !agent.m_InfoComponent)
			return true;

		return !agent.m_InfoComponent.HasUnitState(EUnitState.WOUNDED) && !agent.m_InfoComponent.HasUnitState(EUnitState.UNCONSCIOUS);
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
	//! ダメージを与えた相手が、分かっていて、受けた側の味方か。
	//! 降りて撃ち始めた味方の弾が、後ろの車両に当たることがある。それを「撃たれた」と数えると、敵が撃っていないのに、乗組員が降りる
	//! (2026-12-02 に、専用サーバーで起きた)。相手が分からないダメージ (地雷など) は、味方からとは見ない。
	//! 受けた側が車両のときは、車両の陣営と比べる。本体は、車両の陣営を、乗り込んだ兵士の陣営に合わせるので
	//! (SCR_VehicleFactionAffiliationComponent.OnCompartmentEntered。1.9.0.37、2026-12-02 に読んで確かめた)、兵士が乗っている間は、乗員の陣営と同じ
	static bool IsFromFriend(BaseDamageContext damageContext, IEntity victim)
	{
		if (!victim || !damageContext.instigator)
			return false;

		IEntity instigator = damageContext.instigator.GetInstigatorEntity();
		if (!instigator)
			return false;

		Faction victimFaction = SCR_AIFactionHandling.GetEntityFaction(victim);
		Faction instigatorFaction = SCR_AIFactionHandling.GetEntityFaction(instigator);
		if (!victimFaction || !instigatorFaction)
			return false;

		return victimFaction == instigatorFaction || victimFaction.IsFactionFriendly(instigatorFaction);
	}

	//------------------------------------------------------------------------------------------------
	//! 車両に乗っている兵士が撃たれたことを、車両の記録に残す。兵士がどの分隊かは、問わない
	static void MarkShot(IEntity vehicleEntity)
	{
		if (!vehicleEntity)
			return;

		SCR_AIVehicleUsageComponent usage = SCR_AIVehicleUsageComponent.Cast(vehicleEntity.FindComponent(SCR_AIVehicleUsageComponent));
		if (usage)
			usage.SKM_SetShot();
	}

	//------------------------------------------------------------------------------------------------
	void SKM_VehicleCrewHold(SCR_AIVehicleCombatActivity activity, SCR_AIGroupVehicle vehicle, notnull array<AIAgent> crew)
	{
		m_Activity = activity;
		m_Vehicle = vehicle;
		// 車体の被弾も、乗っている兵士の被弾も、車両の記録 (SCR_AIVehicleUsageComponent) に集まる
		m_Usage = vehicle.GetVehicleUsageComponent();
		if (m_Usage)
			m_Usage.SKM_GetOnShot().Insert(OnVehicleShot);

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
		if (m_Usage)
			m_Usage.SKM_GetOnShot().Remove(OnVehicleShot);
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
