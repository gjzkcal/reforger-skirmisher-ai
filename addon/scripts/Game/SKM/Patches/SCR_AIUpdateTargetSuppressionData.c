modded class SCR_AIUpdateTargetSuppressionData
{
	//------------------------------------------------------------------------------------------------
	// 撃つのを待つと決めるのは、撃つ行動が選ばれた後なので、次に選び直すまで (0.5秒ほど)、その行動が続く。
	// 見えている敵を撃つ行動は、撃ち方の指定を、撃つ直前にも見る (SCR_AIUpdateTargetAttackData) が、制圧射撃は見ないので、その間に撃つ
	// (1.9.0.37、2026-12-25 に、専用サーバーで確かめた)
	override int ResolveFireTree(bool targetVisible)
	{
		int tree = super.ResolveFireTree(targetVisible);
		if (tree == FIRE_TREE_SUPPRESSIVE && SKM_AlertEvents.IsHoldingFire(m_UtilityComponent.GetOwner()))
			return FIRE_TREE_LOOK;

		return tree;
	}
}
