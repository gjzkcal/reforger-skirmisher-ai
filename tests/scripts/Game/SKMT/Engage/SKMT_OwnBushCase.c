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
	// 高さ 20 m ほどの木の、太い幹と、高さ 4 m ほどの切り株
	protected static const ResourceName TREE = "{8F91FCAFE65FCDA6}Prefabs/Vegetation/Tree/t_carpinus_betulus/t_carpinus_betulus_3s.et";
	protected static const ResourceName STUMP = "{3470A1B83A51196A}Prefabs/Vegetation/Tree/t_betula_pendula/t_betula_pendula_stump_01.et";
	protected static const float TRUNK_M = 1.2;
	// 茂みを探す 2 m の中に置く壁
	protected static const float BESIDE_WALL_M = 1.5;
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
	// 視野の外へ動いた敵。知覚の見通しは 0 になる
	protected static const float BEHIND_M = 30;
	protected static const ResourceName SQUAD_USSR = "{E552DABF3636C2AD}Prefabs/Groups/OPFOR/Group_USSR_RifleSquad.et";
	// 見えるはずの敵より近い、ほかの敵。茂み越しに見える敵は、1回に近い順に調べる数 (3人) と同じにして、見えるはずの敵を、順番に調べる1人の枠だけで調べさせる。
	// 近くの壁に隠れる敵は、それより多くする。同じ数だと、順番に調べる1人の枠だけで、見えるはずの敵を毎回調べられて、後回しにする作りの壊れが分からない
	protected static const int OTHERS_SEEN = 3;
	protected static const int OTHERS_HIDDEN = 5;
	protected static const float OTHERS_M = 30;
	// 見失った敵を撃つ長さ (脅威が UNDER_FIRE のとき、小銃で 6.3秒) の後に、撃ちかけた弾が出終わるまで
	protected static const float LATE_S = 9;
	// 撃ってよいかを尋ねる時間。撃つ長さの前と後
	protected static const float FIRE_FROM_S = 1;
	protected static const float FIRE_UNTIL_S = 5.8;
	protected static const float FIRE_OVER_S = 6.8;
	// 煙で見失ってから、撃ちかけた弾が出終わるまで
	protected static const float LOST_S = 3;
	// 榴弾のケースで、茂み越しに見ている長さ
	protected static const int LAUNCHER_WALL_STEPS = 48;
	// 続けて、近くにも壁を出す。最後に見た場所も撃てなくなるので、榴弾を止める理由は、茂み越しに見失ったことだけになる
	protected static const int LAUNCHER_NEAR_WALL_STEPS = 60;
	// 見失った後に、茂みを消す、兵士の後ろに出す、前に戻す
	protected static const int LEFT_GONE_STEP = 12;
	protected static const int LEFT_BEHIND_STEP = 26;
	protected static const int LEFT_BACK_STEP = 40;
	// 茂みを探す 2 m には入り、囲む箱が、兵士の目にはかからない所
	protected static const float LEFT_BEHIND_M = 4;
	// 見失ってから 20秒で、覚えるのをやめる。その後まで見る
	protected static const int LEFT_MEASURE_STEPS = 90;
	protected static const float FORGOTTEN_S = 20.5;
	protected static const float FRIEND_M = 6;
	// 見失っている数秒の間、撃つのを休んでいることがある
	protected static const int HIDDEN_TRIES = 3;
	// 2人とも立てば、線は草の上を通り、2人ともしゃがむと、草に掛かる組の、間の地面とのすき間
	protected static const float OVER_GRASS_M = 1.05;
	protected static const float IN_GRASS_M = 0.55;
	protected static const float GRASS_SEARCH_M = 600;
	protected static const int GRASS_TRIES = 8000;
	// 草の判定だけを、地面からの高さを決めた線で尋ねるときの、線の長さ
	protected static const float GRASS_LINE_M = 24;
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
	protected int m_iHiddenByGrass;
	protected int m_iTurned;
	protected int m_iTries;
	protected int m_iGrenadeAllowed;
	protected int m_iHoldAsked;
	protected int m_iHeld;
	protected int m_iFireAsked;
	protected int m_iFireAllowed;
	protected int m_iFireAllowedIfFree;
	protected int m_iFriendsFound;
	protected int m_iLateAsked;
	protected int m_iLateAllowed;
	protected int m_iGrenadeHeld;
	protected bool m_bIgnoresOrders;
	protected bool m_bIgnoresFriendAhead;
	protected bool m_bIgnoresFriendTowards;
	protected int m_iAllowedByLineOnly;
	protected int m_iFriendsAhead;
	protected int m_iAllowedByAheadOnly;
	protected int m_iWrongRate;
	protected IEntity m_Bush;
	protected int m_iAwayAsked;
	protected int m_iAwayFree;
	protected int m_iBackAsked;
	protected int m_iBackFree;
	protected int m_iForgottenAsked;
	protected int m_iForgottenFree;
	protected int m_iOthersPlaced;
	protected int m_iLooks;
	protected ref map<IEntity, int> m_mOtherLooks = new map<IEntity, int>();
	protected ref array<IEntity> m_aOthers = {};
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

		if (IsWalled(kind) || kind == "GRENADE")
			m_aPhases.Insert("SEE");

		// 茂みがないときの、本体の見え方と比べる。見失って久しい敵は見つけ直さないので、草の前には、また立たせて見せる
		if (kind == "GRASS")
		{
			m_aPhases.Insert("GRASSOPEN");
			m_aPhases.Insert("OPEN");
		}
		else if (kind == "CROUCHED")
			m_aPhases.Insert("CROUCHEDOPEN");

		m_aPhases.Insert(kind);
		if (kind == "LAUNCHER")
			m_aPhases.Insert("CLEARED");
		else if (kind == "FRIEND")
			m_aPhases.Insert("DEADFRIEND");

		if (kind == "HIDDEN" && !SKM_OwnBushSight.SKMT_HasFireLimits())
		{
			Fail("wrong time limits for firing at the last seen place");
			return;
		}

		bool found;
		if (kind == "GRASS")
			found = FindGrassPair(GetSite());
		else
			found = FindPair(GetSite());

		if (!found)
		{
			Fail("no open pair");
			return;
		}

		m_vEnemyAt = m_vTo;
		SKMT_Log.Line(string.Format("OWNPAIR,%1,clearance=%2", m_sName, Clearance(m_vFrom, m_vTo)));
		m_Group = SpawnHoldingFire(GROUP_US, m_vFrom);
		ResourceName enemies = GROUP_USSR;
		if (kind == "MANY")
			enemies = SQUAD_USSR;

		m_EnemyGroup = SpawnHoldingFire(enemies, m_vTo);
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
	//! 2人とも立つと見え、2人ともしゃがむと、間の草だけに隠れそうな組を選ぶ
	// 当てはまる所は少ないので、広い範囲から、乱数の種を決めて、いつも同じ組を選ぶ
	protected bool FindGrassPair(vector site)
	{
		RandomGenerator random = new RandomGenerator();
		random.SetSeed(1);
		int best;
		for (int i = 0; i < GRASS_TRIES; i++)
		{
			vector from = OnGround(site + Vector(random.RandFloatXY(-GRASS_SEARCH_M, GRASS_SEARCH_M), 0, random.RandFloatXY(-GRASS_SEARCH_M, GRASS_SEARCH_M)));
			float look = random.RandFloatXY(0, 360) * Math.DEG2RAD;
			vector to = OnGround(from + Vector(Math.Sin(look), 0, Math.Cos(look)) * ENEMY_M);
			if (!IsOnLand(from) || !IsOnLand(to))
				continue;

			if (LeastGapM(from, to, 1.6, 1.6) < OVER_GRASS_M || !IsFlatAhead(from, to))
				continue;

			int covered = CountInGrass(from + Vector(0, 1, 0), to + Vector(0, 1, 0));
			if (covered <= best)
				continue;

			if (!IsOpen(from, to, 0.6) || !IsOpen(to, from, 0.6) || !IsLineOpen(from + Vector(0, 1, 0), to + Vector(0, 0.6, 0)))
				continue;

			best = covered;
			m_vFrom = from;
			m_vTo = to;
		}

		SKMT_Log.Line(string.Format("OWNGRASSPAIR,%1,covered=%2", m_sName, best));
		return best > 0;
	}

	//------------------------------------------------------------------------------------------------
	//! 線が、草地の上を低く通る所の数。1 m おき
	protected int CountInGrass(vector from, vector to)
	{
		int count;
		float distance = vector.Distance(from, to);
		for (float alongM = 10; alongM < distance - 4; alongM++)
		{
			vector point = vector.Lerp(from, to, alongM / distance);
			vector ground = OnGround(point);
			if (point[1] - ground[1] <= IN_GRASS_M && IsGrassGround(ground))
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsLineOpen(vector from, vector to)
	{
		TraceParam trace = new TraceParam();
		trace.Start = from;
		trace.End = to;
		trace.LayerMask = -1;
		trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		return GetGame().GetWorld().TraceMove(trace, null) >= 1;
	}

	//------------------------------------------------------------------------------------------------
	//! 2つの高さを結ぶ線と、間の地面との、いちばん狭いすき間
	protected float LeastGapM(vector from, vector to, float fromUpM, float toUpM)
	{
		float least = 100;
		for (float share = 0.2; share < 0.9; share += 0.05)
		{
			vector point = vector.Lerp(from + Vector(0, fromUpM, 0), to + Vector(0, toUpM, 0), share);
			least = Math.Min(least, point[1] - OnGround(point)[1]);
		}

		return least;
	}

	//------------------------------------------------------------------------------------------------
	//! そばの茂みを除くと、敵への線は通り、見えない理由が、草だけか
	protected bool IsHiddenByGrassOnly()
	{
		SKM_OwnBushSight sight = GetHiderUtility().m_CombatComponent.SKM_GetOwnBush();
		ChimeraCharacter enemy = ChimeraCharacter.Cast(m_Watcher);
		vector eye = ChimeraCharacter.Cast(m_Hider).EyePosition();
		return sight && sight.SKMT_CountBushes(eye) > 0 && sight.SKMT_IsLineClear(eye, enemy) && sight.SKMT_IsBehindGrass(eye, enemy.EyePosition());
	}

	//------------------------------------------------------------------------------------------------
	//! 草地のすぐ上を通る線だけを、草に遮られるとみるか。草地の高い所と、草地ではない地面の低い所は、遮られない
	protected bool TellsGrass()
	{
		SKM_OwnBushSight sight = GetHiderUtility().m_CombatComponent.SKM_GetOwnBush();
		if (!sight)
			return false;

		RandomGenerator random = new RandomGenerator();
		random.SetSeed(2);
		int grass, bare, wrong;
		for (int i = 0; i < GRASS_TRIES && (grass < 5 || bare < 5); i++)
		{
			vector from = OnGround(m_vFrom + Vector(random.RandFloatXY(-GRASS_SEARCH_M, GRASS_SEARCH_M), 0, random.RandFloatXY(-GRASS_SEARCH_M, GRASS_SEARCH_M)));
			float look = random.RandFloatXY(0, 360) * Math.DEG2RAD;
			vector to = OnGround(from + Vector(Math.Sin(look), 0, Math.Cos(look)) * GRASS_LINE_M);
			vector low = Vector(0, 0.5, 0);
			vector high = Vector(0, 1.3, 0);
			// 間の地面がほぼ平らで、線の高さが決まる所だけ
			if (!IsOnLand(from) || !IsOnLand(to) || LeastGapM(from, to, 0.5, 0.5) < 0.35 || LeastGapM(from, to, 1.3, 1.3) < 1.15 || MostGapM(from, to, 0.5) > 0.65)
				continue;

			int covered = CountGrassGround(from, to);
			if (covered == GRASS_LINE_M + 1 && grass < 5)
			{
				grass++;
				if (!sight.SKMT_IsBehindGrass(from + low, to + low) || sight.SKMT_IsBehindGrass(from + high, to + high))
					wrong++;
			}
			else if (covered == 0 && bare < 5)
			{
				bare++;
				if (sight.SKMT_IsBehindGrass(from + low, to + low))
					wrong++;
			}
		}

		SKMT_Log.Line(string.Format("OWNGRASSLINES,%1,grass=%2,bare=%3,wrong=%4", m_sName, grass, bare, wrong));
		return grass == 5 && bare == 5 && wrong == 0;
	}

	//------------------------------------------------------------------------------------------------
	protected float MostGapM(vector from, vector to, float upM)
	{
		float most;
		for (float share = 0.2; share < 0.9; share += 0.05)
		{
			vector point = vector.Lerp(from, to, share);
			most = Math.Max(most, point[1] + upM - OnGround(point)[1]);
		}

		return most;
	}

	//------------------------------------------------------------------------------------------------
	//! 線の真下の地面が、草地の所の数。1 m おき
	protected int CountGrassGround(vector from, vector to)
	{
		int count;
		for (float alongM = 0; alongM <= GRASS_LINE_M; alongM++)
		{
			if (IsGrassGround(OnGround(vector.Lerp(from, to, alongM / GRASS_LINE_M))))
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsGrassGround(vector ground)
	{
		TraceParam trace = new TraceParam();
		trace.LayerMask = -1;
		trace.Flags = TraceFlags.WORLD;
		trace.Start = ground + Vector(0, 0.5, 0);
		trace.End = ground - Vector(0, 0.5, 0);
		return GetGame().GetWorld().TraceMove(trace, null) < 1 && trace.TraceMaterial.Contains("Grass");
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

		if (m_aOthers.Count() < CountOthersNeeded())
		{
			Fail("not enough enemies");
			return;
		}

		array<IEntity> bodies = {m_Hider, m_Watcher};
		bodies.InsertAll(m_aOthers);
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
		foreach (IEntity other : m_aOthers)
		{
			AIControlComponent.Cast(other.FindComponent(AIControlComponent)).DeactivateAI();
		}

		GetUtility(m_Group).SetCombatMode(EAIGroupCombatMode.FIRE_AT_WILL);
		m_Queue.CallLater(Step, STEP_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	override protected IEntity KeepOne(notnull SCR_AIGroup group)
	{
		if (CountOthersNeeded() == 0 || group != m_EnemyGroup)
			return super.KeepOne(group);

		array<AIAgent> agents = {};
		group.GetAgents(agents);
		IEntity kept;
		foreach (AIAgent agent : agents)
		{
			IEntity body = agent.GetControlledEntity();
			if (!kept)
				kept = body;
			else if (body && m_aOthers.Count() < CountOthersNeeded())
				m_aOthers.Insert(body);
			else if (body)
				SCR_EntityHelper.DeleteEntityAndChildren(body);
		}

		return kept;
	}

	//------------------------------------------------------------------------------------------------
	protected int CountOthersNeeded()
	{
		if (m_sName == "OWNBUSH_MANY")
			return OTHERS_HIDDEN;

		if (m_sName == "OWNBUSH_CROWD")
			return OTHERS_SEEN;

		return 0;
	}

	//------------------------------------------------------------------------------------------------
	//! ほかの敵を、近くの壁を出すと、そろって隠れる所に立たせ続ける
	protected void KeepOthersInPlace()
	{
		vector dir = vector.Direction(m_vFrom, m_vTo).Normalized();
		foreach (int i, IEntity other : m_aOthers)
		{
			if (!other)
				continue;

			vector pos = OnGround(m_vFrom + dir * OTHERS_M + (dir * vector.Up) * (8 + i * 2));
			if (vector.DistanceXZ(other.GetOrigin(), pos) > 0.4)
				Put(other, pos, m_vFrom);

			SetStance(other, ECharacterStance.STAND);
		}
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
		if (phase == "OPEN" || phase == "CLEARED" || phase == "GRASSOPEN" || phase == "CROUCHEDOPEN" || phase == "DEADFRIEND")
			return;

		if (phase == "TREE")
			PlaceAhead(TREE, TRUNK_M);
		else if (phase == "STUMP")
			PlaceAhead(STUMP, TRUNK_M);
		else if (phase == "NEARWALL")
			PlaceAhead(WALL, BESIDE_WALL_M);

		if (IsSolid(phase))
			return;

		float gapM = 1;
		if (phase == "FAR")
			gapM = 5;
		else if (phase == "INSIDE")
			gapM = -BUSH_HALF_M;

		if (phase != "SMOKEONLY")
			m_Bush = PlaceAhead(BUSH, BUSH_HALF_M + gapM);

		if (phase == "BEHIND")
			PlaceSecondBush(0);
		else if (phase == "BESIDE")
			PlaceSecondBush(SECOND_ASIDE_M);
		else if (IsHiding(phase) || phase == "HOLD" || phase == "FRIEND" || phase == "LEFT")
			PlaceAhead(WALL, ENEMY_M - 4);
		else if (phase == "WALL" || phase == "UNSEEN")
			PlaceAhead(WALL, NEAR_WALL_M);
		else if (phase.StartsWith("SMOKE"))
			Smoke(PlaceAhead(SMOKE, ENEMY_M * 0.5));

		if (phase == "HIDDEN" || phase == "MANY")
			PlaceAhead(WALL, NEAR_WALL_M, NEAR_WALL_ASIDE_M);
	}

	//------------------------------------------------------------------------------------------------
	// 向きを変えると、葉の当たり方が変わる。本体の見え方を確かめたときの向きのままにする
	protected void PlaceSecondBush(float asideM)
	{
		vector dir = vector.Direction(m_vFrom, m_vTo).Normalized();
		IEntity bush = SpawnAt(BUSH, OnGround(m_vFrom + dir * SECOND_M + (dir * vector.Up) * asideM));
		if (bush)
			m_aObjects.Insert(bush);
		else
			Fail("cannot spawn the second bush");
	}

	//------------------------------------------------------------------------------------------------
	protected void Smoke(IEntity grenade)
	{
		if (!grenade)
			return;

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
		if (!object)
		{
			Fail("cannot spawn " + res);
			return null;
		}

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
			else if (phase == "DEADFRIEND" && m_Friend)
				Kill(m_Friend);
		}

		if (phase == "LAUNCHER" && m_iStep == LAUNCHER_WALL_STEPS)
			PlaceAhead(WALL, ENEMY_M - 4);
		else if (phase == "LAUNCHER" && m_iStep == LAUNCHER_NEAR_WALL_STEPS)
			PlaceAhead(WALL, NEAR_WALL_M);

		if (phase == "FRIEND")
			KeepFriendInLine();

		KeepOthersInPlace();
		if (phase == "GRENADE")
			HoldGrenade();
		else if (phase == "LEFT")
			MoveBush();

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
		vector ahead = vector.Direction(m_vFrom, m_vTo).Normalized();
		if (phase == "HIDDEN" && m_iStep == LEFTOVER_STEPS)
			m_vEnemyAt = OnGround(m_vTo + (ahead * vector.Up) * ASIDE_M);
		else if ((phase == "FLED" || phase == "LEFT") && m_iStep == LEFTOVER_STEPS)
			m_vEnemyAt = OnGround(m_vFrom - ahead * BEHIND_M);

		if (vector.DistanceXZ(m_Watcher.GetOrigin(), m_vEnemyAt) > 0.4)
			Put(m_Watcher, m_vEnemyAt, m_vFrom);

		ECharacterStance stance = ECharacterStance.STAND;
		if (phase == "PRONE")
			stance = ECharacterStance.PRONE;
		else if (phase.StartsWith("GRASS") || phase.StartsWith("CROUCHED"))
			stance = ECharacterStance.CROUCH;

		SetStance(m_Watcher, stance);
		if (m_sName == "OWNBUSH_GRASS")
			SetStance(m_Hider, stance);

		m_iStep++;
		if (IsWalled(phase) || phase == "SMOKE")
			GetHiderUtility().m_ThreatSystem.SetThreatValues(UNDER_FIRE, 0, 0, 0);

		int wait = WAIT_STEPS;
		if (phase == "OPEN")
			wait = FIRST_STEPS;
		else if (IsHiding(phase) || phase == "UNSEEN")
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

		AskFire(phase, target);
		if (phase == "LEFT")
			AskAfterLeaving(target);

		// 頼んだ姿勢になるまで数えない。伏せた敵は見えないことにするので、伏せたまま数えると、茂みのせいで見えないのと見分けられない
		bool posed = ChimeraCharacter.Cast(m_Watcher).GetCharacterController().GetStance() == stance;
		if (m_iStep > wait && posed && (IsWalled(phase) || isLost || phase == "GRENADE" || phase == "UNSEEN" || IsFacingEnemy()))
		{
			m_iTicks++;
			if (AreOthersPlaced(phase))
				m_iOthersPlaced++;

			if (target && target.GetTimeSinceSeen() < SEEN_RECENT_S)
				m_iSeen++;

			// 手に持ったことの判定は、武器を選ぶたびに替わるので、持っている間だけ数える
			if (phase != "GRENADE")
			{
				if (IsGrenadeAllowed())
					m_iGrenadeAllowed++;
			}
			else if (IsGrenadeHeld() && GetHiderUtility().m_CombatComponent.SKM_UsesOwnBush())
			{
				m_iGrenadeHeld++;
				if (IsGrenadeAllowed())
					m_iGrenadeAllowed++;
			}

			AskHold(phase, target);
			if (phase == "GRASS" && IsHiddenByGrassOnly())
				m_iHiddenByGrass++;
		}

		if (m_iStep > MAX_STEPS)
		{
			Fail("the soldiers did not take their poses");
			return;
		}

		int measure = MEASURE_STEPS;
		if (phase == "INSIDE" || phase == "SEE" || phase == "BESIDE" || phase == "LAUNCHER")
			measure = SEE_MEASURE_STEPS;
		else if (phase == "LEFT")
			measure = LEFT_MEASURE_STEPS;

		if (m_iTicks < measure)
			return;

		float seen = m_iSeen / (float)m_iTicks;
		SKMT_Log.Line(string.Format("OWNBUSH,%1,phase=%2,sees=%3,shots=%4,late=%5,held=%6/%7", m_sName, phase, seen, m_iShots, m_iLateShots, m_iHeld, m_iHoldAsked));
		SKMT_Log.Line(string.Format("OWNBUSHASK,%1,phase=%2,fire=%3/%4,free=%5,late=%6/%7,grenade=%8/%9", m_sName, phase, m_iFireAllowed, m_iFireAsked, m_iFireAllowedIfFree, m_iLateAllowed, m_iLateAsked, m_iGrenadeAllowed, m_iTicks));
		if (m_iFireAsked > 0)
			SKMT_Log.Line(string.Format("OWNBUSHFRIEND,%1,phase=%2,found=%3/%4,lineOnly=%5,ahead=%6,aheadOnly=%7,wrongRate=%8", m_sName, phase, m_iFriendsFound, m_iFireAsked, m_iAllowedByLineOnly, m_iFriendsAhead, m_iAllowedByAheadOnly, m_iWrongRate));

		if (phase == "LEFT")
			SKMT_Log.Line(string.Format("OWNBUSHLEFT,%1,away=%2/%3,back=%4/%5,forgotten=%6/%7", m_sName, m_iAwayFree, m_iAwayAsked, m_iBackFree, m_iBackAsked, m_iForgottenFree, m_iForgottenAsked));
		else if (CountOthersNeeded() > 0)
			SKMT_Log.Line(string.Format("OWNBUSHOTHERS,%1,phase=%2,placed=%3/%4,looks=%5,mostLooksAtOther=%6", m_sName, phase, m_iOthersPlaced, m_iTicks, m_iLooks, CountMostLooksAtOther()));

		string problem = Judge(phase, seen);
		if (problem.IsEmpty() || problem == NOT_FIRED)
		{
			string answer = JudgeAnswers(phase);
			if (!answer.IsEmpty())
				problem = answer;
		}

		if (IsHiding(phase) && target && vector.DistanceXZ(target.GetLastSeenPosition(), m_vTo) > 1)
			problem = "knows where the hidden enemy moved";
		else if (IsHiding(phase) && vector.DistanceXZ(m_Watcher.GetOrigin(), m_vTo) < ASIDE_M - 1)
			problem = "the hidden enemy did not move";

		bool retries = IsHiding(phase) && problem == NOT_FIRED && m_iTries < HIDDEN_TRIES - 1;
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
		m_iFireAsked = 0;
		m_iFireAllowed = 0;
		m_iFireAllowedIfFree = 0;
		m_iFriendsFound = 0;
		m_iAllowedByLineOnly = 0;
		m_iFriendsAhead = 0;
		m_iAllowedByAheadOnly = 0;
		m_iWrongRate = 0;
		m_iLateAsked = 0;
		m_iLateAllowed = 0;
		m_iGrenadeHeld = 0;
		m_iAwayAsked = 0;
		m_iAwayFree = 0;
		m_iBackAsked = 0;
		m_iBackFree = 0;
		m_iForgottenAsked = 0;
		m_iForgottenFree = 0;
		m_iOthersPlaced = 0;
		m_iLooks = 0;
		m_iHiddenByGrass = 0;
		m_mOtherLooks.Clear();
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
		return m_iPhase < m_aPhases.Count() && (m_aPhases[m_iPhase] == "LAUNCHER" || m_aPhases[m_iPhase] == "LEFT" || m_aPhases[m_iPhase] == "CLEARED");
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
	//! 見失った敵を最後に見た場所を、撃ってよいかを数える。撃つなという命令や味方がなければ撃ってよいかも、同じときに尋ねる
	// 兵士は、撃つのを数秒休むことがあるので、撃たなかっただけでは、止める判断が働いたとは言えない
	protected void AskFire(string phase, BaseTarget target)
	{
		if (!target || (!IsHiding(phase) && phase != "HOLD" && phase != "FRIEND"))
			return;

		SCR_AICombatComponent combat = GetHiderUtility().m_CombatComponent;
		SKM_OwnBushSight sight = combat.SKM_GetOwnBush();
		if (!sight)
			return;

		float rate;
		float sinceSeenS = target.GetTimeSinceSeen();
		bool allowed = sight.MayFireAtLastSeen(target, combat, UNDER_FIRE, rate);
		if (sinceSeenS > FIRE_OVER_S)
		{
			m_iLateAsked++;
			if (allowed)
				m_iLateAllowed++;
		}

		if (sinceSeenS < FIRE_FROM_S || sinceSeenS > FIRE_UNTIL_S)
			return;

		m_iFireAsked++;
		if (sight.SKMT_IsFriendTowards(combat, target))
			m_iFriendsFound++;

		if (allowed)
			m_iFireAllowed++;

		if (phase == "FRIEND")
			AskFriendParts(sight, target, combat);

		m_bIgnoresOrders = true;
		if (sight.MayFireAtLastSeen(target, combat, UNDER_FIRE, rate))
		{
			m_iFireAllowedIfFree++;
			// 本体の式では、50 m で、脅威の 1.8倍ほどになる
			if (rate < UNDER_FIRE * 1.7 || rate > UNDER_FIRE * 1.95)
				m_iWrongRate++;
		}

		m_bIgnoresOrders = false;
	}

	//------------------------------------------------------------------------------------------------
	//! 味方を見分ける2つの判断を、1つずつ外して、残ったほうだけで止めるかを数える。両方を合わせて尋ねると、片方が壊れても分からない
	protected void AskFriendParts(notnull SKM_OwnBushSight sight, notnull BaseTarget target, notnull SCR_AICombatComponent combat)
	{
		float rate;
		m_bIgnoresFriendAhead = true;
		if (sight.MayFireAtLastSeen(target, combat, UNDER_FIRE, rate))
			m_iAllowedByLineOnly++;

		m_bIgnoresFriendAhead = false;
		if (!sight.SKMT_IsFriendAhead())
			return;

		m_iFriendsAhead++;
		m_bIgnoresFriendTowards = true;
		if (sight.MayFireAtLastSeen(target, combat, UNDER_FIRE, rate))
			m_iAllowedByAheadOnly++;

		m_bIgnoresFriendTowards = false;
	}

	//------------------------------------------------------------------------------------------------
	//! 線の上にいる味方を、止める理由にするか
	protected bool CountsAsFriend()
	{
		SKM_OwnBushSight sight = GetHiderUtility().m_CombatComponent.SKM_GetOwnBush();
		return m_Friend && sight && sight.SKMT_IsLivingFriend(m_Friend);
	}

	//------------------------------------------------------------------------------------------------
	//! 味方がいるときの答えを、いつまでも使い続けないかも、ここで分かる
	protected bool StopsForFriend()
	{
		SCR_AICombatComponent combat = GetHiderUtility().m_CombatComponent;
		BaseTarget target = PerceptionComponent.Cast(m_Hider.FindComponent(PerceptionComponent)).FindTargetPerceptionObject(m_Watcher);
		return !target || combat.SKM_GetOwnBush().SKMT_HasFriendTowards(combat, target);
	}

	//------------------------------------------------------------------------------------------------
	protected void Kill(notnull IEntity body)
	{
		SCR_CharacterDamageManagerComponent damage = SCR_CharacterDamageManagerComponent.Cast(body.FindComponent(SCR_CharacterDamageManagerComponent));
		damage.EnableDamageHandling(true);
		damage.Kill(Instigator.CreateInstigator(null));
	}

	//------------------------------------------------------------------------------------------------
	protected void MoveBush()
	{
		if (m_iStep != LEFT_GONE_STEP && m_iStep != LEFT_BEHIND_STEP && m_iStep != LEFT_BACK_STEP)
			return;

		if (m_Bush)
			SCR_EntityHelper.DeleteEntityAndChildren(m_Bush);

		if (m_iStep == LEFT_BEHIND_STEP)
			m_Bush = PlaceAhead(BUSH, -LEFT_BEHIND_M);
		else if (m_iStep == LEFT_BACK_STEP)
			m_Bush = PlaceAhead(BUSH, BUSH_HALF_M + 1);
	}

	//------------------------------------------------------------------------------------------------
	//! 敵を見失ったまま、茂みを離れたら、榴弾と手りゅう弾を止めず、戻ったら、また止めるか
	protected void AskAfterLeaving(BaseTarget target)
	{
		SCR_AICombatComponent combat = GetHiderUtility().m_CombatComponent;
		if (!target || !combat.SKM_GetOwnBush())
			return;

		// 手りゅう弾と榴弾は、止める所が違う。片方だけが働いているのを、合格にしない
		bool grenadeFree = IsGrenadeAllowed();
		bool launcherFree = !combat.SKM_GetOwnBush().MustHoldFire(target, combat);
		bool free = grenadeFree && launcherFree;
		float sinceSeenS = target.GetTimeSinceSeen();
		if (sinceSeenS > FORGOTTEN_S)
		{
			m_iForgottenAsked++;
			if (free)
				m_iForgottenFree++;
		}
		// 見直しは 0.25秒おきなので、動かした直後は数えない
		else if (m_iStep > LEFT_BACK_STEP + 4 && sinceSeenS < SCR_AICombatComponent.TARGET_MAX_LAST_SEEN_INDIRECT_ATTACK_CLOSE - 1)
		{
			m_iBackAsked++;
			if (grenadeFree || launcherFree)
				m_iBackFree++;
		}
		else if ((m_iStep > LEFT_GONE_STEP + 4 && m_iStep < LEFT_BEHIND_STEP) || (m_iStep > LEFT_BEHIND_STEP + 4 && m_iStep < LEFT_BACK_STEP))
		{
			m_iAwayAsked++;
			if (free)
				m_iAwayFree++;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! ほかの敵が、どれも、MANY では、兵士に知られていて、近くで遮られているか、CROWD では、自分の茂み越しに見えているか
	protected bool AreOthersPlaced(string phase)
	{
		if (phase != "MANY" && phase != "CROWD")
			return false;

		PerceptionComponent perception = PerceptionComponent.Cast(m_Hider.FindComponent(PerceptionComponent));
		foreach (IEntity other : m_aOthers)
		{
			if (!other)
				return false;

			BaseTarget target = perception.FindTargetPerceptionObject(other);
			if (!target || target.GetExposure() > 0 || target.GetTraceFraction() <= 0 || target.GetTraceFraction() * target.GetDistance() > NEAR_WALL_M + 2)
				return false;

			// 自分の茂みも、線を近くで遮る。隠れているかは、見えることになっていないことでも確かめる
			bool isSeen = target.GetTimeSinceSeen() < SEEN_RECENT_S;
			if (target.GetTimeSinceSeen() > SCR_AICombatComponent.TARGET_MAX_LAST_SEEN_INDIRECT_ATTACK_CLOSE || isSeen != (phase == "CROWD"))
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! フックが、どの敵を調べたかを伝える
	// 見えていた割合だけでは、調べる順が壊れても分からない。見えている扱いは 0.5秒続くので、2、3回に1回しか調べられなくても、見え続ける
	void CountLook(IEntity body, IEntity enemy)
	{
		if (body != m_Hider || m_iStep <= WAIT_STEPS)
			return;

		if (enemy == m_Watcher)
			m_iLooks++;
		else
			m_mOtherLooks.Set(enemy, m_mOtherLooks.Get(enemy) + 1);
	}

	//------------------------------------------------------------------------------------------------
	protected int CountMostLooksAtOther()
	{
		int most;
		foreach (IEntity enemy, int looks : m_mOtherLooks)
		{
			most = Math.Max(most, looks);
		}

		return most;
	}

	//------------------------------------------------------------------------------------------------
	//! フックが、撃つなという命令と、射線の味方を、ないことにするかを尋ねる
	bool IgnoresOrders()
	{
		return m_bIgnoresOrders;
	}

	//------------------------------------------------------------------------------------------------
	bool IgnoresFriendAhead()
	{
		return m_bIgnoresFriendAhead;
	}

	//------------------------------------------------------------------------------------------------
	bool IgnoresFriendTowards()
	{
		return m_bIgnoresFriendTowards;
	}

	//------------------------------------------------------------------------------------------------
	//! フックが、選んだ武器を、手りゅう弾と見せるかを尋ねる
	bool PretendsGrenade()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! フックが、この兵士に、敵がじかに見えていることにするかを尋ねる
	bool PretendsOpen(IEntity body)
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	// 武器を選び直すと、銃に戻るので、何度も持たせる
	protected void HoldGrenade()
	{
		if (IsGrenadeHeld() || m_iStep % 8 != 0)
			return;

		array<IEntity> weapons = {};
		BaseWeaponManagerComponent.Cast(m_Hider.FindComponent(BaseWeaponManagerComponent)).GetWeaponsList(weapons);
		foreach (IEntity entity : weapons)
		{
			BaseWeaponComponent weapon = BaseWeaponComponent.Cast(entity.FindComponent(BaseWeaponComponent));
			if (weapon && weapon.GetWeaponType() == EWeaponType.WT_FRAGGRENADE)
			{
				ChimeraCharacter.Cast(m_Hider).GetCharacterController().TryEquipRightHandItem(entity, EEquipItemType.EEquipTypeWeapon, true);
				return;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsGrenadeHeld()
	{
		BaseWeaponComponent weapon = BaseWeaponManagerComponent.Cast(m_Hider.FindComponent(BaseWeaponManagerComponent)).GetCurrentWeapon();
		return weapon && weapon.GetWeaponType() == EWeaponType.WT_FRAGGRENADE;
	}

	//------------------------------------------------------------------------------------------------
	//! 敵が物陰に入った後、別の所へ動く段か
	protected bool IsHiding(string phase)
	{
		return phase == "HIDDEN" || phase == "FLED";
	}

	//------------------------------------------------------------------------------------------------
	//! 茂みではない物を、茂みを探す範囲の中に置く段か
	protected bool IsSolid(string phase)
	{
		return phase == "TREE" || phase == "STUMP" || phase == "NEARWALL";
	}

	//------------------------------------------------------------------------------------------------
	//! 見失った直後の、数秒を見る段か
	protected bool IsWalled(string phase)
	{
		return IsHiding(phase) || phase == "LEFT" || phase == "WALL" || phase == "HOLD" || phase == "FRIEND" || phase == "LAUNCHER";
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
	//! 機能のクラスに、直接尋ねた答えの判定
	protected string JudgeAnswers(string phase)
	{
		if (phase == "DEADFRIEND" && (!m_Friend || !ChimeraCharacter.Cast(m_Friend).GetCharacterController().IsDead() || CountsAsFriend() || StopsForFriend()))
			return "wrong about a dead friend";

		if (phase == "GRASS" && m_iHiddenByGrass < m_iTicks * 0.9)
			return "something other than the grass hides the enemy";

		if (phase == "GRASS" && !TellsGrass())
			return "cannot tell grass from bare ground";

		// 見失った後も、撃つ向きには茂みがある
		bool grenadeAllowed = m_iGrenadeAllowed > m_iTicks * 0.5;
		if (((phase == "OPEN" || phase == "CLEARED" || phase == "UNSEEN") && !grenadeAllowed) || ((phase == "SEE" || IsWalled(phase)) && phase != "LEFT" && grenadeAllowed))
			return "wrong grenade permission";

		if (phase == "LEFT" && (m_iAwayAsked < 8 || m_iAwayFree < m_iAwayAsked))
			return "still holds the launcher after leaving the bush";

		if (phase == "LEFT" && (m_iBackAsked < 8 || m_iBackFree > 0))
			return "forgets the bush after coming back to it";

		if (phase == "LEFT" && (m_iForgottenAsked < 4 || m_iForgottenFree < m_iForgottenAsked))
			return "still holds the launcher long after losing the enemy";

		if ((phase == "MANY" || phase == "CROWD") && m_iOthersPlaced < m_iTicks * 0.7)
			return "the nearer enemies were not where they should be";

		// 隠れた敵は後に回すので、見えている敵を、どの敵よりも多く調べる
		if (phase == "MANY" && (m_iLooks < 8 || m_iLooks < CountMostLooksAtOther()))
			return "nearer hidden enemies come before the one it can see";

		if (phase == "GRENADE" && (m_iGrenadeHeld < 8 || m_iGrenadeAllowed < m_iGrenadeHeld))
			return "stops a grenade already in hand";

		if (!IsHiding(phase) && phase != "HOLD" && phase != "FRIEND")
			return "";

		if (m_iFireAsked < 8 || m_iFireAllowedIfFree < m_iFireAsked * 0.7)
			return "does not allow firing at the last seen place";

		if ((phase == "FRIEND" && m_iFriendsFound < m_iFireAsked) || (phase != "FRIEND" && m_iFriendsFound > 0))
			return "wrong about a friend on the line";

		if (m_iWrongRate > 0)
			return "wrong rate of fire at the last seen place";

		if (phase == "FRIEND" && (m_iAllowedByLineOnly > 0 || m_iFriendsAhead < 4 || m_iAllowedByAheadOnly > 0))
			return "one of the two checks for a friend does not stop it";

		if (phase == "FRIEND" && !CountsAsFriend())
			return "wrong about a living friend";

		if (!IsHiding(phase) && m_iFireAllowed > 0)
			return "allows firing against the order or past a friend";

		if (IsHiding(phase) && (m_iLateAsked == 0 || m_iLateAllowed > 0))
			return "allows firing at the last seen place for too long";

		return "";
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

		if (IsSolid(phase) && (seen > 0.1 || m_iShots > 1))
			return "sees through something solid";

		if ((phase == "MANY" || phase == "CROWD") && seen < 0.7)
			return "nearer enemies keep it from seeing";

		if (IsHiding(phase) && seen > 0.3)
			return "sees through a wall";

		if (IsHiding(phase) && m_iShots == 0)
			return NOT_FIRED;

		if (IsHiding(phase) && m_iLateShots > 1)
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

		if (phase == "GRASSOPEN" && seen > 0.1)
			return "the grass does not hide the enemy";

		if (phase == "GRASS" && seen > 0.1)
			return "sees through the grass behind its own bush";

		if (phase.StartsWith("CROUCHED") && seen < 0.7)
			return "does not see a crouched enemy";

		if (phase == "PRONE" && seen > 0.1)
			return "sees a prone enemy through its own bush";

		if (phase == "WALL" && (seen > 0.3 || m_iShots > 1))
			return "fired into a wall";

		if (phase == "UNSEEN" && seen > 0.1)
			return "sees through a wall";

		// 調べてもいなければ、手りゅう弾を止めないのは当たり前
		if (phase == "UNSEEN" && m_iLooks < 8)
			return "did not look at the hidden enemy";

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
