//! サーバーの負荷を測る。多数の AI の分隊を出し、同じ配置と同じ命令で動かして、1フレームの長さを記録する。
//! Mod の本体 (addon/) に依存しない。Mod を入れない起動でも、同じものを測れるようにするため
class SKMB_Bench
{
	protected static const ResourceName GROUP_US = "{84E5BBAB25EA23E5}Prefabs/Groups/BLUFOR/Group_US_FireTeam.et";
	protected static const ResourceName GROUP_USSR = "{30ED11AA4F0D41E5}Prefabs/Groups/OPFOR/Group_USSR_FireGroup.et";
	protected static const ResourceName WP_MOVE = "{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et";

	// 4人の分隊が30で、120人。この Mod の処理の多くは分隊ごとなので、分隊が小さいほど、同じ人数でも重くなる
	protected static const int SQUADS = 30;
	protected static const int SQUAD_SIZE = 4;
	protected static const int AI_LIMIT = 200;
	protected static const int COLUMNS = 5;
	protected static const float SPACING_M = 40;
	protected static const int NEAR_COLUMNS = 7;
	protected static const float NEAR_ROW_M = 25;
	protected static const float FRONT_GAP_M = 200;
	protected static const float MARCH_M = 500;

	// 本体は、兵士を少しずつ出す
	protected static const int SPAWN_LIMIT_S = 180;
	// 測り始めの記録を、道具 (tools/bench.sh) が読む間に、測る時間を始めない。読む処理で、フレームが遅れるため
	protected static const int SETTLE_S = 5;
	// 前半は、出会って戦い始めるまで。この Mod の重い処理 (隠れる場所の検索など) は、ここに集まる。後半は、続いている戦闘
	protected static const int PHASE_S = 60;
	protected static const int PHASES = 2;

	protected static ref SKMB_Bench s_Instance;

	protected string m_sScenario;
	protected ref array<SCR_AIGroup> m_aGroups = {};
	protected ref array<vector> m_aStarts = {};
	protected ref SKMB_FrameStats m_Phase;
	protected int m_iWaitedS;
	protected int m_iMeasuredS;
	protected int m_iPhase;
	protected int m_iPhaseStartTick;
	protected int m_iNextVictim;
	protected int m_iSamples;
	protected int m_iSoldiers;
	protected int m_iFightingSum;
	protected int m_iMovingSum;
	protected ref map<IEntity, vector> m_mLastPos = new map<IEntity, vector>();

	//------------------------------------------------------------------------------------------------
	static void Start()
	{
		s_Instance = new SKMB_Bench();
		s_Instance.Begin();
	}

	//------------------------------------------------------------------------------------------------
	static void Tick(float timeslice)
	{
		if (!s_Instance || !s_Instance.m_Phase)
			return;

		s_Instance.m_Phase.Add(timeslice * 1000);
		// 前後のログから、何をしていたフレームかを調べるため
		if (timeslice * 1000 > SKMB_FrameStats.SLOW_MS)
			Line("SLOW,ms=" + timeslice * 1000);
	}

	//------------------------------------------------------------------------------------------------
	protected static void Line(string text)
	{
		Print("SKMB," + text, LogLevel.NORMAL);
	}

	//------------------------------------------------------------------------------------------------
	protected void Fail(string reason)
	{
		Line("FAIL," + reason);
		Line("END");
	}

	//------------------------------------------------------------------------------------------------
	protected void Begin()
	{
		System.GetCLIParam("skmbScenario", m_sScenario);
		if (m_sScenario != "MARCH" && m_sScenario != "NEAR" && m_sScenario != "FIGHT" && m_sScenario != "SNIPE")
		{
			Fail("unknown scenario " + m_sScenario);
			return;
		}

		// 上限に当たると、出した兵士の一部が動かず、起動ごとに人数が変わる
		AIWorld aiWorld = GetGame().GetAIWorld();
		Line(string.Format("BEGIN,scenario=%1,limitBefore=%2", m_sScenario, aiWorld.GetLimitOfActiveAIs()));
		aiWorld.SetLimitOfActiveAIs(AI_LIMIT);

		// Arland の飛行場の近く。自動テストと同じ場所 (tests/ の SKMT_Case.GetSite)
		vector center = Vector(2751, 0, 1304);
		vector forward = Vector(0.8, 0, 0.6);
		vector side = Vector(-0.6, 0, 0.8);
		for (int i = 0; i < SQUADS; i++)
		{
			bool west = i % 2 == 0;
			int place = i / 2;
			// int のまま求めてから使う。float の式の中では、% を使えない
			int column = place % COLUMNS;
			int row = place / COLUMNS;
			float depth = FRONT_GAP_M * 0.5 + row * SPACING_M;
			if (west)
				depth = -depth;

			// NEAR では、2つの分隊を戦わせ、残りを、その手前から横へ歩かせて、全部の分隊に、銃声の聞こえる所を通らせる。残りの分隊も、敵を見つければ、戦いに加わる
			if (m_sScenario == "NEAR")
			{
				column = (i - 2) % NEAR_COLUMNS;
				row = (i - 2) / NEAR_COLUMNS;
				depth = -(FRONT_GAP_M * 0.5 + row * NEAR_ROW_M);
				if (i < 2)
					depth = 60 - i * 40;
			}

			float across = (column - (COLUMNS - 1) * 0.5) * SPACING_M;
			if (m_sScenario == "NEAR")
			{
				across = 0;
				if (i >= 2)
					across = -(column + 1) * SPACING_M;
			}

			vector pos = center + forward * depth + side * across;
			pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
			if (pos[1] < 1)
			{
				Fail(string.Format("squad %1 would spawn in the sea at %2", i, pos));
				return;
			}

			// 移動だけを測るときは、全員を同じ陣営にして、戦闘を起こさない
			ResourceName prefab = GROUP_USSR;
			if ((m_sScenario == "FIGHT" && !west) || (m_sScenario == "NEAR" && i == 0))
				prefab = GROUP_US;

			SCR_AIGroup group = SCR_AIGroup.Cast(SpawnAt(prefab, pos));
			if (!group)
			{
				Fail("no group");
				return;
			}

			m_aGroups.Insert(group);
			m_aStarts.Insert(pos);
		}

		GetGame().GetCallqueue().CallLater(WaitSpawn, 1000);
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity SpawnAt(ResourceName res, vector pos)
	{
		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(params.Transform);
		params.Transform[3] = pos;
		return GetGame().SpawnEntityPrefab(Resource.Load(res), GetGame().GetWorld(), params);
	}

	//------------------------------------------------------------------------------------------------
	protected void GetSoldiers(notnull array<AIAgent> soldiers)
	{
		foreach (SCR_AIGroup group : m_aGroups)
		{
			if (!group)
				continue;

			array<AIAgent> agents = {};
			group.GetAgents(agents);
			soldiers.InsertAll(agents);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void WaitSpawn()
	{
		m_iWaitedS++;
		array<AIAgent> soldiers = {};
		GetSoldiers(soldiers);
		foreach (AIAgent spawned : soldiers)
		{
			// 倒れると、起動ごとに違う速さで人数が減り、比べられない。全員が出そろうまでに十数秒かかり、その間にも、近い分隊どうしは撃ち合う
			IEntity body = spawned.GetControlledEntity();
			SCR_DamageManagerComponent damage = null;
			if (body)
				damage = SCR_DamageManagerComponent.GetDamageManager(body);

			if (damage)
				damage.EnableDamageHandling(false);
		}

		if (soldiers.Count() < SQUADS * SQUAD_SIZE)
		{
			if (m_iWaitedS >= SPAWN_LIMIT_S)
			{
				Fail(string.Format("only %1 soldiers spawned", soldiers.Count()));
				return;
			}

			GetGame().GetCallqueue().CallLater(WaitSpawn, 1000);
			return;
		}

		foreach (AIAgent soldier : soldiers)
		{
			// プレイヤーがいないと、本体は、すべての兵士を休ませる。いちばん細かく動かす。実際のサーバーより重い側になる
			soldier.PreventMaxLOD();
			soldier.SetPermanentLOD(0);
		}

		Line(string.Format("READY,waited=%1,soldiers=%2,active=%3", m_iWaitedS, soldiers.Count(), GetGame().GetAIWorld().GetCurrentNumOfActiveAIs()));
		Line("PHASE_BEGIN,1");
		GetGame().GetCallqueue().CallLater(StartMeasure, SETTLE_S * 1000);
	}

	//------------------------------------------------------------------------------------------------
	//! 戦闘では、向かいの分隊の出発点。移動だけのときは、相手の列をよけずに同じ向きへ進める所
	protected vector GetGoal(int i)
	{
		if (m_sScenario == "FIGHT")
		{
			if (i % 2 == 0)
				return m_aStarts[i + 1];

			return m_aStarts[i - 1];
		}

		// 戦う2つの分隊は、その場に留める
		if (m_sScenario == "NEAR" && i < 2)
			return m_aStarts[i];

		vector heading = Vector(0.8, 0, 0.6);
		if (m_sScenario == "NEAR")
			heading = Vector(-0.6, 0, 0.8);

		vector goal = m_aStarts[i] + heading * MARCH_M;
		goal[1] = GetGame().GetWorld().GetSurfaceY(goal[0], goal[2]);
		if (goal[1] < 1)
		{
			Line(string.Format("GOAL_REVERSED,squad=%1", i));
			goal = m_aStarts[i] - heading * MARCH_M;
			goal[1] = GetGame().GetWorld().GetSurfaceY(goal[0], goal[2]);
		}

		return goal;
	}

	//------------------------------------------------------------------------------------------------
	protected void StartMeasure()
	{
		if (m_iPhase == 0)
		{
			foreach (int i, SCR_AIGroup group : m_aGroups)
			{
				AIWaypoint wp = AIWaypoint.Cast(SpawnAt(WP_MOVE, GetGoal(i)));
				if (wp)
					group.AddWaypoint(wp);
			}

			// 前半の間に、すべての分隊を1回ずつ。最後の分隊が隠れるまでの処理も、前半に入るように、少し早く終える
			if (m_sScenario == "SNIPE")
				GetGame().GetCallqueue().CallLater(SnipeNext, (PHASE_S - 5) * 1000 / SQUADS, true);
		}

		// 前の測る時間の最後からは5秒より空くので、比べる元の位置を、取り直す。数えた分は、すぐ下で捨てる
		m_mLastPos.Clear();
		CountActivity();

		m_iPhase++;
		m_iMeasuredS = 0;
		m_iSamples = 0;
		m_iFightingSum = 0;
		m_iMovingSum = 0;
		m_Phase = new SKMB_FrameStats();
		m_iPhaseStartTick = System.GetTickCount();
		GetGame().GetCallqueue().CallLater(Measure, 5000);
	}

	//------------------------------------------------------------------------------------------------
	//! 次の分隊の1人を気絶させ、もう1人に、すぐ近くを敵の弾が通ったことにする。見えない相手に撃たれた形。
	//! ダメージを無効にしているので、撃ち合いでは、だれも倒れず、この場面が起きない。本体の仕組みだけを使うので、Mod のない起動でも、同じことが起きる
	protected void SnipeNext()
	{
		if (m_iNextVictim >= m_aGroups.Count())
		{
			GetGame().GetCallqueue().Remove(SnipeNext);
			return;
		}

		SCR_AIGroup group = m_aGroups[m_iNextVictim];
		m_iNextVictim++;
		array<AIAgent> agents = {};
		if (group)
			group.GetAgents(agents);

		if (agents.Count() < 2)
			return;

		ChimeraCharacter victim = ChimeraCharacter.Cast(agents[agents.Count() - 1].GetControlledEntity());
		SCR_ChimeraAIAgent witness = SCR_ChimeraAIAgent.Cast(agents[0]);
		if (!victim || !witness || !witness.m_UtilityComponent)
			return;

		victim.GetCharacterController().SetUnconscious(true);
		witness.m_UtilityComponent.m_ThreatSystem.ThreatProjectileFlyby(1);
	}

	//------------------------------------------------------------------------------------------------
	protected void Measure()
	{
		m_iMeasuredS += 5;
		CountActivity();
		if (m_iMeasuredS < PHASE_S)
		{
			GetGame().GetCallqueue().CallLater(Measure, 5000);
			return;
		}

		SKMB_FrameStats stats = m_Phase;
		m_Phase = null;
		Line(string.Format("RESULT,scenario=%1,phase=%2,realMs=%3,soldiers=%4,fighting=%5,moving=%6,", m_sScenario, m_iPhase, System.GetTickCount(m_iPhaseStartTick), m_iSoldiers, m_iFightingSum / m_iSamples, m_iMovingSum / m_iSamples) + stats.ToLogString());
		if (m_iPhase >= PHASES)
		{
			Line("END");
			return;
		}

		Line(string.Format("PHASE_BEGIN,%1", m_iPhase + 1));
		GetGame().GetCallqueue().CallLater(StartMeasure, SETTLE_S * 1000);
	}

	//------------------------------------------------------------------------------------------------
	//! 状況が、起動ごとに同じように起きているかを見るための数。撃つ行動を取っている兵士と、5秒で 3 m より動いた兵士
	protected void CountActivity()
	{
		array<AIAgent> soldiers = {};
		GetSoldiers(soldiers);
		m_iSamples++;
		m_iSoldiers = 0;
		foreach (AIAgent agent : soldiers)
		{
			SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(agent);
			IEntity body = agent.GetControlledEntity();
			if (!soldier || !body || !soldier.m_UtilityComponent)
				continue;

			m_iSoldiers++;
			AIActionBase action = soldier.m_UtilityComponent.GetCurrentAction();
			if (SCR_AIAttackBehavior.Cast(action) || SCR_AISuppressBehavior.Cast(action))
				m_iFightingSum++;

			vector pos = body.GetOrigin();
			vector last;
			if (m_mLastPos.Find(body, last) && vector.Distance(last, pos) > 3)
				m_iMovingSum++;

			m_mLastPos.Set(body, pos);
		}
	}
}
