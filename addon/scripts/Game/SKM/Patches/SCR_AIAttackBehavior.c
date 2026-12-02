//! 兵士が、敵を攻撃する行動。選ばれた時点を、分隊が「撃ち始めた」きっかけにする
modded class SCR_AIAttackBehavior
{
	//------------------------------------------------------------------------------------------------
	// NOTE: 本体のスクリプトには、AI が発砲した瞬間を伝える仕組みがない (1.9.0.37、2026-12-02 に調べた)。
	// 攻撃の行動が選ばれた時点で代える。本体は、この後、撃つ前に待つことがあるので (既定で 4秒)、実際の発砲より早い。
	// 撃ち方が「撃つな」の分隊は、選んでも撃たないので、除く (SCR_AIGroupUtilityComponent.SKM_MayFire)
	override void OnActionSelected()
	{
		super.OnActionSelected();
		if (m_Utility)
			SCR_AIGroupUtilityComponent.SKM_OnAttackSelected(m_Utility.GetOwner());
	}
}
