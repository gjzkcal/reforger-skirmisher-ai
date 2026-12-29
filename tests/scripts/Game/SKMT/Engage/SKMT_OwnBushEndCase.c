//! 自分の茂み越しに敵を相手にする扱いが、始まらない、解ける、戻らない条件。
//! どの条件も、当てはまる場面がないと、壊れても気づけない。扱いが働いていることを先に確かめてから、条件を1つだけ変える。
//! 敵が車両に乗るケースだけは、扱いが始まらないのを見るので、先に乗せてから、茂みを出す
class SKMT_OwnBushEndCase : SKMT_OwnBushCase
{
	protected static const ResourceName JEEP = "{259EE7B78C51B624}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469.et";
	protected static const float SEAT_ASIDE_M = 8;
	// 続けて、これだけ同じ様子なら、次へ進む
	protected static const int STEADY_STEPS = 8;
	protected static const int CHECK_STEPS = 12;
	// 見直しは 0.25秒おき。変えた直後の答えは、数えない
	protected static const int CHANGE_STEPS = 3;
	// 見失って 11秒より後、20秒より前。その間は、覚えてはいるが、見つけ直さない
	protected static const float LOST_FROM_S = 12;
	protected static const float LOST_UNTIL_S = 18;

	protected string m_sKind;
	protected int m_iStage;
	protected int m_iSteady;
	protected int m_iChecks;
	protected int m_iWrong;
	protected int m_iControl;
	protected IEntity m_Vehicle;
	protected IEntity m_Wall;
	protected bool m_bPretendsOpen;
	protected bool m_bPretendsGrenade;

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		// メンバーに直接 Replace すると、書き換わらない (1.9.0.42、2026-12-29)
		string kind = m_sName;
		kind.Replace("OWNBUSH_", "");
		m_sKind = kind;
		super.Run();
	}

	//------------------------------------------------------------------------------------------------
	override protected void Step()
	{
		if (!m_Hider || !m_Watcher)
		{
			Fail("soldier lost");
			return;
		}

		KeepPlaces();
		m_iStep++;
		if (m_iStep > MAX_STEPS)
		{
			Fail(string.Format("stuck at stage %1", m_iStage));
			return;
		}

		BaseTarget target = PerceptionComponent.Cast(m_Hider.FindComponent(PerceptionComponent)).FindTargetPerceptionObject(m_Watcher);
		if (m_iStage == 0)
			WaitUntilSeen(target);
		else if (m_sKind == "RIDING")
			CheckRiding(target);
		else if (m_iStage == 1)
			WaitUntilUsed(target);
		else if (m_sKind == "SEATED")
			CheckSeated(target);
		else if (m_sKind == "KILLED")
			CheckKilled(target);
		else if (m_sKind == "OPENLY")
			CheckOpenly(target);
		else if (m_sKind == "LOST")
			CheckLost(target);
	}

	//------------------------------------------------------------------------------------------------
	protected void KeepPlaces()
	{
		if (!ChimeraCharacter.Cast(m_Hider).IsInVehicle())
		{
			if (IsFacingEnemy())
				m_iTurned = 0;
			else
				m_iTurned++;

			if (m_iStep == 0 || vector.DistanceXZ(m_Hider.GetOrigin(), m_vFrom) > 0.4 || m_iTurned > STEADY_STEPS)
			{
				Put(m_Hider, m_vFrom, m_vTo);
				m_iTurned = 0;
			}
		}

		ChimeraCharacter enemy = ChimeraCharacter.Cast(m_Watcher);
		if (enemy.IsInVehicle() || enemy.GetCharacterController().IsDead())
			return;

		if (vector.DistanceXZ(m_Watcher.GetOrigin(), m_vTo) > 0.4)
			Put(m_Watcher, m_vTo, m_vFrom);

		SetStance(m_Watcher, ECharacterStance.STAND);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsSeenNow(BaseTarget target)
	{
		return target && target.GetTimeSinceSeen() < SEEN_RECENT_S;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsSteady(bool holds)
	{
		if (holds)
			m_iSteady++;
		else
			m_iSteady = 0;

		return m_iSteady >= STEADY_STEPS;
	}

	//------------------------------------------------------------------------------------------------
	protected void NextStage()
	{
		m_iStage++;
		m_iSteady = 0;
		m_iStep = 1;
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_AICombatComponent GetCombat()
	{
		return GetHiderUtility().m_CombatComponent;
	}

	//------------------------------------------------------------------------------------------------
	protected void WaitUntilSeen(BaseTarget target)
	{
		// 敵と識別する前に茂みを出すと、識別できないまま見失う
		if (!IsSteady(IsSeenNow(target) && target.GetTargetCategory() == ETargetCategory.ENEMY))
			return;

		if (m_sKind == "RIDING")
		{
			m_Vehicle = SpawnFacing(JEEP, m_vTo, vector.Direction(m_vTo, m_vFrom));
			if (!m_Vehicle || !SeatDriver(m_Vehicle, m_Watcher))
			{
				Fail("cannot seat the enemy");
				return;
			}
		}
		else
		{
			m_Bush = PlaceAhead(BUSH, BUSH_HALF_M + 1);
		}

		NextStage();
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity SpawnFacing(ResourceName res, vector pos, vector dir)
	{
		IEntity entity = SpawnAt(res, pos);
		if (!entity)
			return null;

		vector transform[4];
		dir[1] = 0;
		Math3D.DirectionAndUpMatrix(dir.Normalized(), vector.Up, transform);
		transform[3] = pos;
		entity.SetTransform(transform);
		entity.Update();
		return entity;
	}

	//------------------------------------------------------------------------------------------------
	//! 茂み越しに見えていて、扱いが働いているのを待ち、条件を1つ変える
	protected void WaitUntilUsed(BaseTarget target)
	{
		if (!IsSteady(IsSeenNow(target) && GetCombat().SKM_UsesOwnBush()))
			return;

		if (m_sKind == "SEATED" && !SeatHiderBehindBush())
			return;

		if (m_sKind == "KILLED" || m_sKind == "LOST")
			m_Wall = PlaceAhead(WALL, ENEMY_M - 4);

		NextStage();
	}

	//------------------------------------------------------------------------------------------------
	protected bool SeatHiderBehindBush()
	{
		vector dir = vector.Direction(m_vFrom, m_vTo).Normalized();
		SCR_EntityHelper.DeleteEntityAndChildren(m_Bush);
		m_Vehicle = SpawnFacing(JEEP, OnGround(m_vFrom + (dir * vector.Up) * SEAT_ASIDE_M), dir);
		if (m_Vehicle && SeatDriver(m_Vehicle, m_Hider))
			return true;

		Fail("cannot seat the soldier");
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 車両に乗った兵士は、そばに茂みがあっても、茂み越しに相手にしない
	protected void CheckSeated(BaseTarget target)
	{
		ChimeraCharacter hider = ChimeraCharacter.Cast(m_Hider);
		if (m_iStage == 2)
		{
			if (!IsSteady(hider.IsInVehicle()))
				return;

			vector dir = vector.Direction(m_vFrom, m_vTo).Normalized();
			m_Bush = SpawnAt(BUSH, OnGround(hider.EyePosition() + dir * (BUSH_HALF_M + 1)));
			NextStage();
			return;
		}

		if (m_iStep <= CHANGE_STEPS)
			return;

		// 乗っていなければ扱いが働く場面でないと、解けたとは言えない
		if (target && target.GetTraceFraction() > 0 && GetCombat().SKM_GetOwnBush().SKMT_CountBushes(hider.EyePosition()) > 0)
			m_iControl++;

		Check(!GetCombat().SKM_UsesOwnBush() && !GetCombat().SKM_GetOwnBush().SKMT_RemembersAny(), "still uses the bush in a vehicle");
	}

	//------------------------------------------------------------------------------------------------
	//! 車両に乗った敵は、茂み越しに見えることにしない
	protected void CheckRiding(BaseTarget target)
	{
		if (m_iStage == 1)
		{
			if (!IsSteady(ChimeraCharacter.Cast(m_Watcher).IsInVehicle() && IsSeenNow(target)))
				return;

			m_Bush = PlaceAhead(BUSH, BUSH_HALF_M + 1);
			m_iLooks = 0;
			NextStage();
			return;
		}

		if (m_iStep <= CHANGE_STEPS)
			return;

		if (target && target.GetTraceFraction() > 0 && target.GetTraceFraction() * target.GetDistance() < NEAR_WALL_M)
			m_iControl++;

		Check(m_iLooks == 0 && !IsSeenNow(target), "looks at an enemy in a vehicle");
	}

	//------------------------------------------------------------------------------------------------
	//! 倒れた敵の最後の場所は撃たず、榴弾と手りゅう弾も止めない
	protected void CheckKilled(BaseTarget target)
	{
		if (m_iStage == 2)
		{
			if (!IsSteady(target && target.GetTimeSinceSeen() > FIRE_FROM_S && GetCombat().SKM_UsesOwnBush() && MayFire(target)))
				return;

			Kill(m_Watcher);
			NextStage();
			return;
		}

		if (m_iStep <= CHANGE_STEPS)
			return;

		// 倒れていなければ、この間は、手りゅう弾を止め続ける
		if (ChimeraCharacter.Cast(m_Watcher).GetCharacterController().IsDead() && m_iStep < SCR_AICombatComponent.TARGET_MAX_LAST_SEEN * 4)
			m_iControl++;

		Check(!GetCombat().SKM_UsesOwnBush() && !(target && MayFire(target)), "still fires at a dead enemy");
	}

	//------------------------------------------------------------------------------------------------
	//! 撃つなという命令と、射線の味方は、ないことにして尋ねる
	protected bool MayFire(notnull BaseTarget target)
	{
		float rate;
		m_bIgnoresOrders = true;
		bool allowed = GetCombat().SKM_GetOwnBush().MayFireAtLastSeen(target, GetCombat(), UNDER_FIRE, rate);
		m_bIgnoresOrders = false;
		return allowed;
	}

	//------------------------------------------------------------------------------------------------
	//! 撃つ向きに茂みがあっても、じかに見えたら、榴弾と手りゅう弾を止めない。手りゅう弾を選んだ後も、止めない
	protected void CheckOpenly(BaseTarget target)
	{
		if (!target)
			return;

		SKM_OwnBushSight sight = GetCombat().SKM_GetOwnBush();
		if (m_iStage == 2)
		{
			if (!IsSteady(sight.MustHoldFire(target, GetCombat())))
				return;

			m_bPretendsGrenade = true;
			bool holdsGrenade = sight.MustHoldFire(target, GetCombat());
			m_bPretendsGrenade = false;
			if (holdsGrenade)
			{
				Fail("stops a grenade already selected");
				return;
			}

			m_bPretendsOpen = true;
			NextStage();
			return;
		}

		if (m_iStep <= CHANGE_STEPS)
			return;

		if (sight.SKMT_CountBushes(ChimeraCharacter.Cast(m_Hider).EyePosition()) > 0)
			m_iControl++;

		Check(!sight.MustHoldFire(target, GetCombat()) && IsGrenadeAllowed(), "still holds fire at an enemy in plain sight");
	}

	//------------------------------------------------------------------------------------------------
	//! 見失って久しい敵は、また茂みだけに遮られる所にいても、見つけ直さない
	protected void CheckLost(BaseTarget target)
	{
		if (!target)
		{
			Fail("forgot the enemy too early");
			return;
		}

		float sinceSeenS = target.GetTimeSinceSeen();
		if (m_iStage == 2)
		{
			if (sinceSeenS < LOST_FROM_S)
				return;

			SCR_EntityHelper.DeleteEntityAndChildren(m_Wall);
			NextStage();
			return;
		}

		if (m_iStep <= CHANGE_STEPS)
			return;

		// 壁が消えて、自分の茂みだけに遮られていないと、見つけ直さないのは当たり前
		bool isBlockedNearby = target.GetTraceFraction() > 0 && target.GetTraceFraction() * target.GetDistance() < NEAR_WALL_M;
		SKM_OwnBushSight sight = GetCombat().SKM_GetOwnBush();
		ChimeraCharacter enemy = ChimeraCharacter.Cast(m_Watcher);
		vector eye = ChimeraCharacter.Cast(m_Hider).EyePosition();
		bool isOnlyBush = sight.SKMT_CountBushes(eye) > 0 && sight.SKMT_IsLineClear(eye, enemy) && !sight.SKMT_IsBehindGrass(eye, enemy.EyePosition());
		if (IsFacingEnemy() && isBlockedNearby && isOnlyBush)
			m_iControl++;

		Check(sinceSeenS > LOST_FROM_S && sinceSeenS < LOST_UNTIL_S + 2, "finds an enemy lost long ago");
	}

	//------------------------------------------------------------------------------------------------
	protected void Check(bool holds, string problem)
	{
		m_iChecks++;
		if (!holds)
			m_iWrong++;

		if (m_iChecks < CHECK_STEPS)
			return;

		SKMT_Log.Line(string.Format("OWNBUSHEND,%1,wrong=%2/%3,control=%4", m_sName, m_iWrong, m_iChecks, m_iControl));
		if (m_iControl < CHECK_STEPS * 0.5)
			Fail("the scene does not test it");
		else if (m_iWrong > 0)
			Fail(problem);
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	// 元のケースは、茂みを出してから 7秒は数えない。ここでは、それより早く終わる
	override void CountLook(IEntity body, IEntity enemy)
	{
		if (body == m_Hider && enemy == m_Watcher)
			m_iLooks++;
	}

	//------------------------------------------------------------------------------------------------
	override bool PretendsLauncher()
	{
		return m_sKind == "OPENLY" && m_iStage >= 2;
	}

	//------------------------------------------------------------------------------------------------
	override bool PretendsGrenade()
	{
		return m_bPretendsGrenade;
	}

	//------------------------------------------------------------------------------------------------
	override bool PretendsOpen(IEntity body)
	{
		return m_bPretendsOpen && body == m_Hider;
	}
}
