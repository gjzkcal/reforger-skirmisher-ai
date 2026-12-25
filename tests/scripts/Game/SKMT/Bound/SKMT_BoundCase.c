//! 接敵間近の分隊に、林を通る移動を命じて、敵のいる方向から隠れられる所にいた割合と、姿勢、構えを測る。
//! BOUND_AHEAD: 同じ道を、先に機能を切って (本体のまま)、次に入れて歩かせ、比べる。BOUND_OPEN: 隠れる所のない場所を渡る。
//! BOUND_STOP: 途中で、プレイヤーの「停止」と同じく、ウェイポイントをすべて外す。BOUND_FORCED: プレイヤーの、強制の命令。
//! BOUND_ENGAGED: 途中で交戦に上がり、また接敵間近に戻る。BOUND_WARY: 途中で警戒に下がる。
//! BOUND_DOWN: 移っている途中の兵士が、意識を失う。BOUND_PLAYER: 分隊員の1人がプレイヤー。BOUND_TOWN: 建物の間を通る。
//! BOUND_FAR: 目的地が、600 m 以上先
class SKMT_BoundCase : SKMT_HideSiteCase
{
	protected static const float HALF_ROUTE_M = 80;
	// 出発の時点で、近くの銃声 (200 m) に入る
	protected static const float DANGER_BEYOND_M = 40;
	protected static const int ROUTE_POINTS = 11;
	protected static const float COVER_RADIUS_M = 20;
	protected static const int COVERED_POINTS_MIN = 8;
	protected static const int COVER_MIN = 3;
	protected static const int TREES_MAX = 8;
	protected static const int SPAWN_WAIT_MS = 6000;
	protected static const int SAMPLE_MS = 1000;
	protected static const int LOG_EVERY = 5;
	protected static const int WALK_MAX_S = 300;
	// 敵のほうから隠れられる所にいた割合が、本体より、これだけは上がる
	protected static const float NEAR_GAIN_MIN = 0.15;
	protected static const float COMPLETION_M = 8;
	protected static const int KEEP_STAGE_S = 60;
	// 45度
	protected static const float FACING_COS = 0.7;
	protected static const int REACT_S = 4;
	protected static const int RESUME_S = 15;
	protected static const float FAR_MAX_M = 1000;
	protected static const float FAR_MIN_M = 600;
	protected static const float FAR_STEP_M = 50;
	protected static const int FAR_WAIT_S = 90;
	protected static const float RAISED_MIN = 0.8;
	protected static const float FACING_MIN = 0.8;
	// 本体は、ずっと立って歩く
	protected static const float UPRIGHT_MAX = 0.8;
	// 走って渡る間は、本体と同じく、ほとんど立っている
	protected static const float DASH_UPRIGHT_MIN = 0.6;
	// 移る途中で足を止めていないかだけを見る。全力で走る指定でも、測った平均は 3.7〜4.2 m/s で、しゃがんで走るときと重なるので、
	// 速さでは見分けられない。指定が効いているかは、SamplePace で見る
	protected static const float DASH_SPEED_MIN = 3;
	// 隠れる所に着いたときは、4秒待つ。走って渡った後は、待たない
	protected static const float DASH_WAIT_MAX_MS = 3000;

	protected vector m_vFrom;
	protected vector m_vTo;
	protected vector m_vDanger;
	protected AIWaypoint m_Waypoint;
	protected AIWaypoint m_NextWaypoint;
	protected bool m_bModOn;
	protected int m_iSamples;
	protected int m_iNearSpot;
	protected int m_iUnseen;
	protected int m_iUpright;
	protected int m_iRaised;
	protected float m_fVanillaNearSpot;
	protected bool m_bSavedMovement = true;
	protected int m_iDashes;
	protected int m_iHolding;
	protected int m_iFacing;
	protected float m_fSpeedSum;
	// 途中の出来事 (命令や、段階の変化) を起こした時刻。起こすまでは -1
	protected int m_iEventS = -1;
	protected SCR_ChimeraAIAgent m_Down;
	// 出来事の後始末を、確かめ終えたか
	protected bool m_bEventChecked;
	protected int m_iPaced;
	protected int m_iWrongPace;
	protected int m_iMoving;
	protected float m_fMovingSpeedSum;
	protected float m_fTopSpeed;
	protected bool m_bSawNear;
	protected bool m_bReturned;
	protected AIAgent m_Player;

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		m_bSavedMovement = SKM_Settings.Get().m_bMovement;
		if (!PickRoute())
		{
			Fail("no route");
			return;
		}

		SKMT_Log.Line(string.Format("BOUNDROUTE,%1,from=%2,to=%3,danger=%4", m_sName, m_vFrom, m_vTo, m_vDanger));
		StartWalk(m_sName != "BOUND_AHEAD");
	}

	//------------------------------------------------------------------------------------------------
	void OnDash(notnull SCR_AIGroup group)
	{
		if (group == m_Group)
			m_iDashes++;
	}

	//------------------------------------------------------------------------------------------------
	override bool ActsAsPlayer(notnull IEntity entity)
	{
		return m_Player && m_Player.GetControlledEntity() == entity;
	}

	//------------------------------------------------------------------------------------------------
	// 敵のいる方向から、地形に遮られずに見えていて、木や茂みがまばらにある道を選ぶ。どこにいても見えない道では、本体の移動でも、
	// ずっと隠れていることになり、差が出ない
	protected bool PickRoute()
	{
		vector mins, maxs;
		GetGame().GetWorldEntity().GetWorldBounds(mins, maxs);
		array<vector> dirs = {Vector(0.8, 0, 0.6), Vector(-0.8, 0, -0.6), Vector(-0.6, 0, 0.8), Vector(0.6, 0, -0.8)};
		int best;
		for (int x = 1; x < SITE_GRID; x++)
		{
			for (int z = 1; z < SITE_GRID; z++)
			{
				vector site = Vector(maxs[0] * x / SITE_GRID, 0, maxs[2] * z / SITE_GRID);
				foreach (vector dir : dirs)
				{
					int score = ScoreRoute(site, dir);
					if (score <= best)
						continue;

					best = score;
					m_vFrom = OnGround(site - dir * HALF_ROUTE_M);
					m_vTo = OnGround(site + dir * HALF_ROUTE_M);
					m_vDanger = OnGround(site + dir * (HALF_ROUTE_M + DANGER_BEYOND_M));
				}
			}
		}

		SKMT_Log.Line(string.Format("BOUNDSCORE,%1,score=%2,points=%3", m_sName, best, ROUTE_POINTS));
		if (m_sName == "BOUND_FAR" && best > 0)
			return ExtendRoute();

		return best > 0;
	}

	//------------------------------------------------------------------------------------------------
	//! 同じ出発点から、いちばん遠い陸の上を、目的地にする
	protected bool ExtendRoute()
	{
		vector mins, maxs;
		GetGame().GetWorldEntity().GetWorldBounds(mins, maxs);
		for (float distanceM = FAR_MAX_M; distanceM >= FAR_MIN_M; distanceM -= FAR_STEP_M)
		{
			for (int angle = 0; angle < 360; angle += 30)
			{
				vector to = OnGround(m_vFrom + Vector(Math.Sin(angle * Math.DEG2RAD), 0, Math.Cos(angle * Math.DEG2RAD)) * distanceM);
				if (to[0] < mins[0] || to[2] < mins[2] || to[0] > maxs[0] || to[2] > maxs[2] || to[1] < 3)
					continue;

				m_vTo = to;
				return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 道の途中の点のうち、そばに木か茂みのある点の数と、そのまま歩くと敵のほうから見える点の数の、合計。使えない道なら 0
	protected int ScoreRoute(vector site, vector dir)
	{
		vector eye = OnGround(site + dir * (HALF_ROUTE_M + DANGER_BEYOND_M)) + "0 1.6 0";
		if (!IsOnLand(eye))
			return 0;

		TraceParam trace = new TraceParam();
		trace.Start = eye;
		trace.LayerMask = EPhysicsLayerDefs.Terrain;
		trace.Flags = TraceFlags.WORLD;
		int visible;
		for (int i = 0; i < ROUTE_POINTS; i++)
		{
			trace.End = RoutePoint(site, dir, i) + "0 1 0";
			if (trace.End[1] < 3)
				return 0;

			if (GetGame().GetWorld().TraceMove(trace, null) >= 1)
				visible++;
		}

		if (visible < ROUTE_POINTS - 2 && m_sName != "BOUND_TOWN")
			return 0;

		int covered;
		for (int j = 0; j < ROUTE_POINTS; j++)
		{
			m_iTrees = 0;
			m_iBushes = 0;
			m_iBuildings = 0;
			GetGame().GetWorld().QueryEntitiesBySphere(RoutePoint(site, dir, j), COVER_RADIUS_M, CountEntity);
			if (m_sName == "BOUND_TOWN")
			{
				// 出発点と目的地が、建物の中や、すぐそばにならないようにする
				if (m_iBuildings > 0 && (j == 0 || j == ROUTE_POINTS - 1))
					return 0;

				if (m_iBuildings > 0)
					covered++;

				continue;
			}

			if (m_iBuildings > 0)
				return 0;

			if (m_sName == "BOUND_OPEN")
			{
				if (m_iTrees + m_iBushes == 0)
					covered++;

				continue;
			}

			if (m_iTrees + m_iBushes >= COVER_MIN && m_iTrees <= TREES_MAX)
				covered++;
		}

		if (m_sName == "BOUND_TOWN" || m_sName == "BOUND_OPEN")
			return covered;

		if (covered < COVERED_POINTS_MIN)
			return 0;

		// 木や茂みで、初めから見えない道では、本体の移動でも隠れていることになり、差が出ない
		trace.LayerMask = EPhysicsLayerDefs.ViewGeometry | EPhysicsLayerDefs.Foliage | EPhysicsLayerDefs.Projectile;
		trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		int seen;
		for (int k = 0; k < ROUTE_POINTS; k++)
		{
			trace.End = RoutePoint(site, dir, k) + "0 1.4 0";
			if (GetGame().GetWorld().TraceMove(trace, null) >= 1)
				seen++;
		}

		return covered + seen;
	}

	//------------------------------------------------------------------------------------------------
	protected vector RoutePoint(vector site, vector dir, int index)
	{
		return OnGround(site + dir * (HALF_ROUTE_M * 2 * index / (ROUTE_POINTS - 1) - HALF_ROUTE_M));
	}

	//------------------------------------------------------------------------------------------------
	protected void StartWalk(bool modOn)
	{
		m_bModOn = modOn;
		SKM_Settings.Get().m_bMovement = modOn;
		m_iWatchedS = 0;
		m_iSamples = 0;
		m_iNearSpot = 0;
		m_iUnseen = 0;
		m_iUpright = 0;
		m_iRaised = 0;
		m_iDashes = 0;
		m_iHolding = 0;
		m_iFacing = 0;
		m_fSpeedSum = 0;
		m_iEventS = -1;
		m_iPaced = 0;
		m_iWrongPace = 0;
		m_iMoving = 0;
		m_fMovingSpeedSum = 0;
		m_fTopSpeed = 0;
		m_bReturned = false;
		m_bSawNear = false;
		m_Group = SCR_AIGroup.Cast(SpawnAt(GROUP_US, m_vFrom));
		m_Queue.CallLater(Go, SPAWN_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void Go()
	{
		KeepAwake(m_Group);
		m_Waypoint = AIWaypoint.Cast(SpawnAt(WP_MOVE, m_vTo));
		m_NextWaypoint = AIWaypoint.Cast(SpawnAt(WP_MOVE, m_vFrom));
		if (!GetUtility(m_Group) || !m_Waypoint || !m_NextWaypoint)
		{
			Fail("no group or waypoint");
			return;
		}

		if (m_sName == "BOUND_PLAYER")
			m_Player = FindFollower();

		if (m_sName == "BOUND_FORCED")
			SCR_AIWaypoint.Cast(m_Waypoint).SetPriorityLevel(SCR_AIActionBase.PRIORITY_LEVEL_PLAYER);

		SaveHoldTimes();
		KeepStage();
		m_Waypoint.SetCompletionRadius(COMPLETION_M);
		m_Group.AddWaypoint(m_Waypoint);
		m_Group.AddWaypoint(m_NextWaypoint);
		m_Queue.CallLater(Sample, SAMPLE_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	protected AIAgent FindFollower()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			if (agent != m_Group.GetLeaderAgent())
				return agent;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected void KeepStage()
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		utility.SKM_GetState().SetDangerPos(m_vDanger);
		utility.SKM_Stimulate(SKM_EAlertStage.CONTACT_NEAR, SKM_EAlertReason.GUNSHOT_NEAR);
	}

	//------------------------------------------------------------------------------------------------
	protected void Sample()
	{
		m_iWatchedS++;
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility)
		{
			Fail("squad gone");
			return;
		}

		if (m_iWatchedS % KEEP_STAGE_S == 0 && m_iEventS < 0)
			KeepStage();

		if (utility.SKM_GetState().GetStage() == SKM_EAlertStage.CONTACT_NEAR)
			m_bSawNear = true;

		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (int i, AIAgent agent : agents)
		{
			SampleSoldier(i, SCR_ChimeraAIAgent.Cast(agent));
		}

		array<AIWaypoint> waypoints = {};
		m_Group.GetWaypoints(waypoints);
		vector leaderPos;
		IEntity leader = m_Group.GetLeaderEntity();
		if (leader)
			leaderPos = leader.GetOrigin();

		if (m_iWatchedS % LOG_EVERY == 0)
			SKMT_Log.Line(string.Format("BOUNDSQUAD,%1,on=%2,t=%3,phase=%4,left=%5,waypoints=%6,current=%7,activity=%8", m_sName, m_bModOn, m_iWatchedS, utility.SKM_GetBounds().GetPhase(), vector.DistanceXZ(leaderPos, m_vTo), waypoints.Count(), m_Group.GetCurrentWaypoint() == m_Waypoint, utility.GetCurrentAction()));

		if (!CheckEvent(utility, waypoints.Count()))
			return;

		bool completed = !waypoints.Contains(m_Waypoint);
		// 「停止」では、ウェイポイントを、このケースが外している
		if (m_sName == "BOUND_STOP" && m_iEventS > 0)
			return;

		if (!completed && m_iWatchedS < WALK_MAX_S)
			return;

		m_Queue.Remove(Sample);
		EndWalk(completed, vector.DistanceXZ(leaderPos, m_vTo), waypoints.Contains(m_NextWaypoint));
	}

	//------------------------------------------------------------------------------------------------
	//! \return 歩きの観察を、続けるか
	protected bool CheckEvent(notnull SCR_AIGroupUtilityComponent utility, int waypointCount)
	{
		SKM_EBoundPhase phase = utility.SKM_GetBounds().GetPhase();
		if (m_sName == "BOUND_FORCED" && phase != SKM_EBoundPhase.NONE)
			return EndEvent("bounds on a forced order");

		if (m_Player && UsesBoundAction(m_Player))
			return EndEvent("player was given a bound");

		if (!m_bModOn && (phase != SKM_EBoundPhase.NONE || CountBoundActions() > 0))
			return EndEvent("bounds while the setting is off");

		if (m_sName == "BOUND_FAR" && m_iEventS > 0)
			return EndEvent("");

		if (m_sName == "BOUND_FAR" && m_iWatchedS > FAR_WAIT_S)
			return EndEvent("no bounds on a long move");

		if (m_iEventS < 0)
		{
			// 着いて隠れている兵士と、まだ動いている兵士が、混ざるころに起こす
			if (phase == SKM_EBoundPhase.NONE || CountBoundActions() < 3 || utility.SKM_GetBounds().SKMT_GetBounds() < 2)
				return true;

			// 移っている兵士がいて、設定が付いているときに起こさないと、後始末を見たことにならない
			if (CountBoundSettings() == 0)
				return true;

			if (StartEvent(utility))
				m_iEventS = m_iWatchedS;

			return true;
		}

		int sinceS = m_iWatchedS - m_iEventS;
		if (m_sName == "BOUND_ENGAGED" && m_bReturned)
		{
			if (phase != SKM_EBoundPhase.NONE)
				return EndEvent("");

			if (sinceS > REACT_S + RESUME_S)
				return EndEvent("did not resume");

			return true;
		}

		if (m_sName == "BOUND_DOWN")
		{
			if (sinceS == 1 && (!m_Down || !m_Down.m_InfoComponent.HasUnitState(EUnitState.UNCONSCIOUS)))
				return EndEvent("the soldier was not knocked out");

			if (utility.SKM_GetBounds().SKMT_WaitedForNobody())
				return EndEvent("waited for the soldier who is down");
		}

		if (sinceS != REACT_S || (m_sName != "BOUND_STOP" && m_sName != "BOUND_ENGAGED" && m_sName != "BOUND_WARY"))
			return true;

		int left = CountBoundActions();
		int settings = CountBoundSettings();
		SKMT_Log.Line(string.Format("BOUNDEVENT,%1,phase=%2,actions=%3,settings=%4,waypoints=%5,stage=%6", m_sName, phase, left, settings, waypointCount, utility.SKM_GetState().GetStage()));
		if (phase != SKM_EBoundPhase.NONE || left > 0 || settings > 0)
			return EndEvent("bounds left behind");

		m_bEventChecked = true;
		if (m_sName == "BOUND_STOP")
		{
			if (waypointCount > 0)
				return EndEvent("waypoints came back");

			return EndEvent("");
		}

		if (m_sName == "BOUND_ENGAGED")
		{
			m_bReturned = true;
			SKM_AlertTuning.s_iEngagedHoldMs = 0;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! \return 出来事を起こせたか。起こせなければ、次の秒に、また試す
	protected bool StartEvent(notnull SCR_AIGroupUtilityComponent utility)
	{
		if (m_sName == "BOUND_ENGAGED")
			utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT);

		if (m_sName == "BOUND_WARY")
			SKM_AlertTuning.s_iContactNearHoldMs = 0;

		if (m_sName == "BOUND_DOWN")
			return KnockOutMover();

		if (m_sName != "BOUND_STOP")
			return true;

		array<AIWaypoint> waypoints = {};
		m_Group.GetWaypoints(waypoints);
		foreach (AIWaypoint waypoint : waypoints)
		{
			m_Group.RemoveWaypoint(waypoint);
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool KnockOutMover()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(agent);
			if (!soldier || soldier == m_Group.GetLeaderAgent() || !SKM_MoveToSpotBehavior.Cast(soldier.m_UtilityComponent.GetCurrentAction()))
				continue;

			SCR_CharacterDamageManagerComponent.Cast(soldier.GetControlledEntity().FindComponent(SCR_CharacterDamageManagerComponent)).ForceUnconsciousness();
			SKMT_Log.Line(string.Format("BOUNDDOWN,%1,t=%2", m_sName, m_iWatchedS));
			m_Down = soldier;
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 途中の出来事のケースを終える。problem が空なら合格
	protected bool EndEvent(string problem)
	{
		m_Queue.Remove(Sample);
		if (!problem.IsEmpty())
		{
			Fail(problem);
			return false;
		}

		SKMT_Log.Line("PASS," + m_sName);
		Finish();
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool UsesBoundAction(AIAgent agent)
	{
		SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(agent);
		if (!soldier || !soldier.m_UtilityComponent)
			return false;

		array<ref AIActionBase> actions = {};
		soldier.m_UtilityComponent.GetActions(actions);
		foreach (AIActionBase action : actions)
		{
			if (SKM_MoveToSpotBehavior.Cast(action) || SKM_HoldSpotBehavior.Cast(action))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected int CountBoundActions()
	{
		int count;
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			if (UsesBoundAction(agent))
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	//! この Mod が足した、姿勢か速さの設定が、付いている兵士の数。本体は、この種類の設定を、自分では足さない
	protected int CountBoundSettings()
	{
		int count;
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			SCR_AICharacterSettingsComponent settings = SCR_AICharacterSettingsComponent.Cast(agent.FindComponent(SCR_AICharacterSettingsComponent));
			if (settings && (settings.GetCurrentSetting(SCR_AICharacterStanceSettingBase, SCR_EAIBehaviorCause.SAFE) || settings.GetCurrentSetting(SCR_AICharacterMovementSpeedSettingBase, SCR_EAIBehaviorCause.SAFE)))
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	//! 移っている兵士の、姿勢と速さの設定が、見える道なら立って全力、そうでなければしゃがんで走る、になっているか
	protected void SamplePace(notnull SCR_ChimeraAIAgent soldier)
	{
		SCR_AICharacterSettingsComponent settings = SCR_AICharacterSettingsComponent.Cast(soldier.FindComponent(SCR_AICharacterSettingsComponent));
		if (!settings)
			return;

		SCR_AICharacterStanceSettingBase stance = SCR_AICharacterStanceSettingBase.Cast(settings.GetCurrentSetting(SCR_AICharacterStanceSettingBase, SCR_EAIBehaviorCause.SAFE));
		SCR_AICharacterMovementSpeedSettingBase speed = SCR_AICharacterMovementSpeedSettingBase.Cast(settings.GetCurrentSetting(SCR_AICharacterMovementSpeedSettingBase, SCR_EAIBehaviorCause.SAFE));
		if (!stance || !speed)
			return;

		ECharacterStance wantedStance = ECharacterStance.CROUCH;
		EMovementType wantedSpeed = EMovementType.RUN;
		if (GetUtility(m_Group).SKM_GetBounds().SKMT_IsExposed())
		{
			wantedStance = ECharacterStance.STAND;
			wantedSpeed = EMovementType.SPRINT;
		}

		m_iPaced++;
		if (stance.GetStance(ECharacterStance.PRONE) != wantedStance || speed.GetSpeed(EMovementType.IDLE) != wantedSpeed)
			m_iWrongPace++;
	}

	//------------------------------------------------------------------------------------------------
	protected void SampleSoldier(int index, SCR_ChimeraAIAgent soldier)
	{
		if (!soldier || !soldier.m_UtilityComponent)
			return;

		ChimeraCharacter body = ChimeraCharacter.Cast(soldier.GetControlledEntity());
		if (!body)
			return;

		vector pos = body.GetOrigin();
		SKMT_HidingSpotSearch search = new SKMT_HidingSpotSearch(SKM_EHidePurpose.HIDE, SKMT_Threat.At(m_vDanger), pos, AIPathfindingComponent.Cast(body.FindComponent(AIPathfindingComponent)));
		bool nearSpot = search.IsHidden(pos);
		bool unseen = search.IsPointHidden(body.EyePosition());
		CharacterControllerComponent controller = body.GetCharacterController();
		m_iSamples++;
		if (nearSpot)
			m_iNearSpot++;

		if (unseen)
			m_iUnseen++;

		if (controller.GetStance() == ECharacterStance.STAND)
			m_iUpright++;

		if (controller.IsWeaponRaised())
			m_iRaised++;

		if (SKM_HoldSpotBehavior.Cast(soldier.m_UtilityComponent.GetCurrentAction()))
		{
			m_iHolding++;
			if (vector.Dot(body.GetTransformAxis(2), vector.Direction(pos, m_vDanger).Normalized()) > FACING_COS)
				m_iFacing++;
		}

		m_fSpeedSum += controller.GetVelocity().Length();
		if (SKM_MoveToSpotBehavior.Cast(soldier.m_UtilityComponent.GetCurrentAction()))
		{
			m_iMoving++;
			m_fMovingSpeedSum += controller.GetVelocity().Length();
			m_fTopSpeed = Math.Max(m_fTopSpeed, controller.GetVelocity().Length());
			SamplePace(soldier);
		}

		if (m_iWatchedS % LOG_EVERY == 0)
			SKMT_Log.Line(string.Format("BOUNDSOLDIER,on=%1,t=%2,i=%3,left=%4,near=%5,unseen=%6,stance=%7,action=%8", m_bModOn, m_iWatchedS, index, vector.DistanceXZ(pos, m_vTo), nearSpot, unseen, controller.GetStance(), soldier.m_UtilityComponent.GetCurrentAction()));
	}

	//------------------------------------------------------------------------------------------------
	protected void EndWalk(bool completed, float leftM, bool nextKept)
	{
		float samples = Math.Max(m_iSamples, 1);
		SKMT_Log.Line(string.Format("BOUNDSPEED,%1,dashes=%2,speed=%3,holding=%4,facing=%5,movingSpeed=%6,topSpeed=%7,paced=%8,wrongPace=%9", m_sName, m_iDashes, m_fSpeedSum / samples, m_iHolding, m_iFacing, m_fMovingSpeedSum / Math.Max(m_iMoving, 1), m_fTopSpeed, m_iPaced, m_iWrongPace));
		SKMT_Log.Line(string.Format("BOUNDRESULT,%1,on=%2,seconds=%3,near=%4,unseen=%5,upright=%6,raised=%7,completed=%8,left=%9", m_sName, m_bModOn, m_iWatchedS, m_iNearSpot / samples, m_iUnseen / samples, m_iUpright / samples, m_iRaised / samples, completed, leftM));
		if (!completed || !nextKept)
		{
			Fail(string.Format("completed=%1 nextKept=%2", completed, nextKept));
			return;
		}

		if (!m_bModOn)
		{
			m_fVanillaNearSpot = m_iNearSpot / samples;
			DeleteSoldiers(m_Group);
			m_Queue.CallLater(StartWalk, SPAWN_WAIT_MS, false, true);
			return;
		}

		// 途中の出来事の後始末を見ないまま着いたら、何も確かめていない
		if (m_sName == "BOUND_ENGAGED" || (m_sName == "BOUND_WARY" && !m_bEventChecked))
		{
			Fail("the walk ended before the event was checked");
			return;
		}

		if (m_iWrongPace > 0)
		{
			Fail("wrong stance or speed while moving");
			return;
		}

		if (!m_bSawNear)
		{
			Fail("stage was never CONTACT_NEAR");
			return;
		}

		if (m_sName == "BOUND_OPEN" && (m_iDashes == 0 || m_iPaced == 0 || m_iUpright / samples < DASH_UPRIGHT_MIN || m_fMovingSpeedSum / Math.Max(m_iMoving, 1) < DASH_SPEED_MIN))
		{
			Fail("did not run across");
			return;
		}

		if (m_sName == "BOUND_OPEN" && GetUtility(m_Group))
		{
			float waitedMs = GetUtility(m_Group).SKM_GetBounds().m_fSKMT_DashWaitMs;
			SKMT_Log.Line(string.Format("BOUNDDASHWAIT,ms=%1", waitedMs));
			if (waitedMs > DASH_WAIT_MAX_MS)
			{
				Fail("waited in the open");
				return;
			}
		}

		if (m_iEventS < 0 && m_sName != "BOUND_FORCED")
		{
			Fail("no bounds");
			return;
		}

		if (m_sName == "BOUND_AHEAD" && m_iNearSpot / samples < m_fVanillaNearSpot + NEAR_GAIN_MIN)
		{
			Fail("not hidden enough compared to vanilla");
			return;
		}

		if (m_sName == "BOUND_AHEAD" && (m_iRaised / samples < RAISED_MIN || m_iUpright / samples > UPRIGHT_MAX || m_iFacing < m_iHolding * FACING_MIN || m_iHolding == 0 || m_iPaced == 0))
		{
			Fail("wrong stance, weapon or facing");
			return;
		}

		SKMT_Log.Line("PASS," + m_sName);
		Finish();
	}

	//------------------------------------------------------------------------------------------------
	override void Cleanup()
	{
		SKM_Settings.Get().m_bMovement = m_bSavedMovement;
		super.Cleanup();
	}
}
