//! 分隊が、実際に歩くか。プレイヤーもカメラもない専用サーバーでは、AI が休止して動かない恐れがある
class SKMT_MoveCase : SKMT_Case
{
	static const int MOVE_WAIT_MS = 25000;

	protected vector m_vMoveStart;

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		m_Group = SCR_AIGroup.Cast(SpawnAt(GROUP_US, GetSite()));
		if (!m_Group)
		{
			Fail("no group");
			return;
		}

		m_Queue.CallLater(StartMove, 6000);
	}

	//------------------------------------------------------------------------------------------------
	protected void StartMove()
	{
		IEntity leader;
		if (m_Group)
			leader = m_Group.GetLeaderEntity();

		if (!leader)
		{
			Fail("no leader");
			return;
		}

		// 休止していないかを見るために、手を加える前の LOD を出しておく
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		string lods;
		foreach (AIAgent agent : agents)
		{
			lods += agent.GetLOD().ToString() + " ";
			agent.PreventMaxLOD();
			agent.SetPermanentLOD(0);
		}

		m_vMoveStart = leader.GetOrigin();
		vector target;
		AIWaypoint wp;
		if (FindLandPoint(m_vMoveStart, MOVE_DISTANCE_M, target))
			wp = AIWaypoint.Cast(SpawnAt(WP_MOVE, target));

		if (!wp)
		{
			Fail("no waypoint");
			return;
		}

		wp.SetCompletionRadius(5);
		m_Group.AddWaypoint(wp);
		SKMT_Log.Line(string.Format("MOVESTART,agents=%1,lodBefore=%2,from=%3,to=%4", agents.Count(), lods, m_vMoveStart, target));
		m_Queue.CallLater(CheckMove, MOVE_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckMove()
	{
		IEntity leader;
		if (m_Group)
			leader = m_Group.GetLeaderEntity();

		if (!leader)
		{
			Fail("leader gone");
			return;
		}

		float moved = vector.DistanceXZ(m_vMoveStart, leader.GetOrigin());
		SKMT_Log.Line(string.Format("MOVE,moved=%1,seconds=%2", moved, MOVE_WAIT_MS / 1000));
		if (moved < MOVE_MIN_M)
			Fail("the squad did not move");
		else
			Finish();
	}
}
