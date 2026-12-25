modded class SCR_AIUpdateTargetSuppressionData
{
	// 撃つのを待たせている兵士が、制圧射撃の的を見通せたのに、撃たなかった回数
	static int s_iSKMT_Held;

	//------------------------------------------------------------------------------------------------
	override int ResolveFireTree(bool targetVisible)
	{
		int tree = super.ResolveFireTree(targetVisible);
		if (targetVisible && tree == FIRE_TREE_LOOK && !m_PerceptionComponent.GetFriendlyInLineOfFire() && SKM_AlertEvents.IsHoldingFire(m_UtilityComponent.GetOwner()))
			s_iSKMT_Held++;

		return tree;
	}
}
