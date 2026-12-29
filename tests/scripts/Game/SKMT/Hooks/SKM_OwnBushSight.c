//! テストの間だけ、選んだ武器を、榴弾のように、銃ではないと見せる。本体が、兵士に小銃の下のグレネードランチャーを選ばせる場面を、狙って作れないため。
//! 撃つなという命令と、射線の味方を、ないことにして尋ねられるようにもする。どの敵を調べたかも、ケースに伝える
modded class SKM_OwnBushSight
{
	//------------------------------------------------------------------------------------------------
	override protected bool IsGunSelected(notnull SCR_AICombatComponent combat)
	{
		SKMT_OwnBushCase bushCase = SKMT_OwnBushCase.Cast(SKMT_Runner.GetCurrentCase());
		return super.IsGunSelected(combat) && !(bushCase && bushCase.PretendsLauncher());
	}

	//------------------------------------------------------------------------------------------------
	override protected bool IsFireForbidden(notnull SCR_AICombatComponent combat, notnull BaseTarget target)
	{
		SKMT_OwnBushCase bushCase = SKMT_OwnBushCase.Cast(SKMT_Runner.GetCurrentCase());
		return super.IsFireForbidden(combat, target) && !(bushCase && bushCase.IgnoresOrders());
	}

	//------------------------------------------------------------------------------------------------
	//! 味方の確認だけの答え。撃ってよいかでは、本体の判定がたまたま止めた回と、見分けられない
	bool SKMT_IsFriendTowards(notnull SCR_AICombatComponent combat, notnull BaseTarget target)
	{
		return IsFriendTowards(combat, target.GetLastSeenPosition() + Vector(0, 1, 0));
	}

	//------------------------------------------------------------------------------------------------
	override protected void Look(notnull ChimeraCharacter body, notnull BaseTarget target, float nowMs)
	{
		super.Look(body, target, nowMs);
		SKMT_OwnBushCase bushCase = SKMT_OwnBushCase.Cast(SKMT_Runner.GetCurrentCase());
		if (bushCase)
			bushCase.CountLook(body, target.GetTargetEntity());
	}

	//------------------------------------------------------------------------------------------------
	//! 最後に見た場所を撃つ秒数が、本体と同じか。小銃、機関銃、35 m 未満、脅威が低いとき
	static bool SKMT_HasFireLimits()
	{
		return float.AlmostEqual(GetFireLimitS(EWeaponType.WT_RIFLE, 50, 1), 7, 0.01)
			&& float.AlmostEqual(GetFireLimitS(EWeaponType.WT_RIFLE, 34, 1), 20, 0.01)
			&& float.AlmostEqual(GetFireLimitS(EWeaponType.WT_MACHINEGUN, 50, 1), 14, 0.01)
			&& float.AlmostEqual(GetFireLimitS(EWeaponType.WT_MACHINEGUN, 34, 1), 14, 0.01)
			&& float.AlmostEqual(GetFireLimitS(EWeaponType.WT_RIFLE, 50, 0.5), 3.5, 0.01)
			&& float.AlmostEqual(GetFireLimitS(EWeaponType.WT_RIFLE, 50, 0), 2, 0.01);
	}
}
