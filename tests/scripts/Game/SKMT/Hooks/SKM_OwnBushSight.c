//! テストの間だけ、選んだ武器を、榴弾や手りゅう弾のように見せる。本体が、兵士に小銃の下のグレネードランチャーを選ばせる場面を、狙って作れないため。
//! 撃つなという命令、射線の味方、敵がじかに見えていることを、変えて尋ねられるようにもする。どの敵を調べたかも、ケースに伝える
modded class SKM_OwnBushSight
{
	//------------------------------------------------------------------------------------------------
	protected SKMT_OwnBushCase SKMT_GetCase()
	{
		return SKMT_OwnBushCase.Cast(SKMT_Runner.GetCurrentCase());
	}

	//------------------------------------------------------------------------------------------------
	override protected bool IsGunSelected(notnull SCR_AICombatComponent combat)
	{
		SKMT_OwnBushCase bushCase = SKMT_GetCase();
		return super.IsGunSelected(combat) && !(bushCase && bushCase.PretendsLauncher());
	}

	//------------------------------------------------------------------------------------------------
	override protected bool IsGrenadeSelected(notnull SCR_AICombatComponent combat)
	{
		SKMT_OwnBushCase bushCase = SKMT_GetCase();
		return super.IsGrenadeSelected(combat) || (bushCase && bushCase.PretendsGrenade());
	}

	//------------------------------------------------------------------------------------------------
	override protected bool IsSeenOpenly(notnull BaseTarget target)
	{
		SKMT_OwnBushCase bushCase = SKMT_GetCase();
		return super.IsSeenOpenly(target) || (bushCase && bushCase.PretendsOpen(m_Body));
	}

	//------------------------------------------------------------------------------------------------
	override protected bool IsFireForbidden(notnull SCR_AICombatComponent combat, notnull BaseTarget target)
	{
		SKMT_OwnBushCase bushCase = SKMT_GetCase();
		return super.IsFireForbidden(combat, target) && !(bushCase && bushCase.IgnoresOrders());
	}

	//------------------------------------------------------------------------------------------------
	override protected bool IsFriendAhead()
	{
		SKMT_OwnBushCase bushCase = SKMT_GetCase();
		return super.IsFriendAhead() && !(bushCase && bushCase.IgnoresFriendAhead());
	}

	//------------------------------------------------------------------------------------------------
	override protected bool HasFriendTowards(notnull SCR_AICombatComponent combat, notnull BaseTarget target)
	{
		SKMT_OwnBushCase bushCase = SKMT_GetCase();
		return super.HasFriendTowards(combat, target) && !(bushCase && bushCase.IgnoresFriendTowards());
	}

	//------------------------------------------------------------------------------------------------
	//! 味方の確認だけの答え。撃ってよいかでは、本体の判定がたまたま止めた回と、見分けられない
	bool SKMT_IsFriendTowards(notnull SCR_AICombatComponent combat, notnull BaseTarget target)
	{
		return IsFriendTowards(combat, target.GetLastSeenPosition() + Vector(0, 1, 0));
	}

	//------------------------------------------------------------------------------------------------
	bool SKMT_IsFriendAhead()
	{
		return super.IsFriendAhead();
	}

	//------------------------------------------------------------------------------------------------
	//! 撃つ判断と同じ、少しの間使い回す答え
	bool SKMT_HasFriendTowards(notnull SCR_AICombatComponent combat, notnull BaseTarget target)
	{
		return HasFriendTowards(combat, target);
	}

	//------------------------------------------------------------------------------------------------
	//! 茂み越しに見た敵を、1人でも覚えているか
	bool SKMT_RemembersAny()
	{
		return !m_aSeenThrough.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	//! 直前に IsFriendTowards を呼んで、兵士の AI を控えさせてから尋ねる
	bool SKMT_IsLivingFriend(notnull IEntity entity)
	{
		return IsLivingFriend(entity);
	}

	//------------------------------------------------------------------------------------------------
	bool SKMT_IsBehindGrass(vector eye, vector enemyEye)
	{
		return IsBehindGrass(eye, enemyEye);
	}

	//------------------------------------------------------------------------------------------------
	//! 敵の頭と胸への線が、そばの茂みを除いて、どちらも通るか。草は見ない
	bool SKMT_IsLineClear(vector eye, notnull ChimeraCharacter enemy)
	{
		return ClearShare(eye, enemy.EyePosition()) >= 1 && ClearShare(eye, vector.Lerp(enemy.GetOrigin(), enemy.EyePosition(), 0.7)) >= 1;
	}

	//------------------------------------------------------------------------------------------------
	//! 目のそばに、自分の茂みとみる物が、いくつあるか
	int SKMT_CountBushes(vector eye)
	{
		m_aBushes.Clear();
		FindBushes(eye);
		return m_aBushes.Count();
	}

	//------------------------------------------------------------------------------------------------
	override protected void Look(notnull ChimeraCharacter body, notnull BaseTarget target, float nowMs)
	{
		super.Look(body, target, nowMs);
		SKMT_OwnBushCase bushCase = SKMT_GetCase();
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
