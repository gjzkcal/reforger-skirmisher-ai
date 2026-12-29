//! 自分のそばの茂み越しに、敵を見て、撃てるか。兵士と敵を、見通しの利く所に固定し、間に、茂みと壁を出して比べる。
//! 茂みの置き方だけを変えるので、見えなくなった理由を、間の草や地面と取り違えない
class SKMT_OwnBushCase : SKMT_HideSeenCase
{
	protected static const ResourceName BUSH = "{C98A6C1C2372354E}Prefabs/Vegetation/Bush/b_corylus_avellana_1.et";
	protected static const ResourceName WALL = "{FD1CE2903D41D4A7}Prefabs/Structures/Walls/Concrete/ConcreteRetainingWall_01/ConcreteRetainingWall_01_8m.et";
	protected static const ResourceName SMOKE = "{9DB69176CEF0EE97}Prefabs/Weapons/Grenades/Smoke_ANM8HC.et";
	// 茂みの半径は、およそ 2 m
	protected static const float BUSH_HALF_M = 2;
	protected static const ResourceName GRENADIER = "{84029128FA6F6BB9}Prefabs/Characters/Factions/BLUFOR/US_Army/Character_US_GL.et";
	protected static const float ENEMY_M = 50;
	// 2つ目の茂み。本体の兵士に、線の上に置くと向こうが見えず、横に 2 m ずらすと見える (2026-12-29、自分の茂みなしで確認)
	protected static const float SECOND_M = 8;
	protected static const float SECOND_ASIDE_M = 2;
	protected static const float CLEARANCE_MIN_M = 1.1;
	// 茂みを出す範囲が下り坂だと、茂みの上から見えてしまう
	protected static const float FLAT_M = 8;
	protected static const float FLAT_DIFF_M = 0.3;
	// 体は動けなくしてあるが、隠れ場所へ動こうとして、横を向くことがある。横を向いている間は、茂みがなくても見えない
	protected static const float FACING_MIN = 0.9;
	protected static const int MAX_STEPS = 480;
	protected static const int TURNED_STEPS = 16;
	// 弾が近くを通っているときの脅威。本体は、脅威が高いほど、見えない敵を長く撃つ
	protected static const float UNDER_FIRE = 0.9;
	// 最初は、隠れてから撃つのを待つ動き (15秒まで) が終わるのを待つ
	protected static const int FIRST_STEPS = 100;
	protected static const int WAIT_STEPS = 28;
	// 壁を出しても、0.5秒は見えている扱いが残り、撃ちかけた弾が出る
	protected static const int LEFTOVER_STEPS = 6;
	// 壁か命令で撃たないのを見る段では、本体が撃ちかけていた制圧射撃が、2秒ほど続くのを待つ
	protected static const int CEASE_STEPS = 12;
	protected static const int MEASURE_STEPS = 48;
	// 見えている敵を、数発撃っては、10秒ほど休むことがある
	protected static const int SEE_MEASURE_STEPS = 96;
	// 隠れた敵が動く先。そこへの線は、横に置いた近くの壁に当たるので、敵の今の場所で決めると、撃てないと判断する
	protected static const float ASIDE_M = 14;
	protected static const float NEAR_WALL_M = 8;
	protected static const float NEAR_WALL_ASIDE_M = 5.2;
	// 見失った敵を撃つ長さ (脅威が UNDER_FIRE のとき、小銃で 6.3秒) の後に、撃ちかけた弾が出終わるまで
	protected static const float LATE_S = 9;
	// 煙で見失ってから、撃ちかけた弾が出終わるまで
	protected static const float LOST_S = 3;
	// 榴弾のケースで、茂み越しに見ている長さ
	protected static const int LAUNCHER_WALL_STEPS = 48;
	// 続けて、近くにも壁を出す。最後に見た場所も撃てなくなるので、榴弾を止める理由は、茂み越しに見失ったことだけになる
	protected static const int LAUNCHER_NEAR_WALL_STEPS = 60;
	protected static const float FRIEND_M = 6;
	// 見失っている数秒の間、撃つのを休んでいることがある
	protected static const int HIDDEN_TRIES = 3;
	protected static const string NOT_FIRED = "did not fire at the last seen place";

	protected vector m_vFrom;
	protected vector m_vTo;
	protected vector m_vEnemyAt;
	protected ref array<string> m_aPhases = {};
	protected ref array<IEntity> m_aObjects = {};
	protected int m_iPhase;
	protected int m_iAmmo = -1;
	protected BaseMagazineComponent m_Magazine;
	protected IEntity m_Friend;
	protected int m_iShots;
	protected int m_iLateShots;
	protected int m_iTicks;
	protected int m_iTurned;
	protected int m_iTries;
	protected int m_iGrenadeAllowed;
	protected int m_iHoldAsked;
	protected int m_iHeld;
	protected bool m_bSavedEngagement;

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		m_bSavedEngagement = SKM_Settings.Get().m_bEngagement;
		m_aPhases.Insert("OPEN");
		string kind = m_sName;
		kind.Replace("OWNBUSH_", "");
		if (kind == "OFF")
			SKM_Settings.Get().m_bEngagement = false;

		if (kind == "HIDDEN" || kind == "WALL" || kind == "HOLD" || kind == "FRIEND" || kind == "LAUNCHER")
			m_aPhases.Insert("SEE");

		m_aPhases.Insert(kind);
		if (kind == "LAUNCHER")
			m_aPhases.Insert("CLEARED");

		if (!FindPair(GetSite()))
		{
			Fail("no open pair");
			return;
		}

		m_vEnemyAt = m_vTo;
		SKMT_Log.Line(string.Format("OWNPAIR,%1,clearance=%2", m_sName, Clearance(m_vFrom, m_vTo)));
		m_Group = SpawnHoldingFire(GROUP_US, m_vFrom);
		m_EnemyGroup = SpawnHoldingFire(GROUP_USSR, m_vTo);
		if (kind == "FRIEND")
			m_ThirdGroup = SpawnHoldingFire(GROUP_US, BesideHider());

		if (!GetUtility(m_Group) || !GetUtility(m_EnemyGroup) || (kind == "FRIEND" && !GetUtility(m_ThirdGroup)))
		{
			Fail("no group");
			return;
		}

		if (kind == "LAUNCHER" && !TellsLauncherFromRifle())
		{
			Fail("cannot tell the launcher from the rifle");
			return;
		}

		m_Queue.CallLater(Load, 12000);
	}

	//------------------------------------------------------------------------------------------------
	//! 敵への線から外れた、兵士の横の後ろ
	protected vector BesideHider()
	{
		vector dir = vector.Direction(m_vFrom, m_vTo).Normalized();
		return OnGround(m_vFrom - dir * 5 + (dir * vector.Up) * 10);
	}

	//------------------------------------------------------------------------------------------------
	//! 小銃と、その下のグレネードランチャーを持つ兵士の、銃口の見分け
	protected bool TellsLauncherFromRifle()
	{
		IEntity grenadier = SpawnAt(GRENADIER, BesideHider());
		if (!grenadier)
			return false;

		array<IEntity> weapons = {};
		BaseWeaponManagerComponent.Cast(grenadier.FindComponent(BaseWeaponManagerComponent)).GetWeaponsList(weapons);
		int rifles, launchers;
		foreach (IEntity entity : weapons)
		{
			BaseWeaponComponent weapon = BaseWeaponComponent.Cast(entity.FindComponent(BaseWeaponComponent));
			array<BaseMuzzleComponent> muzzles = {};
			weapon.GetMuzzlesList(muzzles);
			foreach (int i, BaseMuzzleComponent muzzle : muzzles)
			{
				if (muzzle.GetMuzzleType() == EMuzzleType.MT_UGLMuzzle && !SKM_OwnBushSight.IsGun(weapon, i))
					launchers++;
				else if (weapon.GetWeaponType() == EWeaponType.WT_RIFLE && SKM_OwnBushSight.IsGun(weapon, i))
					rifles++;
			}
		}

		SKMT_Log.Line(string.Format("OWNBUSHMUZZLES,%1,rifles=%2,launchers=%3", m_sName, rifles, launchers));
		SCR_EntityHelper.DeleteEntityAndChildren(grenadier);
		return rifles == 1 && launchers == 1;
	}

	//------------------------------------------------------------------------------------------------
	// スクリプトの線は草に当たらないので、草は避けられない。しゃがむと草に遮られるため、間の地面がいちばん低い組を選ぶ
	protected bool FindPair(vector site)
	{
		float best = CLEARANCE_MIN_M;
		for (float ring = 0; ring < 6; ring++)
		{
			for (int angle = 7; angle < 360; angle += 30)
			{
				vector from = OnGround(site + Vector(Math.Sin(angle * Math.DEG2RAD), 0, Math.Cos(angle * Math.DEG2RAD)) * ring * 25);
				for (int look = 11; look < 360; look += 30)
				{
					vector to = OnGround(from + Vector(Math.Sin(look * Math.DEG2RAD), 0, Math.Cos(look * Math.DEG2RAD)) * ENEMY_M);
					if (!IsOnLand(from) || !IsOnLand(to))
						continue;

					float clearance = Clearance(from, to);
					if (clearance <= best || !IsFlatAhead(from, to) || !IsOpen(from, to, 0.4) || !IsOpen(from, to, 1.6) || !IsOpen(to, from, 0.4))
						continue;

					best = clearance;
					m_vFrom = from;
					m_vTo = to;
				}
			}
		}

		return best > CLEARANCE_MIN_M;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsFlatAhead(vector from, vector to)
	{
		vector dir = vector.Direction(from, to).Normalized();
		for (float alongM = 1; alongM <= FLAT_M; alongM++)
		{
			if (Math.AbsFloat(OnGround(from + dir * alongM)[1] - from[1]) > FLAT_DIFF_M)
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! しゃがんだ目から、立った敵の胸への線と、間の地面との、いちばん狭いすき間
	protected float Clearance(vector from, vector to)
	{
		float least = 100;
		for (float share = 0.1; share < 0.95; share += 0.1)
		{
			vector point = vector.Lerp(from + Vector(0, 1, 0), to + Vector(0, 1.2, 0), share);
			least = Math.Min(least, point[1] - OnGround(point)[1]);
		}

		return least;
	}

	//------------------------------------------------------------------------------------------------
	override protected void Load()
	{
		KeepAwake(m_Group);
		KeepAwake(m_EnemyGroup);
		m_Hider = KeepOne(m_Group);
		m_Watcher = KeepOne(m_EnemyGroup);
		if (!m_Hider || !m_Watcher)
		{
			Fail("no soldiers");
			return;
		}

		array<IEntity> bodies = {m_Hider, m_Watcher};
		if (m_ThirdGroup)
		{
			KeepAwake(m_ThirdGroup);
			m_Friend = KeepOne(m_ThirdGroup);
			if (!m_Friend)
			{
				Fail("no friend");
				return;
			}

			bodies.Insert(m_Friend);
		}

		foreach (IEntity body : bodies)
		{
			ChimeraCharacter character = ChimeraCharacter.Cast(body);
			character.GetCharacterController().SetDisableMovementControls(true);
			character.GetDamageManager().EnableDamageHandling(false);
		}

		// 敵に気づくと、伏せたり起きたりする。姿勢はケースが決めるので、敵の AI は要らない
		AIControlComponent.Cast(m_Watcher.FindComponent(AIControlComponent)).DeactivateAI();
		GetUtility(m_Group).SetCombatMode(EAIGroupCombatMode.FIRE_AT_WILL);
		m_Queue.CallLater(Step, STEP_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void PlaceObjects(string phase)
	{
		foreach (IEntity object : m_aObjects)
		{
			if (object)
				SCR_EntityHelper.DeleteEntityAndChildren(object);
		}

		m_aObjects.Clear();
		if (phase == "OPEN" || phase == "CLEARED")
			return;

		float gapM = 1;
		if (phase == "FAR")
			gapM = 5;
		else if (phase == "INSIDE")
			gapM = -BUSH_HALF_M;

		if (phase != "SMOKEONLY")
			PlaceAhead(BUSH, BUSH_HALF_M + gapM);

		if (phase == "BEHIND")
			PlaceSecondBush(0);
		else if (phase == "BESIDE")
			PlaceSecondBush(SECOND_ASIDE_M);
		else if (phase == "HIDDEN" || phase == "HOLD" || phase == "FRIEND")
			PlaceAhead(WALL, ENEMY_M - 4);
		else if (phase == "WALL")
			PlaceAhead(WALL, NEAR_WALL_M);
		else if (phase.StartsWith("SMOKE"))
			Smoke(PlaceAhead(SMOKE, ENEMY_M * 0.5));

		if (phase == "HIDDEN")
			PlaceAhead(WALL, NEAR_WALL_M, NEAR_WALL_ASIDE_M);
	}

	//------------------------------------------------------------------------------------------------
	// 向きを変えると、葉の当たり方が変わる。本体の見え方を確かめたときの向きのままにする
	protected void PlaceSecondBush(float asideM)
	{
		vector dir = vector.Direction(m_vFrom, m_vTo).Normalized();
		m_aObjects.Insert(SpawnAt(BUSH, OnGround(m_vFrom + dir * SECOND_M + (dir * vector.Up) * asideM)));
	}

	//------------------------------------------------------------------------------------------------
	protected void Smoke(IEntity grenade)
	{
		BaseTriggerComponent trigger = BaseTriggerComponent.Cast(grenade.FindComponent(BaseTriggerComponent));
		trigger.SetLive();
		trigger.OnUserTrigger(grenade);
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity PlaceAhead(ResourceName res, float distance, float asideM = 0)
	{
		vector dir = vector.Direction(m_vFrom, m_vTo);
		dir[1] = 0;
		dir.Normalize();
		IEntity object = SpawnAt(res, OnGround(m_vFrom + dir * distance + (dir * vector.Up) * asideM));
		vector transform[4];
		Math3D.DirectionAndUpMatrix(dir, vector.Up, transform);
		transform[3] = object.GetOrigin();
		object.SetTransform(transform);
		object.Update();
		m_aObjects.Insert(object);
		return object;
	}

	//------------------------------------------------------------------------------------------------
	override protected void Step()
	{
		if (!m_Hider || !m_Watcher)
		{
			Fail("soldier lost");
			return;
		}

		string phase = m_aPhases[m_iPhase];
		if (m_iStep == 0)
		{
			PlaceObjects(phase);
			if (phase == "HOLD")
				GetUtility(m_Group).SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);
		}

		if (phase == "LAUNCHER" && m_iStep == LAUNCHER_WALL_STEPS)
			PlaceAhead(WALL, ENEMY_M - 4);
		else if (phase == "LAUNCHER" && m_iStep == LAUNCHER_NEAR_WALL_STEPS)
			PlaceAhead(WALL, NEAR_WALL_M);

		if (phase == "FRIEND")
			KeepFriendInLine();

		// 置き直すと狙いが外れるので、ずれたときだけにする
		if (m_iStep == 0 && m_iPhase == 0 || vector.DistanceXZ(m_Hider.GetOrigin(), m_vFrom) > 0.4)
			Put(m_Hider, m_vFrom, m_vTo);

		if (IsFacingEnemy())
			m_iTurned = 0;
		else
			m_iTurned++;

		// 動けないので、横を向いたまま戻らないことがある
		if (m_iTurned > TURNED_STEPS)
		{
			Put(m_Hider, m_vFrom, m_vTo);
			m_iTurned = 0;
		}

		// 隠れた敵が動いても、撃つのは最後に見た場所のまま
		if (phase == "HIDDEN" && m_iStep == LEFTOVER_STEPS)
			m_vEnemyAt = OnGround(m_vTo + (vector.Direction(m_vFrom, m_vTo).Normalized() * vector.Up) * ASIDE_M);

		if (vector.DistanceXZ(m_Watcher.GetOrigin(), m_vEnemyAt) > 0.4)
			Put(m_Watcher, m_vEnemyAt, m_vFrom);

		ECharacterStance stance = ECharacterStance.STAND;
		if (phase == "PRONE")
			stance = ECharacterStance.PRONE;

		SetStance(m_Watcher, stance);
		m_iStep++;
		if (IsWalled(phase) || phase == "SMOKE")
			GetHiderUtility().m_ThreatSystem.SetThreatValues(UNDER_FIRE, 0, 0, 0);

		int wait = WAIT_STEPS;
		if (m_iPhase == 0)
			wait = FIRST_STEPS;
		else if (phase == "HIDDEN")
			wait = LEFTOVER_STEPS;
		else if (IsWalled(phase))
			wait = CEASE_STEPS;

		BaseTarget target = PerceptionComponent.Cast(m_Hider.FindComponent(PerceptionComponent)).FindTargetPerceptionObject(m_Watcher);
		// 見失った後は、敵のほうを向かなくなる
		bool isLost = !target || target.GetTimeSinceSeen() > SCR_AICombatComponent.TARGET_MAX_LAST_SEEN;
		int fired = CountFired();
		// 見失って 10秒ほどたつと、本体は、別の行動 (分隊の制圧射撃) で撃つことがある。Mod が決めるのは、敵を撃つ行動の撃ち方だけ
		if (phase != "HOLD" && !SCR_AIAttackBehavior.Cast(GetHiderUtility().GetExecutedAction()))
			fired = 0;

		// 見失ってから数秒だけ撃つので、見失うケースは、すぐに数え始める。茂みを出した直後は、前の見え方が残るので、ほかは待ってから数える
		if (phase == "SMOKE")
		{
			if (target && target.GetTimeSinceSeen() > LOST_S)
				m_iShots += fired;
		}
		else if (m_iStep > wait)
			m_iShots += fired;

		if (target && target.GetTimeSinceSeen() > LATE_S)
			m_iLateShots += fired;

		// 頼んだ姿勢になるまで数えない。伏せた敵は見えないことにするので、伏せたまま数えると、茂みのせいで見えないのと見分けられない
		bool posed = ChimeraCharacter.Cast(m_Watcher).GetCharacterController().GetStance() == stance;
		if (m_iStep > wait && posed && (IsWalled(phase) || isLost || IsFacingEnemy()))
		{
			m_iTicks++;
			if (target && target.GetTimeSinceSeen() < SEEN_RECENT_S)
				m_iSeen++;

			if (IsGrenadeAllowed())
				m_iGrenadeAllowed++;

			AskHold(phase, target);
		}

		if (m_iStep > MAX_STEPS)
		{
			Fail("the soldiers did not take their poses");
			return;
		}

		int measure = MEASURE_STEPS;
		if (phase == "INSIDE" || phase == "SEE" || phase == "BESIDE" || phase == "LAUNCHER")
			measure = SEE_MEASURE_STEPS;

		if (m_iTicks < measure)
			return;

		float seen = m_iSeen / (float)m_iTicks;
		SKMT_Log.Line(string.Format("OWNBUSH,%1,phase=%2,sees=%3,shots=%4,late=%5,held=%6/%7", m_sName, phase, seen, m_iShots, m_iLateShots, m_iHeld, m_iHoldAsked));
		string problem = Judge(phase, seen);
		if (phase == "HIDDEN" && target && vector.DistanceXZ(target.GetLastSeenPosition(), m_vTo) > 1)
			problem = "knows where the hidden enemy moved";
		else if (phase == "HIDDEN" && vector.DistanceXZ(m_Watcher.GetOrigin(), m_vTo) < ASIDE_M - 1)
			problem = "the hidden enemy did not move";
		else if (problem.IsEmpty() && (phase == "OPEN" || phase == "SEE") && (m_iGrenadeAllowed > m_iTicks * 0.5) != (phase == "OPEN"))
			problem = "wrong grenade permission";

		bool retries = phase == "HIDDEN" && problem == NOT_FIRED && m_iTries < HIDDEN_TRIES - 1;
		if (!problem.IsEmpty() && !retries)
		{
			Fail(problem);
			return;
		}

		m_iStep = 0;
		m_iTicks = 0;
		m_iSeen = 0;
		m_iShots = 0;
		m_iLateShots = 0;
		m_iGrenadeAllowed = 0;
		m_iHoldAsked = 0;
		m_iHeld = 0;
		if (retries)
		{
			// 見失って久しい敵は、自分の茂み越しには見つけ直さない。茂みのない所から始め直す
			m_iTries++;
			m_iPhase = 0;
			m_vEnemyAt = m_vTo;
			return;
		}

		m_iPhase++;
		if (m_iPhase >= m_aPhases.Count())
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	//! 前に呼んだ後に撃った弾の数。武器や弾倉を替えただけでも、残りは変わるので、替えた回は数えない
	protected int CountFired()
	{
		BaseMagazineComponent magazine = SKMT_EngageCase.GetMagazine(m_Hider);
		int ammo;
		if (magazine)
			ammo = magazine.GetAmmoCount();

		int fired;
		if (magazine && magazine == m_Magazine)
			fired = Math.Max(0, m_iAmmo - ammo);

		m_Magazine = magazine;
		m_iAmmo = ammo;
		return fired;
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士と敵の間に、味方を立たせ続ける
	protected void KeepFriendInLine()
	{
		if (!m_Friend)
			return;

		vector pos = OnGround(m_vFrom + vector.Direction(m_vFrom, m_vTo).Normalized() * FRIEND_M);
		if (vector.DistanceXZ(m_Friend.GetOrigin(), pos) > 0.4)
			Put(m_Friend, pos, m_vTo);

		SetStance(m_Friend, ECharacterStance.STAND);
	}

	//------------------------------------------------------------------------------------------------
	//! フックが、選んだ武器を、銃ではないと見せるかを尋ねる
	bool PretendsLauncher()
	{
		return m_iPhase < m_aPhases.Count() && (m_aPhases[m_iPhase] == "LAUNCHER" || m_aPhases[m_iPhase] == "CLEARED");
	}

	//------------------------------------------------------------------------------------------------
	//! 近くの壁で見失った後と、茂みが消えて、じかに見えている間に、榴弾を止めるかを数える
	// 撃った数だけでは、分からない。見失った直後の短い間に、本体が撃つかは、回によって違う
	protected void AskHold(string phase, BaseTarget target)
	{
		if (!target)
			return;

		float sinceSeenS = target.GetTimeSinceSeen();
		bool asks = phase == "CLEARED" && sinceSeenS < SEEN_RECENT_S;
		if (phase == "LAUNCHER" && m_iStep > LAUNCHER_NEAR_WALL_STEPS + 2 && sinceSeenS < LATE_S)
			asks = true;

		if (!asks)
			return;

		SCR_AICombatComponent combat = GetHiderUtility().m_CombatComponent;
		m_iHoldAsked++;
		if (combat.SKM_GetOwnBush() && combat.SKM_GetOwnBush().MustHoldFire(target, combat))
			m_iHeld++;
	}

	//------------------------------------------------------------------------------------------------
	//! 見失った直後の、数秒を見る段か
	protected bool IsWalled(string phase)
	{
		return phase == "HIDDEN" || phase == "WALL" || phase == "HOLD" || phase == "FRIEND" || phase == "LAUNCHER";
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsFacingEnemy()
	{
		return vector.Dot(m_Hider.GetTransformAxis(2), vector.Direction(m_vFrom, m_vTo).Normalized()) > FACING_MIN;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsGrenadeAllowed()
	{
		SCR_AIGroupInfoComponent info = SCR_AIGroupInfoComponent.Cast(m_Group.FindComponent(SCR_AIGroupInfoComponent));
		return info.IsGrenadeThrowAllowed(GetHiderUtility().GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_AIUtilityComponent GetHiderUtility()
	{
		AIAgent agent = AIControlComponent.Cast(m_Hider.FindComponent(AIControlComponent)).GetControlAIAgent();
		return SCR_AIUtilityComponent.Cast(agent.FindComponent(SCR_AIUtilityComponent));
	}

	//------------------------------------------------------------------------------------------------
	protected string Judge(string phase, float seen)
	{
		if (phase == "OPEN" && seen < 0.9)
			return "not seen in the open";

		if ((phase == "SEE" || phase == "INSIDE" || phase == "BESIDE") && (seen < 0.7 || m_iShots == 0))
			return "own bush still blocks";

		if ((phase == "FAR" || phase == "OFF") && (seen > 0.1 || m_iShots > 0))
			return "sees through a bush it should not";

		// 最後に見た場所への線は1本なので、ときどき葉のすき間を抜け、数発撃つことがある。撃った数は見ない
		if (phase == "BEHIND" && seen > 0.1)
			return "sees through a second bush";

		if (phase == "HIDDEN" && seen > 0.3)
			return "sees through a wall";

		if (phase == "HIDDEN" && m_iShots == 0)
			return NOT_FIRED;

		if (phase == "HIDDEN" && m_iLateShots > 1)
			return "kept firing at the last seen place";

		if (phase == "FRIEND" && (seen > 0.3 || m_iShots > 0))
			return "fired past a friend";

		// 途中で壁を出すので、見えるのは前半だけ
		if (phase == "LAUNCHER" && (seen < 0.15 || seen > 0.7 || m_iShots > 0))
			return "fired a launcher through its own bush";

		if (phase == "LAUNCHER" && (m_iHoldAsked == 0 || m_iHeld < m_iHoldAsked * 0.5))
			return "may fire a launcher after losing the enemy";

		if (phase == "CLEARED" && (seen < 0.5 || m_iHeld > m_iHoldAsked * 0.5))
			return "still holds the launcher without the bush";

		if (phase == "PRONE" && seen > 0.1)
			return "sees a prone enemy through its own bush";

		if (phase == "WALL" && (seen > 0.3 || m_iShots > 1))
			return "fired into a wall";

		if (phase == "HOLD" && (seen > 0.3 || m_iShots > 0))
			return "fired against the order";

		// 煙が広がるまでの間は、見えてよい
		if (phase.StartsWith("SMOKE") && (seen > 0.2 || m_iShots > 1))
			return "sees through smoke";

		return "";
	}

	//------------------------------------------------------------------------------------------------
	override void Cleanup()
	{
		SKM_Settings.Get().m_bEngagement = m_bSavedEngagement;
		super.Cleanup();
	}
}
