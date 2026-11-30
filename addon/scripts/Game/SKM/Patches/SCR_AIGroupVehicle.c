//! 分隊が使っている車両の記録に、この Mod の状態を持たせる
modded class SCR_AIGroupVehicle
{
	protected bool m_SKM_bTreatAsArmed;
	protected bool m_SKM_bShot;
	protected SCR_DamageManagerComponent m_SKM_DamageManager;
	protected ref ScriptInvokerVoid m_SKM_OnShot;

	//------------------------------------------------------------------------------------------------
	void SCR_AIGroupVehicle(notnull SCR_AIVehicleUsageComponent vehicleUsageComp)
	{
		// 撃たれたことは、分隊が戦闘の行動を選んでいない間も、記録する。
		// 戦闘の行動は、敵を 20秒見失うと外れる。その間に撃たれた車両を、次の戦闘で「まだ撃たれていない」と見ないため
		if (!m_Vehicle || !SKM_Settings.Get().m_bVehicle)
			return;

		m_SKM_DamageManager = SCR_DamageManagerComponent.GetDamageManager(m_Vehicle);
		if (m_SKM_DamageManager)
			m_SKM_DamageManager.GetOnDamage().Insert(SKM_OnVehicleDamage);
	}

	//------------------------------------------------------------------------------------------------
	void ~SCR_AIGroupVehicle()
	{
		if (m_SKM_DamageManager)
			m_SKM_DamageManager.GetOnDamage().Remove(SKM_OnVehicleDamage);
	}

	//------------------------------------------------------------------------------------------------
	// NOTE: 本体の VehicleUsageLogic は、乗組員を降ろす処理と、運ばれている歩兵を降ろす処理を、1つのメソッドに持つ。
	// 乗組員だけを留めるために、メソッドを丸ごと写す代わりに、その呼び出しの間だけ「武装がある」と答える。
	// 本体は、武装のある車両の乗組員を降ろさないので、歩兵を降ろす処理だけが働く。
	// 本体でこのメソッドを呼ぶのは、VehicleUsageLogic の1か所だけ (1.9.0.37、2026-12-01 に確かめた)
	override bool HasWeapon()
	{
		if (m_SKM_bTreatAsArmed)
			return true;

		return super.HasWeapon();
	}

	//------------------------------------------------------------------------------------------------
	// 本体は、この答えが偽の車両から、乗っている全員を降ろす (SCR_AILeaveStaticVehicles)。
	// 偽になる理由のうち、「軽い煙や濃い煙が出ている」だけを、この Mod は理由にしない。
	// 本体は、同じ答えを、歩いている兵士を車両に乗せる判定 (SCR_AIOccupyMovableVehicles) にも使う。
	// 運転手のいない車両では、本体の答えのままにして、煙の出ている車両へ、新しく乗り込ませない
	override bool CanMove()
	{
		if (super.CanMove())
			return true;

		if (!SKM_Settings.Get().m_bVehicle || IsStatic() || !GetDriver())
			return false;

		return SCR_AIVehicleUsability.VehicleCanMove(m_Vehicle) && !SKM_VehicleFire.IsAboutToBurn(m_Vehicle);
	}

	//------------------------------------------------------------------------------------------------
	void SKM_SetTreatAsArmed(bool treatAsArmed)
	{
		m_SKM_bTreatAsArmed = treatAsArmed;
	}

	//------------------------------------------------------------------------------------------------
	//! 車両か、乗っている兵士が、撃たれたことがあるか。
	//! 一度撃たれた車両は、敵に狙われる的として扱い、その後は、本体と同じく、戦闘が始まった時点で乗組員を降ろす。
	//! 修理や、乗組員の交代では、戻さない
	bool SKM_WasShot()
	{
		return m_SKM_bShot;
	}

	//------------------------------------------------------------------------------------------------
	void SKM_SetShot()
	{
		if (m_SKM_bShot)
			return;

		m_SKM_bShot = true;
		if (m_SKM_OnShot)
			m_SKM_OnShot.Invoke();
	}

	//------------------------------------------------------------------------------------------------
	ScriptInvokerVoid SKM_GetOnShot()
	{
		if (!m_SKM_OnShot)
			m_SKM_OnShot = new ScriptInvokerVoid();

		return m_SKM_OnShot;
	}

	//------------------------------------------------------------------------------------------------
	protected void SKM_OnVehicleDamage(BaseDamageContext damageContext)
	{
		if (SKM_VehicleCrewHold.IsFromWeapon(damageContext.damageType))
			SKM_SetShot();
	}
}
