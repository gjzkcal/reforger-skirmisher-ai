//! 分隊が使っている車両の記録に、この Mod の状態を持たせる
modded class SCR_AIGroupVehicle
{
	protected bool m_SKM_bTreatAsArmed;
	protected bool m_SKM_bShot;

	//------------------------------------------------------------------------------------------------
	// NOTE: 本体の VehicleUsageLogic は、乗組員を降ろす処理と、運ばれている歩兵を降ろす処理を、1つのメソッドに持つ。
	// 乗組員だけを留めるために、メソッドを丸ごと写す代わりに、その呼び出しの間だけ「武装がある」と答える。
	// 本体は、武装のある車両の乗組員を降ろさないので、歩兵を降ろす処理だけが働く
	override bool HasWeapon()
	{
		if (m_SKM_bTreatAsArmed)
			return true;

		return super.HasWeapon();
	}

	//------------------------------------------------------------------------------------------------
	// 本体は、この答えが偽の車両から、乗っている全員を降ろす (SCR_AILeaveStaticVehicles)。
	// 偽になる理由のうち、「軽い煙や濃い煙が出ている」だけを、この Mod は理由にしない
	override bool CanMove()
	{
		if (super.CanMove())
			return true;

		if (!SKM_Settings.Get().m_bVehicle || IsStatic())
			return false;

		return SCR_AIVehicleUsability.VehicleCanMove(m_Vehicle) && !SKM_VehicleFire.IsAboutToBurn(m_Vehicle);
	}

	//------------------------------------------------------------------------------------------------
	void SKM_SetTreatAsArmed(bool treatAsArmed)
	{
		m_SKM_bTreatAsArmed = treatAsArmed;
	}

	//------------------------------------------------------------------------------------------------
	//! 車両か乗組員が、撃たれたことがあるか
	bool SKM_WasShot()
	{
		return m_SKM_bShot;
	}

	//------------------------------------------------------------------------------------------------
	void SKM_SetShot()
	{
		m_SKM_bShot = true;
	}
}
