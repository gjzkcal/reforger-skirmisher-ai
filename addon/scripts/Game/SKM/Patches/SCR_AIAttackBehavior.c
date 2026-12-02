//! 兵士が、敵を攻撃する行動。選ばれた時点を、分隊が「撃ち始めた」きっかけにする
modded class SCR_AIAttackBehavior
{
	//------------------------------------------------------------------------------------------------
	// NOTE: 本体のスクリプトには、AI が発砲した瞬間を伝える仕組みがない (1.9.0.37、2026-12-02 に調べた)。
	// 攻撃の行動が選ばれた時点で代える。本体は、新しく敵を狙うときに、撃つ前に待つので (脅威と距離で決まり、長くて2秒余り。
	// SCR_AIAttackBehavior.InitWaitTime)、実際の発砲より、少し早い。
	// 撃ち方が「撃つな」の分隊は、選んでも撃たないので、除く (SKM_SquadAlertSensors.MayFire)
	override void OnActionSelected()
	{
		super.OnActionSelected();
		if (m_Utility)
			SCR_AIGroupUtilityComponent.SKM_OnAttackSelected(m_Utility.GetOwner());
	}
}
