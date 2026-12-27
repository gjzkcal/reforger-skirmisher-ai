//! 高い木の塀の手前に分隊を出し、塀の向こうを目的地にするケースの土台
class SKMT_DetourSiteCase : SKMT_Case
{
	// 既定の場所の北東にある塀の、手前と向こう側。既定の場所からの差で持つ
	protected static const vector BEFORE_FENCE = "-6 0 18";
	protected static const vector BEYOND_FENCE = "45 0 37";
	protected static const int LOAD_LIMIT_S = 40;
	protected static const float LOAD_STEP_M = 10;
	// 曲がり角を探す範囲 (兵士から 32 m) を含むように、兵士と目的地の外側まで読み込ませる
	protected static const float LOAD_AROUND_M = 35;

	protected SCR_ChimeraAIAgent m_Soldier;
	protected AIPathfindingComponent m_Pathfinding;
	protected vector m_vGoal;
	protected int m_iWaitedS;

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		vector site = GetSite();
		m_vGoal = OnGround(site + BEYOND_FENCE);
		m_Group = SCR_AIGroup.Cast(SpawnAt(GROUP_US, OnGround(site + BEFORE_FENCE)));
		if (!m_Group)
		{
			Fail("no group");
			return;
		}

		m_Queue.CallLater(Prepare, 8000);
	}

	//------------------------------------------------------------------------------------------------
	protected vector OnGround(vector pos)
	{
		pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
		return pos;
	}

	//------------------------------------------------------------------------------------------------
	protected void Prepare()
	{
		KeepAwake(m_Group);
		m_Soldier = LastSoldier(m_Group);
		if (m_Soldier && m_Soldier.GetControlledEntity())
			m_Pathfinding = AIPathfindingComponent.Cast(m_Soldier.GetControlledEntity().FindComponent(AIPathfindingComponent));

		if (!m_Pathfinding || !m_Pathfinding.GetNavmeshComponent())
		{
			Fail("no soldier, or no navmesh");
			return;
		}

		WaitForGoal();
	}

	//------------------------------------------------------------------------------------------------
	// 離れた区画は、兵士が近づくまで読み込まれない。読み込まれていない所への見通しは、いつも「通れない」になる
	protected void WaitForGoal()
	{
		if (LoadAround())
		{
			if (!m_Pathfinding.GetClosestPositionOnNavmesh(m_vGoal, "2 3 2", m_vGoal))
				Fail("the goal is not on the navmesh");
			else if (IsClear(SoldierPos(), m_vGoal))
				Fail("nothing stands between the soldier and the goal, so the case cannot test a detour");
			else
				Start();

			return;
		}

		m_iWaitedS++;
		if (m_iWaitedS > LOAD_LIMIT_S)
		{
			Fail("the navmesh around the fence was not loaded");
			return;
		}

		m_Queue.CallLater(WaitForGoal, 1000);
	}

	//------------------------------------------------------------------------------------------------
	//! \return すべて読み込まれているか
	protected bool LoadAround()
	{
		NavmeshWorldComponent navmesh = m_Pathfinding.GetNavmeshComponent();
		vector from = SoldierPos();
		bool loaded = true;
		for (float x = from[0] - LOAD_AROUND_M; x <= m_vGoal[0] + LOAD_STEP_M; x += LOAD_STEP_M)
		{
			for (float z = from[2] - LOAD_AROUND_M; z <= from[2] + LOAD_AROUND_M; z += LOAD_STEP_M)
			{
				vector pos = OnGround(Vector(x, 0, z));
				if (navmesh.IsTileLoaded(pos))
					continue;

				// 読み込めない区画では偽が返る。待っても変わらない
				if (navmesh.IsTileRequested(pos) || navmesh.LoadTileIn(pos))
					loaded = false;
			}
		}

		return loaded;
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士がいなければ、ケースを失敗で終えて、false を返す
	protected bool IsSoldierHere()
	{
		if (m_Soldier && m_Soldier.GetControlledEntity())
			return true;

		Fail("the soldier is gone");
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected vector SoldierPos()
	{
		return m_Soldier.GetControlledEntity().GetOrigin();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsClear(vector from, vector to)
	{
		vector hit;
		return m_Pathfinding.RayTrace(from, to, hit);
	}

	//------------------------------------------------------------------------------------------------
	//! 塀と兵士の用意ができた後の、ケースの中身
	protected void Start()
	{
		Fail("no case body");
	}
}
