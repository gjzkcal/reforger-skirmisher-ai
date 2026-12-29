//! 装填を待つ砲手が、撃とうとしたかを、ケースに伝える
modded class SCR_AIUpdateTargetAttackData
{
	//------------------------------------------------------------------------------------------------
	override int ResolveFireTree(BaseTarget target, bool visible, bool weaponReady, out float fireRate)
	{
		int tree = super.ResolveFireTree(target, visible, weaponReady, fireRate);
		SKMT_ReloadCase reloadCase = SKMT_ReloadCase.Cast(SKMT_Runner.GetCurrentCase());
		if (reloadCase)
			reloadCase.NoteFireTree(m_CombatComponent, tree == FIRE_TREE_SINGLE || tree == FIRE_TREE_BURST || tree == FIRE_TREE_SUPPRESSIVE);

		return tree;
	}
}
