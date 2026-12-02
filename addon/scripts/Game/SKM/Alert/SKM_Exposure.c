//! 分隊が、敵に位置を知られたか (露呈) を、本体から拾った出来事で決める。
//! 敵が、こちらを見たかどうかは、読まない。敵の側の知覚を読むと、この分隊が実際には知りえないことを使うことになる。
//! 分隊が「見つかった」と知れるのは、撃たれたときと、自分から撃って、音で位置を知らせたとき
class SKM_Exposure
{
	//------------------------------------------------------------------------------------------------
	//! 分隊が、敵から撃たれた
	static void OnShotAt(notnull SCR_AIGroupUtilityComponent utility, float nowMs)
	{
		vector pos;
		if (SKM_AlertEvents.GetSquadPos(utility, pos))
			utility.SKM_GetState().Expose(SKM_EExposeReason.SHOT_AT, pos, nowMs);
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士が、撃つ行動を取っている。その武器の音で位置を知られる距離の中に、分隊が知っている敵がいれば、露呈する
	static void OnFiring(notnull SCR_AIGroupUtilityComponent utility, SCR_ChimeraAIAgent shooter, float nowMs)
	{
		if (!shooter || GetNearestKnownEnemyM(utility) > GetExposingRangeM(shooter))
			return;

		vector pos;
		if (SKM_AlertEvents.GetSquadPos(utility, pos))
			utility.SKM_GetState().Expose(SKM_EExposeReason.FIRED, pos, nowMs);
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士が、今持っている武器を撃つと、位置を知られる距離
	static float GetExposingRangeM(notnull SCR_ChimeraAIAgent shooter)
	{
		if (!shooter.m_UtilityComponent || !shooter.m_UtilityComponent.m_CombatComponent)
			return SKM_AlertTuning.s_fExposeSmallArmsM;

		SCR_AICombatComponent combat = shooter.m_UtilityComponent.m_CombatComponent;
		BaseWeaponComponent weapon = combat.GetCurrentWeapon();
		if (weapon)
		{
			BaseMuzzleComponent muzzle = weapon.GetCurrentMuzzle();
			if (muzzle && muzzle.IsMuzzleSuppressed())
				return SKM_AlertTuning.s_fExposeSuppressedM;
		}

		EWeaponType type = combat.GetCurrentWeaponType();
		if (type == EWeaponType.WT_MACHINEGUN || type == EWeaponType.WT_ROCKETLAUNCHER || type == EWeaponType.WT_GRENADELAUNCHER || type == EWeaponType.WT_AUTOCANNON)
			return SKM_AlertTuning.s_fExposeHeavyM;

		return SKM_AlertTuning.s_fExposeSmallArmsM;
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊が知っている、生きている敵のうち、いちばん近いものまでの距離。知っている敵がいなければ、とても大きい値
	static float GetNearestKnownEnemyM(notnull SCR_AIGroupUtilityComponent utility)
	{
		float nearest = float.MAX;
		if (!utility.m_Perception)
			return nearest;

		foreach (SCR_AIGroupTargetCluster cluster : utility.m_Perception.m_aTargetClusters)
		{
			if (!cluster || !cluster.m_State || cluster.m_State.m_iCountAlive <= 0)
				continue;

			if (cluster.m_State.m_fDistMin < nearest)
				nearest = cluster.m_State.m_fDistMin;
		}

		return nearest;
	}
}
