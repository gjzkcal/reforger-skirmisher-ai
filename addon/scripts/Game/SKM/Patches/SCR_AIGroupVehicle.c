//! 分隊が使っている車両の記録に、この Mod の状態を持たせる
modded class SCR_AIGroupVehicle
{
	protected bool m_SKM_bTreatAsArmed;

	//------------------------------------------------------------------------------------------------
	// NOTE: 本体の VehicleUsageLogic は、乗組員を降ろす処理と、運ばれている歩兵を降ろす処理を、1つのメソッドに持つ。
	// 乗組員だけを留めるために、メソッドを丸ごと写す代わりに、その呼び出しの間だけ「武装がある」と答える。
	// 本体は、武装のある車両の乗組員を降ろさず、歩兵を降ろす。
	// 本体は、武装のある車両では、運転手が負傷しているときに、歩兵を運転席に呼ぶこともする (1.9.0.37、2026-12-02 に読んで確かめた)。
	// その動きを武装のない車両に持ち込まないよう、留めるのは、運転手が無事なときに限っている (SKM_VehicleCrewHold.ShouldHold)。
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
}
