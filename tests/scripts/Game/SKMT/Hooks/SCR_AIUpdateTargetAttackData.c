//! 装填を待つ砲手が、撃とうとしたかを、ケースに伝える。弾の選び方のケースでは、攻撃の途中で砲が替わったところに見せる
modded class SCR_AIUpdateTargetAttackData
{
	protected bool m_bSKMT_AimsAnew;

	//------------------------------------------------------------------------------------------------
	override void ResolveAimpointTypes(notnull BaseTarget target, out EAimPointType aimpointType0, out EAimPointType aimpointType1)
	{
		super.ResolveAimpointTypes(target, aimpointType0, aimpointType1);
		m_bSKMT_AimsAnew = aimpointType0 == EAimPointType.NORMAL;
	}

	//------------------------------------------------------------------------------------------------
	override int ResolveFireTree(BaseTarget target, bool visible, bool weaponReady, out float fireRate)
	{
		SKMT_AmmoCase ammoCase = SKMT_AmmoCase.Cast(SKMT_Runner.GetCurrentCase());
		bool isSwitched = ammoCase && ammoCase.TakeSwitch(m_CombatComponent);
		if (isSwitched)
		{
			m_SKM_Replacement = ammoCase.GetOldReplacement();
			m_bWeaponHasBurstOrAuto = false;
			m_bSKMT_AimsAnew = false;
		}

		int ammoBefore = m_iSKM_CrowdAmmo;
		int tree = super.ResolveFireTree(target, visible, weaponReady, fireRate);
		if (isSwitched)
			ammoCase.NoteSwitch(m_bWeaponHasBurstOrAuto, m_bSKMT_AimsAnew);

		SKMT_ReloadCase reloadCase = SKMT_ReloadCase.Cast(SKMT_Runner.GetCurrentCase());
		if (reloadCase)
			reloadCase.NoteFireTree(m_CombatComponent, tree == FIRE_TREE_SINGLE || tree == FIRE_TREE_BURST || tree == FIRE_TREE_SUPPRESSIVE);

		SKMT_CrowdCase crowdCase = SKMT_CrowdCase.Cast(SKMT_Runner.GetCurrentCase());
		if (crowdCase)
			crowdCase.NoteFireTree(m_CombatComponent, tree == FIRE_TREE_SINGLE || tree == FIRE_TREE_BURST || tree == FIRE_TREE_SUPPRESSIVE, m_iSKM_CrowdAmmo < ammoBefore);

		return tree;
	}
}
