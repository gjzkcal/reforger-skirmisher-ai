//! 止まった兵士のうち、だれに回り道を渡すか。次の4人を、同時に、元の位置に戻し続けて止める。
//! 塀のすぐ向こうが目的地の兵士には渡す。すぐ先が空いていて、目的地が遠い兵士には渡さず、探すのも繰り返さない。
//! プレイヤーと答えた兵士と、車両の中にいることにした兵士は、止まったと見ない。その扱いをやめると、止まったと見る
class SKMT_DetourWhoCase : SKMT_DetourSiteCase
{
	protected static const int STEP_MS = 100;
	protected static const int EXCLUDED_MS = 10000;
	// 2回目に探すまでの10秒を含める
	protected static const int WATCH_MS = 22000;
	protected static const int SEARCHES_MAX = 3;
	protected static const float CLEAR_M = 12;
	// 目的地の区画が読み込まれていないほど遠くする。目的地まで見通そうとすると、いつも「通れない」になる
	protected static const float FAR_M = 400;
	// 塀の際。既定の場所からの差で持つ
	protected static const vector AT_FENCE = "3 0 17";
	protected static const float SCAN_M = 4;
	protected static const float SCAN_STEP_M = 0.5;
	// 着いたとみなす半径 (0.4 m) の外で、塀をはさんで立てる近さ
	protected static const float ACROSS_M = 1.8;
	protected static const float ACROSS_MIN_M = 1;
	protected static const float ACROSS_RADIUS_M = 0.4;

	protected ref array<SCR_ChimeraAIAgent> m_aSoldiers = {};
	protected ref array<vector> m_aPins = {};
	protected ref array<ref SCR_AIMoveIndividuallyBehavior> m_aMoves = {};
	protected ref array<int> m_aBlocked = {0, 0, 0, 0};
	protected ref array<bool> m_aDetoured = {false, false, false, false};
	protected int m_iElapsedMs;
	protected bool m_bExcluding = true;
	protected bool m_bExcludedOk = true;

	protected static const int FAR = 0;
	protected static const int ACROSS = 1;
	protected static const int PLAYER = 2;
	protected static const int RIDER = 3;

	//------------------------------------------------------------------------------------------------
	override protected void Start()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		if (agents.Count() < 4)
		{
			Fail("too few soldiers");
			return;
		}

		foreach (int i, AIAgent agent : agents)
		{
			if (i > 3)
				break;

			m_aSoldiers.Insert(SCR_ChimeraAIAgent.Cast(agent));
			m_aPins.Insert(agent.GetControlledEntity().GetOrigin());
		}

		vector farGoal, near, across;
		if (!FindFarGoal(m_aPins[FAR], farGoal) || !FindAcross(near, across))
		{
			Fail("no clear way to a far goal, or no place with the fence right in between");
			return;
		}

		m_aPins[ACROSS] = near;
		if (IsClear(m_aPins[PLAYER], m_vGoal) || IsClear(m_aPins[RIDER], m_vGoal))
		{
			Fail("nothing stands between a soldier and the goal");
			return;
		}

		GiveMove(FAR, farGoal, 1);
		GiveMove(ACROSS, across, ACROSS_RADIUS_M);
		GiveMove(PLAYER, m_vGoal, 1);
		GiveMove(RIDER, m_vGoal, 1);
		m_Queue.CallLater(Watch, STEP_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	protected bool FindFarGoal(vector from, out vector goal)
	{
		for (int i = 0; i < 16; i++)
		{
			vector dir = Vector(Math.Sin(i * Math.PI2 / 16), 0, Math.Cos(i * Math.PI2 / 16));
			vector clear;
			if (!m_Pathfinding.GetClosestPositionOnNavmesh(OnGround(from + dir * CLEAR_M), "1 3 1", clear) || !IsClear(from, clear))
				continue;

			goal = OnGround(from + dir * FAR_M);
			if (goal[1] > 1 && !m_Pathfinding.GetNavmeshComponent().IsTileLoaded(goal))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 塀をはさんで、すぐ近くで向かい合う2点を探す
	protected bool FindAcross(out vector near, out vector beyond)
	{
		vector center = GetSite() + AT_FENCE;
		for (float x = -SCAN_M; x <= SCAN_M; x += SCAN_STEP_M)
		{
			for (float z = -SCAN_M; z <= SCAN_M; z += SCAN_STEP_M)
			{
				if (!m_Pathfinding.GetClosestPositionOnNavmesh(OnGround(center + Vector(x, 0, z)), "0.3 2 0.3", near))
					continue;

				for (int i = 0; i < 8; i++)
				{
					vector dir = Vector(Math.Sin(i * Math.PI2 / 8), 0, Math.Cos(i * Math.PI2 / 8));
					if (!m_Pathfinding.GetClosestPositionOnNavmesh(OnGround(near + dir * ACROSS_M), "0.2 2 0.2", beyond))
						continue;

					float apart = vector.DistanceXZ(near, beyond);
					if (apart < ACROSS_MIN_M || apart > ACROSS_M || IsClear(near, beyond))
						continue;

					array<vector> corners = {};
					SKM_DetourSearch search = new SKM_DetourSearch(m_Pathfinding);
					if (search.Find(near, beyond, corners))
						return true;
				}
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void GiveMove(int who, vector goal, float radius)
	{
		SKM_MoveToSpotBehavior move = new SKM_MoveToSpotBehavior(m_aSoldiers[who].m_UtilityComponent, null, goal, SCR_AIActionBase.PRIORITY_BEHAVIOR_MOVE_INDIVIDUALLY, SCR_AIActionBase.PRIORITY_LEVEL_NORMAL, null, radius);
		move.SetPace(ECharacterStance.CROUCH, EMovementType.IDLE);
		m_aMoves.Insert(move);
		m_aSoldiers[who].m_UtilityComponent.AddAction(move);
	}

	//------------------------------------------------------------------------------------------------
	override bool ActsAsPlayer(notnull IEntity entity)
	{
		return m_bExcluding && m_aSoldiers.Count() > PLAYER && m_aSoldiers[PLAYER] && entity == m_aSoldiers[PLAYER].GetControlledEntity();
	}

	//------------------------------------------------------------------------------------------------
	override void OnSoldierBlocked(notnull SCR_ChimeraAIAgent soldier)
	{
		int who = m_aSoldiers.Find(soldier);
		if (who >= 0)
			m_aBlocked[who] = m_aBlocked[who] + 1;
	}

	//------------------------------------------------------------------------------------------------
	override void OnSoldierDetoured(notnull SCR_ChimeraAIAgent soldier)
	{
		int who = m_aSoldiers.Find(soldier);
		if (who >= 0)
			m_aDetoured[who] = true;
	}

	//------------------------------------------------------------------------------------------------
	protected void Watch()
	{
		foreach (int i, SCR_ChimeraAIAgent soldier : m_aSoldiers)
		{
			if (!soldier || !soldier.GetControlledEntity())
			{
				Fail("a soldier is gone");
				return;
			}

			soldier.GetControlledEntity().SetOrigin(m_aPins[i]);
		}

		m_iElapsedMs += STEP_MS;
		if (m_iElapsedMs <= EXCLUDED_MS)
		{
			// 本体が印を付け直しても、効いているようにする
			m_aSoldiers[RIDER].m_InfoComponent.AddUnitState(EUnitState.IN_VEHICLE);
			// ほかの行動をしていれば、止まったと見ないのは当たり前で、除いたためとは言えない
			if (m_iElapsedMs == EXCLUDED_MS)
			{
				m_bExcludedOk = IsMoving(PLAYER) && IsMoving(RIDER) && m_aBlocked[PLAYER] == 0 && m_aBlocked[RIDER] == 0;
				SKMT_Log.Line(string.Format("DETOUREXCLUDED,ok=%1,player=%2,rider=%3,playerAction=%4,riderAction=%5", m_bExcludedOk, m_aBlocked[PLAYER], m_aBlocked[RIDER], m_aSoldiers[PLAYER].m_UtilityComponent.GetCurrentAction(), m_aSoldiers[RIDER].m_UtilityComponent.GetCurrentAction()));
				m_bExcluding = false;
				m_aSoldiers[RIDER].m_InfoComponent.RemoveUnitState(EUnitState.IN_VEHICLE);
			}
		}

		if (m_iElapsedMs >= WATCH_MS)
			Judge();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsMoving(int who)
	{
		return m_aSoldiers[who].m_UtilityComponent.GetCurrentAction() == m_aMoves[who];
	}

	//------------------------------------------------------------------------------------------------
	protected void Judge()
	{
		m_Queue.Remove(Watch);
		bool on = SKM_Settings.Get().m_bMovement;
		SKMT_Log.Line(string.Format("DETOURWHO,movementOn=%1,far=%2/%3,across=%4/%5,player=%6,rider=%7,apart=%8", on, m_aBlocked[FAR], m_aDetoured[FAR], m_aBlocked[ACROSS], m_aDetoured[ACROSS], m_aBlocked[PLAYER], m_aBlocked[RIDER], vector.DistanceXZ(m_aPins[ACROSS], m_aMoves[ACROSS].m_vPosition.m_Value)));
		if (!on)
		{
			if (m_aBlocked[FAR] + m_aBlocked[ACROSS] + m_aBlocked[PLAYER] + m_aBlocked[RIDER] > 0)
				Fail("a soldier was watched although the movement feature is disabled");
			else
				Finish();

			return;
		}

		if (m_aBlocked[FAR] < 1 || m_aBlocked[FAR] > SEARCHES_MAX || m_aDetoured[FAR])
			Fail("a soldier with a clear way ahead was sent around, was not looked at, or was looked at again and again");
		else if (!m_aDetoured[ACROSS])
			Fail("a soldier with the fence between him and a goal right beyond it was taken for arrived");
		else if (!m_bExcludedOk)
			Fail("a player, or a soldier in a vehicle, was taken for a blocked one, or was not moving");
		else if (m_aBlocked[PLAYER] < 1 || m_aBlocked[RIDER] < 1)
			Fail("the soldiers were not taken for blocked ones after the exclusion ended, so the case did not test it");
		else
			Finish();
	}
}
