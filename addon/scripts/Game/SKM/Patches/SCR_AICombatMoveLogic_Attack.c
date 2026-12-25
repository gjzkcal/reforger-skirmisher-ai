//! 攻撃の間の移動。隠れてから撃ち始めた兵士を、少しの間、撃つ位置に留まらせる
modded class SCR_AICombatMoveLogic_Attack
{
	//------------------------------------------------------------------------------------------------
	// 本体は、攻撃を始めるときに、30 m 以内の別の遮蔽物へ、狙わずに走る (1.9.0.37、2026-12-25 に読んで確かめた)。
	// そのままでは、撃つ位置に着いた兵士が、撃つ前に、そこを離れる
	override protected bool MoveToNextPosCondition()
	{
		SCR_ChimeraAIAgent soldier;
		if (m_Utility)
			soldier = SCR_ChimeraAIAgent.Cast(m_Utility.GetOwner());

		if (soldier && soldier.SKM_MustStay())
			return false;

		return super.MoveToNextPosCondition();
	}
}
