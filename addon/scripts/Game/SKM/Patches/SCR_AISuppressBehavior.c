//! 兵士が、敵のいそうな場所を撃つ、制圧射撃の行動。選ばれた時点を、分隊が「撃ち始めた」きっかけにする
modded class SCR_AISuppressBehavior
{
	//------------------------------------------------------------------------------------------------
	// 本体では、制圧射撃の行動は、見えている敵を撃つ行動 (SCR_AIAttackBehavior) を継いでいない。そちらの書き換えだけでは、
	// 姿を見ていない敵を撃ち続けている分隊を、撃っている、と読めない (1.9.0.37、2026-12-02 に、本体のスクリプトで確かめた)。
	// 本体は、行動のポートの名前を引くために、兵士のいない行動を1つ作るので、m_Utility が空のことがある
	override void OnActionSelected()
	{
		super.OnActionSelected();
		if (m_Utility)
			SKM_AlertEvents.OnAttackSelected(m_Utility.GetOwner(), this);
	}
}
