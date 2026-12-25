//! 制圧射撃の間の移動。隠れてから撃ち始めた兵士を、少しの間、撃つ位置に留まらせる
modded class SCR_AICombatMoveLogic_Suppressive
{
	//------------------------------------------------------------------------------------------------
	// 本体は、遮蔽物に入ったと本体が見ていない兵士を、制圧射撃の始めに、別の所へ動かす (1.9.0.37、2026-12-25 に読んで確かめた)。
	// この Mod が選んだ位置に着いた兵士は、本体からは、遮蔽物に入っていないように見える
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
