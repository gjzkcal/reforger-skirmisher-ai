//! 敵を見つけた分隊が、撃てる位置に着いてから、そろって撃ち始めるかを見る。敵には撃たせず、こちらの発砲を、1発ずつ記録する。
//! ENGAGE_PREPARE: 待ってから撃つ。ENGAGE_OFF: 設定を切ると、待たない。ENGAGE_SHOT: 待つ間に撃たれたら、すぐ撃つ。
//! ENGAGE_CLOSE: 敵がごく近いと、待たない。ENGAGE_LIMIT: 着けない兵士がいても、上限で撃つ。
//! ENGAGE_CUT_SHORT: 移っている途中で上限が来た兵士を、着いた兵士と同じには扱わない。
//! ENGAGE_ORDER: 待つ間に「撃つな」と命じたら、撃たない。ENGAGE_FREE: プレイヤーが「自由に撃て」と命じた分隊は、待たない。
//! ENGAGE_PLAYER_FIRED: 待つ間に分隊のプレイヤーが撃ったら、すぐ撃つ。ENGAGE_SUPPRESS: 待つ間に制圧射撃を命じたら、すぐ撃つ
class SKMT_EngageCase : SKMT_HideSiteCase
{
	protected static const float ENEMY_FROM_M = 130;
	protected static const float ENEMY_TO_M = 85;
	protected static const float ENEMY_CLOSE_M = 40;
	protected static const int ENEMY_TRIPS = 4;
	protected static const float SQUAD_WALK_M = 25;
	protected static const int COVER_MIN = 5;
	protected static const int TREES_MAX = 12;
	protected static const float SIDE_M = 10;
	protected static const int SPAWN_WAIT_MS = 10000;
	protected static const int SAMPLE_MS = 250;
	protected static const int EVENT_AFTER_MS = 2000;
	protected static const int WAIT_MAX_MS = 120000;
	// 撃つ行動は、狙いを付けてから撃つので、終わった直後には撃たない。1発目までは、測った値で 1〜4秒
	protected static const int REACT_MS = 8000;
	// 位置に着いていない兵士の攻撃は、撃つ前に、本体が別の遮蔽物へ動かす。設定を切った本体だけの動きでも、
	// 1発目まで 11.5秒かかった回があった (1.9.0.37、2026-12-25)。攻撃に移ることは、すぐに、撃つことは、そのうちに、を見る
	protected static const int SLOW_SHOT_MS = 25000;
	protected static const int ATTACK_MS = 3000;
	protected static const int WATCH_AFTER_MS = 12000;
	protected static const int TIMING_SLACK_MS = 1500;
	// 撃つ位置に留まらせる時間 (10秒) の中で、見る
	protected static const int STAY_CHECK_MS = 8000;
	// 移り始めて間もなく、打ち切らせる。撃つ位置へ出る時間 (3秒) を含む
	protected static const int CUT_SHORT_MS = 4500;
	// 遅く見つけた回も、待ち始めた後と、撃った後は、最後まで見る
	protected static const int FINISH_MAX_MS = 60000;
	// 歩いている間に見つけなければ、敵のほうを見させる
	protected static const int LOOK_FROM_MS = 12000;
	protected static const int LOOK_EVERY_MS = 4000;
	protected static const float STAY_M = 3;
	// 撃つ位置から敵まで、線が通っていた記録 (0.25秒おき) が、これだけあれば、見えない回とはみなさない
	protected static const int SIGHT_SAMPLES = 8;
	// 線が通っていても、AI は、茂みの多い所の 90 m 先の敵を、10秒以上、見つけないことがある (1.9.0.37、2026-12-25)。
	// 撃ち始めの5秒のうち、のべ3秒、敵が見えていた兵士は、そろって撃てたはずとみなす
	protected static const int WATCH_MS = 5000;
	protected static const int WATCH_SAMPLES = 12;
	protected static const float WATCH_SEEN_S = 1;
	// 撃つ位置に出て、立ち終えるまでの時間と、その後に、立っていない記録が、これだけあれば、姿勢が悪くて見えなかったとみなす数
	protected static const int STAND_UP_MS = 1500;
	protected static const int LOW_SAMPLES = 4;
	// 待たない距離を、実際の位置で測るときの、ずれ。Mod は、最後に見た位置で測る
	protected static const float CLOSE_SLACK_M = 5;
	protected static const string NOT_TOGETHER = "did not fire together";

	protected vector m_vSite;
	protected vector m_vDir;
	protected int m_iClock;
	protected int m_iBeginMs = -1;
	protected int m_iEndMs = -1;
	protected int m_iEventMs = -1;
	protected int m_iFirstShotMs = -1;
	protected int m_iSecondShooterMs = -1;
	// 撃つ行動を初めて選ぼうとした時刻と、撃ってよい分隊の兵士が、撃つ行動を取っているのを初めて見た時刻
	protected int m_iAskedMs = -1;
	protected int m_iAttackMs = -1;
	// 待つのをやめた後、敵が見えているのを、初めて見た時刻
	protected int m_iSeenMs = -1;
	// 分隊が、敵を知った時刻
	protected int m_iFoundMs = -1;
	protected int m_iShotsWaiting;
	protected int m_iShots;
	protected int m_iMovers;
	protected ref array<IEntity> m_aShooters = {};
	protected ref array<IEntity> m_aBodies = {};
	protected ref array<int> m_aAmmo = {};
	protected ref array<BaseMagazineComponent> m_aMagazines = {};
	protected ref array<vector> m_aBeginPos = {};
	protected ref array<IEntity> m_aStandBodies = {};
	protected ref array<vector> m_aStandPos = {};
	protected int m_iLeftPost = -1;
	// 撃つ位置ごとの、敵まで線が通っていた記録の数
	protected ref array<int> m_aSightSamples = {};
	protected ref array<int> m_aWatchSamples = {};
	protected int m_iLowSamples;
	protected int m_iListened = -1;
	// 撃つ位置に留まらせている間に、区切った移動が始まった
	protected bool m_bBounded;
	// 待つのをやめた後、本体の、敵を調べに行く行動を取った兵士の体
	protected ref array<IEntity> m_aInvestigators = {};
	protected bool m_bSavedEngagement = true;
	protected int m_iSavedPrepareMs;

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		m_bSavedEngagement = SKM_Settings.Get().m_bEngagement;
		m_iSavedPrepareMs = SKM_AlertTuning.s_iPrepareMaxMs;
		if (!PickSite())
		{
			Fail("no site");
			return;
		}

		if (m_sName == "ENGAGE_OFF")
			SKM_Settings.Get().m_bEngagement = false;

		SpawnSquad();
	}

	//------------------------------------------------------------------------------------------------
	protected void SpawnSquad()
	{
		m_Group = SCR_AIGroup.Cast(SpawnAt(GROUP_USSR, m_vSite));
		m_Queue.CallLater(Meet, SPAWN_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	//! 撃つのを待つはずのケースか
	protected bool Waits()
	{
		return m_sName != "ENGAGE_OFF" && m_sName != "ENGAGE_CLOSE" && m_sName != "ENGAGE_FREE";
	}

	//------------------------------------------------------------------------------------------------
	//! 待つのをやめた後に、撃つはずのケースか
	protected bool FiresAfterWait()
	{
		return m_sName != "ENGAGE_ORDER";
	}

	//------------------------------------------------------------------------------------------------
	//! 記録のたびに呼ぶ
	//! \return ケースを終えたか
	protected bool OnSampled(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadEngage engage)
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override void Cleanup()
	{
		SKM_Settings.Get().m_bEngagement = m_bSavedEngagement;
		if (m_iSavedPrepareMs > 0)
			SKM_AlertTuning.s_iPrepareMaxMs = m_iSavedPrepareMs;

		super.Cleanup();
	}

	//------------------------------------------------------------------------------------------------
	override bool ActsAsPlayerSquad(notnull SCR_AIGroup group)
	{
		return group == m_Group && (m_sName == "ENGAGE_FREE" || m_sName == "ENGAGE_PLAYER_FIRED");
	}

	//------------------------------------------------------------------------------------------------
	//! 木や茂みがまばらにあり、その周りから、敵の出る所と歩く先が見える場所を選ぶ
	protected bool PickSite()
	{
		vector mins, maxs;
		GetGame().GetWorldEntity().GetWorldBounds(mins, maxs);
		array<vector> dirs = {Vector(0.8, 0, 0.6), Vector(-0.8, 0, -0.6), Vector(-0.6, 0, 0.8), Vector(0.6, 0, -0.8)};
		int best;
		for (int x = 1; x < SITE_GRID; x++)
		{
			for (int z = 1; z < SITE_GRID; z++)
			{
				vector site = OnGround(Vector(maxs[0] * x / SITE_GRID, 0, maxs[2] * z / SITE_GRID));
				if (site[1] < 3)
					continue;

				m_iTrees = 0;
				m_iBushes = 0;
				m_iBuildings = 0;
				GetGame().GetWorld().QueryEntitiesBySphere(site, SITE_RADIUS_M * 0.7, CountEntity);
				if (m_iBuildings > 0 || m_iTrees > TREES_MAX || m_iTrees + m_iBushes < COVER_MIN)
					continue;

				foreach (vector dir : dirs)
				{
					int score = CountSightLines(site, dir) * 10 + Math.Min(m_iTrees + m_iBushes, 9);
					if (score <= best)
						continue;

					best = score;
					m_vSite = site;
					m_vDir = dir;
				}
			}
		}

		SKMT_Log.Line(string.Format("ENGAGESITE,%1,site=%2,dir=%3,score=%4", m_sName, m_vSite, m_vDir, best));
		return best >= 200;
	}

	//------------------------------------------------------------------------------------------------
	protected int CountSightLines(vector site, vector dir)
	{
		vector side = Vector(-dir[2], 0, dir[0]);
		TraceParam trace = new TraceParam();
		trace.LayerMask = EPhysicsLayerDefs.ViewGeometry | EPhysicsLayerDefs.Foliage | EPhysicsLayerDefs.Projectile;
		trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		int clear;
		for (int i = -2; i <= 2; i++)
		{
			array<float> forwards = {0, SQUAD_WALK_M};
			foreach (float forwardM : forwards)
			{
				trace.Start = OnGround(site + dir * forwardM + side * (i * SIDE_M)) + "0 1.6 0";
				array<float> distances = {ENEMY_FROM_M, 110, ENEMY_TO_M};
				foreach (float distanceM : distances)
				{
					trace.End = OnGround(site + dir * distanceM) + "0 1.4 0";
					if (trace.End[1] < 4)
						return 0;

					if (GetGame().GetWorld().TraceMove(trace, null) >= 1)
						clear++;
				}
			}
		}

		return clear;
	}

	//------------------------------------------------------------------------------------------------
	protected void Meet()
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility)
		{
			Fail("no group");
			return;
		}

		KeepAwake(m_Group);
		WatchShots(m_Group);
		if (m_sName == "ENGAGE_FREE")
			utility.SetCombatMode(EAIGroupCombatMode.FIRE_AT_WILL);

		if (m_sName == "ENGAGE_LIMIT")
			utility.SKM_GetEngage().m_bSKMT_NeverArrive = true;

		if (m_sName == "ENGAGE_CUT_SHORT")
			SKM_AlertTuning.s_iPrepareMaxMs = CUT_SHORT_MS;

		float enemyM = ENEMY_FROM_M;
		if (m_sName == "ENGAGE_CLOSE")
			enemyM = ENEMY_CLOSE_M;

		SpawnEnemy(enemyM);
		if (!GetUtility(m_EnemyGroup))
		{
			Fail("no enemy group");
			return;
		}

		// 出した分隊は、北を向いている。敵のほうへ歩かせて、見つけさせる
		WalkSquad(SQUAD_WALK_M);
		m_Queue.CallLater(Sample, SAMPLE_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void SpawnEnemy(float distanceM)
	{
		m_EnemyGroup = SCR_AIGroup.Cast(SpawnAt(GROUP_US, OnGround(m_vSite + m_vDir * distanceM)));
		m_bEnemySpawned = true;
		if (GetUtility(m_EnemyGroup))
			GetUtility(m_EnemyGroup).SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);

		if (distanceM <= ENEMY_TO_M)
			return;

		// 1回歩かせるだけだと、見つける前に両方が着いて止まり、茂みに隠れたまま、見つからないことがあった (2026-12-25)。
		// 往復させて、見える所を何度も通らせる
		for (int i = 0; i < ENEMY_TRIPS; i++)
		{
			SendEnemyTo(OnGround(m_vSite + m_vDir * ENEMY_TO_M));
			SendEnemyTo(OnGround(m_vSite + m_vDir * ENEMY_FROM_M));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 敵の目を利かなくして、こちらを気付かせない。出した直後の分隊には、まだ兵士がいないので、記録のたびに呼ぶ
	protected void BlindEnemy()
	{
		if (!m_EnemyGroup)
			return;

		array<AIAgent> enemies = {};
		m_EnemyGroup.GetAgents(enemies);
		foreach (AIAgent enemy : enemies)
		{
			SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(enemy);
			if (!soldier || !soldier.m_UtilityComponent || !soldier.m_UtilityComponent.m_CombatComponent)
				continue;

			if (soldier.m_UtilityComponent.m_CombatComponent.GetPerceptionFactor() > 0)
				soldier.m_UtilityComponent.m_CombatComponent.SetPerceptionFactor(0);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected AIWaypoint WalkSquad(float distanceM)
	{
		AIWaypoint waypoint = AIWaypoint.Cast(SpawnAt(WP_MOVE, OnGround(m_vSite + m_vDir * distanceM)));
		if (waypoint)
			m_Group.AddWaypoint(waypoint);

		return waypoint;
	}

	//------------------------------------------------------------------------------------------------
	//! 撃った弾は、弾倉の残りの減り方で数える。本体の "OnProjectileShot" は、専用サーバーの AI の兵士では届かなかった (1.9.0.37、2026-12-25)
	protected void WatchShots(notnull SCR_AIGroup group)
	{
		array<AIAgent> agents = {};
		group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			IEntity body = agent.GetControlledEntity();
			if (!body)
				continue;

			m_aBodies.Insert(body);
			m_aAmmo.Insert(GetAmmo(body));
			m_aMagazines.Insert(GetMagazine(body));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static BaseMagazineComponent GetMagazine(notnull IEntity body)
	{
		BaseWeaponManagerComponent weapons = BaseWeaponManagerComponent.Cast(body.FindComponent(BaseWeaponManagerComponent));
		if (!weapons || !weapons.GetCurrentWeapon())
			return null;

		return weapons.GetCurrentWeapon().GetCurrentMagazine();
	}

	//------------------------------------------------------------------------------------------------
	//! 手に持つ武器の、弾倉の残り。弾倉がなければ、-1
	protected static int GetAmmo(notnull IEntity body)
	{
		BaseMagazineComponent magazine = GetMagazine(body);
		if (!magazine)
			return -1;

		return magazine.GetAmmoCount();
	}

	//------------------------------------------------------------------------------------------------
	protected void CountShots(notnull SCR_AIGroupUtilityComponent utility)
	{
		foreach (int i, IEntity body : m_aBodies)
		{
			if (!body)
				continue;

			int ammo = GetAmmo(body);
			int fired = m_aAmmo[i] - ammo;
			m_aAmmo[i] = ammo;
			// 武器や弾倉を替えただけでも、残りは変わる
			BaseMagazineComponent magazine = GetMagazine(body);
			bool swapped = !magazine || magazine != m_aMagazines[i];
			m_aMagazines[i] = magazine;
			if (swapped || fired <= 0)
				continue;

			m_iShots += fired;
			if (utility.SKM_GetEngage().IsActive())
				m_iShotsWaiting += fired;

			if (m_iFirstShotMs < 0)
				m_iFirstShotMs = m_iClock;

			if (m_aShooters.Contains(body))
				continue;

			m_aShooters.Insert(body);
			if (m_aShooters.Count() == 2)
				m_iSecondShooterMs = m_iClock;

			SKMT_Log.Line(string.Format("ENGAGESHOT,%1,t=%2,shooter=%3", m_sName, m_iClock, m_aShooters.Count()));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Sample()
	{
		m_iClock += SAMPLE_MS;
		KeepAwake(m_EnemyGroup);
		BlindEnemy();
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility)
		{
			Fail("squad gone");
			return;
		}

		CountShots(utility);
		if (m_iFoundMs < 0 && utility.SKM_GetState().GetStage() >= SKM_EAlertStage.CONTACT_NEAR)
			m_iFoundMs = m_iClock;

		SKM_SquadEngage engage = utility.SKM_GetEngage();
		if (m_iBeginMs < 0 && engage.GetMode() == SKM_EEngageMode.PREPARE)
		{
			m_iBeginMs = m_iClock;
			m_iListened = engage.SKMT_CountListened();
			RememberPositions();
		}

		if (m_iBeginMs >= 0 && m_iEndMs < 0 && !engage.IsActive())
		{
			m_iEndMs = m_iClock;
			m_iMovers = CountMovers();
			engage.SKMT_GetStanding(m_aStandBodies);
			foreach (IEntity body : m_aStandBodies)
			{
				m_aStandPos.Insert(body.GetOrigin());
			}
		}

		if (m_iEndMs >= 0 && m_iSeenMs < 0 && engage.SKMT_SeesEnemyNow(utility))
			m_iSeenMs = m_iClock;

		if (m_iEndMs >= 0 && m_iClock - m_iEndMs < ATTACK_MS)
			RememberSight(engage.m_aSKMT_FirePos);

		if (m_iEndMs >= 0 && m_iClock - m_iEndMs < WATCH_MS)
			RememberWatchers(engage);

		if (engage.KeepsPosts() && utility.SKM_GetBounds().GetPhase() != SKM_EBoundPhase.NONE)
			m_bBounded = true;

		if (OnSampled(utility, engage))
		{
			m_Queue.Remove(Sample);
			return;
		}

		if (m_iAskedMs < 0 && engage.m_iSKMT_Asked > 0)
			m_iAskedMs = m_iClock;

		bool waits = Waits();
		if (m_iAttackMs < 0 && !engage.IsActive() && (!waits || m_iEndMs >= 0) && IsAnyAttacking(utility))
			m_iAttackMs = m_iClock;

		if (m_iEndMs >= 0)
			RememberInvestigators(utility);

		if (m_iEndMs >= 0 && m_iClock - m_iEndMs == STAY_CHECK_MS)
			m_iLeftPost = CountLeftPost();

		if (m_iClock % 1000 == 0)
			LogSoldiers(utility);

		if (m_iFoundMs < 0 && m_iClock >= LOOK_FROM_MS && m_iClock % LOOK_EVERY_MS == 0)
			LookAtEnemy();

		if (engage.IsActive() && m_iEventMs < 0 && m_iClock - m_iBeginMs >= EVENT_AFTER_MS)
			StartEvent(utility, engage);

		int doneMs = m_iFirstShotMs;
		if (waits)
			doneMs = m_iEndMs;

		bool stillToFire = waits && FiresAfterWait() && m_iFirstShotMs < 0 && m_iClock - m_iEndMs <= SLOW_SHOT_MS;
		if (doneMs >= 0 && !stillToFire && m_iClock - doneMs >= WATCH_AFTER_MS)
		{
			m_Queue.Remove(Sample);
			Judge(engage, waits);
			return;
		}

		if (m_iClock > WAIT_MAX_MS && (Math.Max(m_iBeginMs, m_iFirstShotMs) < 0 || m_iClock - Math.Max(m_iBeginMs, m_iFirstShotMs) > FINISH_MAX_MS))
		{
			m_Queue.Remove(Sample);
			float askedM = engage.m_fSKMT_FirstAskedM;
			SKMT_Log.Line(string.Format("ENGAGELATE,%1,found=%2,begin=%3,firstShot=%4,askedM=%5", m_sName, m_iFoundMs, m_iBeginMs, m_iFirstShotMs, askedM));
			// 見分ける前に、調べに近づき、ごく近くで見分けた回。待たないのが正しいので、失敗にはしない
			if (waits && m_iBeginMs < 0 && askedM >= 0 && askedM <= SKM_AlertTuning.s_fFireAtOnceM + CLOSE_SLACK_M)
			{
				SKMT_Log.Line("UNTESTED," + m_sName + ",the squad came too close before it recognized the enemy, so it did not wait");
				Finish();
				return;
			}

			Fail(string.Format("nothing happened in time, begin=%1 firstShot=%2", m_iBeginMs, m_iFirstShotMs));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void StartEvent(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadEngage engage)
	{
		m_iEventMs = m_iClock;
		if (m_sName == "ENGAGE_SHOT")
			utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT);
		else if (m_sName == "ENGAGE_ORDER")
			utility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);
		else if (m_sName == "ENGAGE_PLAYER_FIRED")
			engage.SKMT_FireAsPlayer();
		else if (m_sName == "ENGAGE_SUPPRESS")
			OrderSuppression(utility);
	}

	//------------------------------------------------------------------------------------------------
	//! 制圧射撃のウェイポイントが足すのと、同じ活動を足す
	protected void OrderSuppression(notnull SCR_AIGroupUtilityComponent utility)
	{
		utility.AddAction(new SCR_AISuppressActivity(utility, null, MakeSuppressionTarget()));
	}

	//------------------------------------------------------------------------------------------------
	//! 球 (SCR_AISuppressionVolumeSphere) は使わない。縁を狙うときに、丸めの誤差で、負の数の平方根になり、サーバーが止まることがある
	//! (GetYRange。1.9.0.37、2026-12-25 に、専用サーバーで起きた)
	protected SCR_AISuppressionVolumeBase MakeSuppressionTarget()
	{
		vector center = OnGround(m_vSite + m_vDir * ENEMY_TO_M) + "0 1 0";
		return new SCR_AISuppressionVolumeBox(center - "3 1 3", center + "3 1 3");
	}

	//------------------------------------------------------------------------------------------------
	protected void RememberPositions()
	{
		m_aBeginPos.Clear();
		foreach (IEntity body : m_aBodies)
		{
			if (body)
				m_aBeginPos.Insert(body.GetOrigin());
			else
				m_aBeginPos.Insert(vector.Zero);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected int CountMovers()
	{
		int movers;
		foreach (int i, IEntity body : m_aBodies)
		{
			if (body && i < m_aBeginPos.Count() && vector.DistanceXZ(body.GetOrigin(), m_aBeginPos[i]) > 1.5)
				movers++;
		}

		return movers;
	}

	//------------------------------------------------------------------------------------------------
	//! 立ち止まった分隊に、敵のほうを見させる。見ているだけで、敵がいるとは教えない。
	//! 見つからなかった理由が分かるように、体の向きと敵の方向の差、敵までの線が通る兵士の数も、記録する
	protected void LookAtEnemy()
	{
		array<AIAgent> enemies = {};
		if (m_EnemyGroup)
			m_EnemyGroup.GetAgents(enemies);

		IEntity enemy;
		if (!enemies.IsEmpty())
			enemy = enemies[0].GetControlledEntity();

		if (!enemy)
			return;

		int clear;
		string angles;
		foreach (IEntity body : m_aBodies)
		{
			if (!body)
				continue;

			vector eye = body.GetOrigin() + "0 1.6 0";
			vector target = enemy.GetOrigin() + "0 1.4 0";
			vector toEnemy = target - eye;
			toEnemy[1] = 0;
			angles = angles + Math.Round(Math.Acos(Math.Clamp(vector.Dot(toEnemy.Normalized(), body.GetWorldTransformAxis(2)), -1, 1)) * Math.RAD2DEG).ToString() + "/";
			TraceParam trace = new TraceParam();
			trace.LayerMask = EPhysicsLayerDefs.ViewGeometry | EPhysicsLayerDefs.Foliage | EPhysicsLayerDefs.Projectile;
			trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
			trace.Start = eye;
			trace.End = target;
			trace.Exclude = body;
			GetGame().GetWorld().TraceMove(trace, null);
			if (!trace.TraceEnt || trace.TraceEnt == enemy)
				clear++;

			AIControlComponent control = AIControlComponent.Cast(body.FindComponent(AIControlComponent));
			SCR_ChimeraAIAgent agent;
			if (control)
				agent = SCR_ChimeraAIAgent.Cast(control.GetAIAgent());

			if (agent && agent.m_UtilityComponent)
				agent.m_UtilityComponent.m_LookAction.LookAt(target, SCR_AILookAction.PRIO_DANGER_EVENT, 3);
		}

		SKMT_Log.Line(string.Format("ENGAGELOOK,%1,t=%2,enemyM=%3,anglesDeg=%4,clear=%5", m_sName, m_iClock, Math.Round(vector.Distance(m_Group.GetCenterOfMass(), enemy.GetOrigin())), angles, clear));
	}

	//------------------------------------------------------------------------------------------------
	//! それぞれの位置に立てば、敵の兵士のだれかまで、線が通るかを、記録する
	protected void RememberSight(notnull array<vector> positions)
	{
		if (!m_EnemyGroup)
			return;

		m_aSightSamples.Resize(positions.Count());

		array<IEntity> squad = {};
		foreach (IEntity body : m_aBodies)
		{
			if (body)
				squad.Insert(body);
		}

		array<AIAgent> enemies = {};
		m_EnemyGroup.GetAgents(enemies);
		TraceParam trace = new TraceParam();
		trace.LayerMask = EPhysicsLayerDefs.ViewGeometry | EPhysicsLayerDefs.Foliage | EPhysicsLayerDefs.Projectile;
		trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		trace.ExcludeArray = squad;
		foreach (int i, vector pos : positions)
		{
			trace.Start = pos + "0 1.6 0";
			foreach (AIAgent agent : enemies)
			{
				IEntity enemy = agent.GetControlledEntity();
				if (!enemy)
					continue;

				trace.End = enemy.GetOrigin() + "0 1.4 0";
				if (GetGame().GetWorld().TraceMove(trace, null) < 1 && trace.TraceEnt != enemy)
					continue;

				m_aSightSamples[i] = m_aSightSamples[i] + 1;
				break;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 撃つ位置に着いた兵士が、狙う敵を、実際に見ているかと、留まらせている間に、立っていなかったかを、記録する
	protected void RememberWatchers(notnull SKM_SquadEngage engage)
	{
		m_aWatchSamples.Resize(m_aStandBodies.Count());
		foreach (int i, IEntity body : m_aStandBodies)
		{
			if (!body)
				continue;

			ChimeraCharacter character = ChimeraCharacter.Cast(body);
			SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(body.FindComponent(SCR_AICombatComponent));
			if (!combat || !character)
				continue;

			// 撃ち返されたら、本体の動きに戻り、しゃがむ。そうでなければ、見ている間は、ずっと立たせておくはず
			if (!engage.SKMT_WasShotAt() && m_iClock - m_iEndMs >= STAND_UP_MS && character.GetCharacterController().GetStance() != ECharacterStance.STAND)
				m_iLowSamples++;

			BaseTarget target = combat.GetCurrentTarget();
			if (target && target.GetTimeSinceSeen() < WATCH_SEEN_S)
				m_aWatchSamples[i] = m_aWatchSamples[i] + 1;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected int CountWatchers()
	{
		int watchers;
		foreach (int samples : m_aWatchSamples)
		{
			if (samples >= WATCH_SAMPLES)
				watchers++;
		}

		return watchers;
	}

	//------------------------------------------------------------------------------------------------
	//! 敵が見えていたはずの、撃つ位置の数
	protected int CountPostsWithSight()
	{
		int posts;
		foreach (int samples : m_aSightSamples)
		{
			if (samples >= SIGHT_SAMPLES)
				posts++;
		}

		return posts;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsAnyAttacking(notnull SCR_AIGroupUtilityComponent utility)
	{
		if (utility.GetCombatModeActual() == EAIGroupCombatMode.HOLD_FIRE)
			return false;

		foreach (SCR_AIInfoComponent info : utility.m_aInfoComponents)
		{
			SCR_ChimeraAIAgent agent = SKM_SquadAlertSensors.GetActiveAgent(info);
			if (agent && SKM_SquadAlertSensors.IsFiringAction(agent.m_UtilityComponent.GetCurrentAction()))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void RememberInvestigators(notnull SCR_AIGroupUtilityComponent utility)
	{
		foreach (SCR_AIInfoComponent info : utility.m_aInfoComponents)
		{
			SCR_ChimeraAIAgent agent = SKM_SquadAlertSensors.GetActiveAgent(info);
			if (!agent || !SCR_AIMoveAndInvestigateBehavior.Cast(agent.m_UtilityComponent.GetCurrentAction()))
				continue;

			IEntity body = agent.GetControlledEntity();
			if (body && !m_aInvestigators.Contains(body))
				m_aInvestigators.Insert(body);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 撃つ位置に着いていた兵士のうち、そこを離れた兵士の数。留まらせるのは、本体の撃つ行動に対してだけなので、
	//! 敵が見えず、調べに行った兵士は、数えない (2026-12-25 に、4人のうち2人が、撃ち始めて数秒で調べに行った回があった)
	protected int CountLeftPost()
	{
		int left;
		foreach (int i, IEntity body : m_aStandBodies)
		{
			if (body && !m_aInvestigators.Contains(body) && vector.DistanceXZ(body.GetOrigin(), m_aStandPos[i]) > STAY_M)
				left++;
		}

		return left;
	}

	//------------------------------------------------------------------------------------------------
	//! 留まらせるために足したものが、兵士に残っているか
	protected bool StillStays()
	{
		foreach (IEntity body : m_aStandBodies)
		{
			if (!body)
				continue;

			AIControlComponent control = AIControlComponent.Cast(body.FindComponent(AIControlComponent));
			SCR_ChimeraAIAgent agent;
			if (control)
				agent = SCR_ChimeraAIAgent.Cast(control.GetAIAgent());

			if (!agent)
				continue;

			if (agent.m_SKM_fStayUntilMs > 0 || agent.m_UtilityComponent.FindActionOfType(SKM_HoldSpotBehavior))
				return true;

			SCR_AICharacterSettingsComponent settings = SCR_AICharacterSettingsComponent.Cast(agent.FindComponent(SCR_AICharacterSettingsComponent));
			if (settings && settings.GetCurrentSetting(SCR_AICharacterStanceSettingBase, SCR_EAIBehaviorCause.COMBAT))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void LogSoldiers(notnull SCR_AIGroupUtilityComponent utility)
	{
		string line = "enemyAmmo=";
		array<AIAgent> enemies = {};
		if (m_EnemyGroup)
			m_EnemyGroup.GetAgents(enemies);

		foreach (AIAgent enemy : enemies)
		{
			if (enemy.GetControlledEntity())
				line = line + GetAmmo(enemy.GetControlledEntity()).ToString() + "/";
		}

		foreach (IEntity body : m_aBodies)
		{
			if (!body)
				continue;

			ChimeraCharacter character = ChimeraCharacter.Cast(body);
			AIControlComponent control = AIControlComponent.Cast(body.FindComponent(AIControlComponent));
			SCR_ChimeraAIAgent agent;
			if (control)
				agent = SCR_ChimeraAIAgent.Cast(control.GetAIAgent());

			if (!character || !agent || !agent.m_UtilityComponent)
				continue;

			string action = "-";
			AIActionBase current = agent.m_UtilityComponent.GetCurrentAction();
			if (current)
				action = current.Type().ToString();

			string seen = "-";
			BaseTarget target = agent.m_UtilityComponent.m_CombatComponent.GetCurrentTarget();
			if (target)
				seen = string.Format("%1/%2/%3", Math.Round(target.GetDistance()), target.IsEndangering(), Math.Round(target.GetTimeSinceSeen()));

			line = line + string.Format(" [%1 s%2 %3 a%4]", action, character.GetCharacterController().GetStance(), seen, GetAmmo(body));
		}

		SKMT_Log.Line(string.Format("ENGAGESQUAD,%1,t=%2,mode=%3,stage=%4,fire=%5,shots=%6,%7", m_sName, m_iClock, utility.SKM_GetEngage().GetMode(), utility.SKM_GetState().GetStage(), utility.GetCombatModeActual(), m_iShots, line));
	}

	//------------------------------------------------------------------------------------------------
	protected void Judge(notnull SKM_SquadEngage engage, bool waits)
	{
		int waitMs = m_iEndMs - m_iBeginMs;
		int shotAfterMs = m_iFirstShotMs - m_iEndMs;
		SKM_EEngageEnd end = engage.GetLastEnd();
		SKMT_Log.Line(string.Format("ENGAGE,%1,begin=%2,wait=%3,end=%4,firstShotAfterEnd=%5,shotsWaiting=%6,shooters=%7,movers=%8,spots=%9", m_sName, m_iBeginMs, waitMs, typename.EnumToString(SKM_EEngageEnd, end), shotAfterMs, m_iShotsWaiting, m_aShooters.Count(), m_iMovers, engage.m_iSKMT_AtPost));
		SKMT_Log.Line(string.Format("ENGAGETIME,%1,found=%2,firstShot=%3,secondShooter=%4,asked=%5,askedAt=%6,attackAt=%7", m_sName, m_iFoundMs, m_iFirstShotMs, m_iSecondShooterMs, engage.m_iSKMT_Asked, m_iAskedMs, m_iAttackMs));
		SKMT_Log.Line(string.Format("ENGAGESTAY,%1,atPost=%2,left=%3,stillStays=%4,seenAt=%5,sight=%6,holds=%7,listened=%8", m_sName, m_aStandBodies.Count(), m_iLeftPost, StillStays(), m_iSeenMs, CountPostsWithSight().ToString() + "/" + CountWatchers().ToString() + "/" + m_iLowSamples.ToString(), engage.SKMT_CountHolds(), m_iListened.ToString() + ">" + engage.SKMT_CountListened().ToString()));
		string problem;
		if (!waits)
		{
			// 見る間隔より短い間だけ待っても、終えた理由は残る
			if (m_iBeginMs >= 0 || end != SKM_EEngageEnd.NONE)
				problem = "waited before firing";
			else if (engage.m_iSKMT_Asked == 0)
				problem = "the squad fired without passing the decision to wait";
			else if (m_iAttackMs < 0 || m_iAttackMs - m_iAskedMs > ATTACK_MS || m_iFirstShotMs - m_iAskedMs > SLOW_SHOT_MS)
				problem = "took too long to fire";

			EndCase(problem);
			return;
		}

		if (m_iShotsWaiting > 0 || (m_iFirstShotMs >= 0 && m_iFirstShotMs < m_iEndMs))
			problem = "fired before the wait was over";
		else if (waitMs > SKM_AlertTuning.s_iPrepareMaxMs + TIMING_SLACK_MS)
			problem = "waited longer than the limit";
		else if (end == SKM_EEngageEnd.TIME_UP && !engage.m_bSKMT_SteppedOut)
			problem = "the limit came without stepping out";
		else if (m_bBounded)
			problem = "moved on in bounds while told to stay";
		else if (engage.SKMT_CountHolds() > 0 || engage.SKMT_CountListened() > 0)
			problem = "something added for the wait was left behind";

		// 打ち切る前に、全員が着いていた回
		if (problem.IsEmpty() && m_sName == "ENGAGE_CUT_SHORT" && engage.m_bSKMT_SteppedOut && engage.m_aSKMT_CutBodies.IsEmpty())
		{
			SKMT_Log.Line("UNTESTED," + m_sName + ",nobody was still moving when the limit came");
			Finish();
			return;
		}

		if (problem.IsEmpty())
			problem = JudgeWait(engage, end, waitMs);

		if (!problem.IsEmpty() || !FiresAfterWait())
		{
			EndCase(problem);
			return;
		}

		problem = JudgeFiring();
		// 1人は、すぐ撃った。2人目に敵が見えていなければ、そろって撃つかは、分からない
		if (problem == NOT_TOGETHER && CountWatchers() < 2 && m_iLowSamples < LOW_SAMPLES)
		{
			SKMT_Log.Line("UNTESTED," + m_sName + ",fewer than two soldiers at their posts kept seeing the enemy: " + problem);
			Finish();
			return;
		}

		// 待つ間に、歩いている敵が茂みの陰に入り、待ち終わっても、だれにも見えない回がある (2026-12-25)。
		// 見えない敵は、すぐには撃てない。場所を指定した制圧射撃は、見えなくても撃つ。
		// 撃つ位置から線が通っていたのに見つけなかった回は、位置や姿勢が悪いことがあるので、失敗にする
		if (!problem.IsEmpty() && m_sName != "ENGAGE_SUPPRESS" && CountPostsWithSight() == 0 && (m_iSeenMs < 0 || m_iSeenMs - m_iEndMs > ATTACK_MS))
		{
			SKMT_Log.Line("UNTESTED," + m_sName + ",the enemy was out of sight when the wait was over: " + problem);
			Finish();
			return;
		}

		EndCase(problem);
	}

	//------------------------------------------------------------------------------------------------
	//! 待ち方と、待つのをやめた理由の、よくない点。なければ空
	protected string JudgeWait(notnull SKM_SquadEngage engage, SKM_EEngageEnd end, int waitMs)
	{
		bool soon = waitMs <= EVENT_AFTER_MS + TIMING_SLACK_MS;
		if (m_sName == "ENGAGE_ORDER" && (end != SKM_EEngageEnd.ORDER || m_iShots > 0))
			return "did not obey the order to hold fire";

		if (m_sName == "ENGAGE_SHOT" && (end != SKM_EEngageEnd.SHOT_AT || !soon))
			return "kept waiting after being shot at";

		if (m_sName == "ENGAGE_PLAYER_FIRED" && (end != SKM_EEngageEnd.PLAYER_FIRED || !soon || m_iListened < 1))
			return "kept waiting after the player fired, or did not listen";

		if (m_sName == "ENGAGE_SUPPRESS" && (end != SKM_EEngageEnd.ORDER || !soon))
			return "kept waiting after the order to suppress";

		if (m_sName == "ENGAGE_LIMIT" && (end != SKM_EEngageEnd.TIME_UP || waitMs < SKM_AlertTuning.s_iPrepareMaxMs - TIMING_SLACK_MS))
			return "did not wait until the limit";

		if (m_sName == "ENGAGE_CUT_SHORT" && (end != SKM_EEngageEnd.TIME_UP || engage.m_iSKMT_AtPost != m_aStandBodies.Count() || StandsAny(engage.m_aSKMT_CutBodies)))
			return "soldiers who had not arrived were told to stay";

		if (m_sName != "ENGAGE_PREPARE")
			return "";

		if (end != SKM_EEngageEnd.READY || m_iMovers == 0 || engage.m_iSKMT_AtPost < 2 || !engage.m_aSKMT_CutBodies.IsEmpty())
			return "did not take their posts";

		if (m_aStandBodies.Count() != engage.m_iSKMT_AtPost)
			return "not everyone at a post was told to stay";

		if (StillStays())
			return "was still held at the post";

		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! 撃つ位置に着いた兵士として、立たせた中に、bodies のだれかがいるか
	protected bool StandsAny(notnull array<IEntity> bodies)
	{
		foreach (IEntity body : bodies)
		{
			if (body && m_aStandBodies.Contains(body))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 待つのをやめた後の撃ち方の、よくない点。なければ空
	protected string JudgeFiring()
	{
		int shotAfterMs = m_iFirstShotMs - m_iEndMs;
		if (m_iFirstShotMs < 0 || shotAfterMs > SLOW_SHOT_MS || m_iAttackMs < 0 || m_iAttackMs - m_iEndMs > ATTACK_MS)
			return "did not fire after waiting";

		if ((m_sName == "ENGAGE_PREPARE" || m_sName == "ENGAGE_LIMIT") && shotAfterMs > REACT_MS)
			return "did not fire right away from their posts";

		if (m_sName != "ENGAGE_PREPARE")
			return "";

		if (m_iLeftPost > 0)
			return "left their posts right after firing";

		if (m_iFirstShotMs - m_iFoundMs > SKM_AlertTuning.s_iPrepareMaxMs + REACT_MS)
			return "took too long from finding the enemy to firing";

		// 確かめられなかった回に変わることがあるので、ほかの失敗を隠さないように、最後に見る
		if (m_aShooters.Count() < 2 || m_iSecondShooterMs - m_iEndMs > REACT_MS)
			return NOT_TOGETHER;

		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! problem が空なら合格
	protected void EndCase(string problem)
	{
		if (!problem.IsEmpty())
		{
			Fail(problem);
			return;
		}

		SKMT_Log.Line("PASS," + m_sName);
		Finish();
	}
}
