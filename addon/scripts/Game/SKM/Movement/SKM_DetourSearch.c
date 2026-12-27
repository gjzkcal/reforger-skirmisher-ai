//! 止まった兵士の周りに点を置き、歩ける場所のデータ (navmesh) の上で見通せる点をつないで、目的地への回り道を作る。
//! 本体に道筋を頼まず、見通しだけで探すのは、止まった兵士では、本体が道筋を作れなくなっているため (SKM_SquadDetour)。
//! 見通しの判定 (RayTrace) は、その兵士でも正しく返る (1.9.0.42、2026-12-27、専用サーバー)
class SKM_DetourSearch
{
	protected static const int DIRECTIONS = 16;
	// 見通しを調べ続けて、1フレームを長くしない
	protected static const int MAX_RAYS = 2000;
	// 曲がり角ごとに、速さが落ち、着いたかの判定も挟まる。長さがほとんど同じなら、曲がり角の少ないほうにする
	protected static const float CORNER_COST_M = 1;
	// 目的地まで届かないときは、少なくともこれだけ目的地に近づける点まで行かせる。
	// 塀に沿って少し動くだけの点は、突き当たっている側に残る
	protected static const float MIN_PROGRESS_M = 5;
	protected static const vector SNAP_M = "1 3 1";
	// 突き当たっている物は、すぐ先にある。目的地まで見ると、遠くの読み込まれていない区画のせいで、空いていても「通れない」になる
	protected static const float AHEAD_M = 10;

	protected AIPathfindingComponent m_Pathfinding;
	protected NavmeshWorldComponent m_Navmesh;
	protected int m_iRays;
	// 0 番は兵士の位置。目的地は、最後の番号
	protected ref array<vector> m_aPoints = {};
	protected ref array<float> m_aCosts = {};
	protected ref array<int> m_aPrevious = {};
	protected ref array<bool> m_aDone = {};

	//------------------------------------------------------------------------------------------------
	void SKM_DetourSearch(notnull AIPathfindingComponent pathfinding)
	{
		m_Pathfinding = pathfinding;
		m_Navmesh = pathfinding.GetNavmeshComponent();
	}

	//------------------------------------------------------------------------------------------------
	int GetRays()
	{
		return m_iRays;
	}

	//------------------------------------------------------------------------------------------------
	bool IsWayClear(vector from, vector to)
	{
		m_iRays++;
		vector hit;
		return m_Pathfinding.RayTrace(from, to, hit);
	}

	//------------------------------------------------------------------------------------------------
	//! 目的地のほうへ、少なくともすぐ先まで、まっすぐ行けるか
	bool IsAheadClear(vector from, vector destination)
	{
		float left = vector.Distance(from, destination);
		vector ahead = destination;
		if (left > AHEAD_M)
			ahead = OnFloor(from + (destination - from) * (AHEAD_M / left), IsOnGround(from));

		vector point;
		return Snap(ahead, point) && IsWayClear(from, point);
	}

	//------------------------------------------------------------------------------------------------
	//! \param[out] corners 順に通る点。最後の点からは、目的地へまっすぐ行けるか、少なくとも、今いる所より目的地に近い
	bool Find(vector from, vector destination, notnull array<vector> corners)
	{
		corners.Clear();
		AddPoint(from);
		m_aCosts[0] = 0;
		AddRings(from);
		vector goal = destination;
		Snap(destination, goal);
		AddPoint(goal);

		int goalIndex = m_aPoints.Count() - 1;
		int last = Search(goalIndex);
		if (last == goalIndex)
			last = m_aPrevious[goalIndex];
		else if (vector.DistanceXZ(m_aPoints[last], goal) > vector.DistanceXZ(from, goal) - MIN_PROGRESS_M)
			return false;

		while (last > 0)
		{
			corners.InsertAt(m_aPoints[last], 0);
			last = m_aPrevious[last];
		}

		return !corners.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	//! 目的地までの、いちばん短いつなぎ方を探す (A*)
	//! \return 目的地の番号。届かなければ、届いた点のうち、目的地にいちばん近いもの
	protected int Search(int goalIndex)
	{
		vector goal = m_aPoints[goalIndex];
		while (m_iRays < MAX_RAYS)
		{
			int current = NextPoint(goal);
			if (current < 0 || current == goalIndex)
				break;

			m_aDone[current] = true;
			for (int i = m_aPoints.Count() - 1; i > 0; i--)
			{
				float cost = m_aCosts[current] + vector.Distance(m_aPoints[current], m_aPoints[i]) + CORNER_COST_M;
				if (m_aDone[i] || cost >= m_aCosts[i] || !IsWayClear(m_aPoints[current], m_aPoints[i]))
					continue;

				m_aCosts[i] = cost;
				m_aPrevious[i] = current;
			}
		}

		if (m_aPrevious[goalIndex] >= 0)
			return goalIndex;

		return ClosestReached(goal);
	}

	//------------------------------------------------------------------------------------------------
	// 本数の上限で止まったときは、届いていても、その先を調べていない点が残る。それも候補にする
	protected int ClosestReached(vector goal)
	{
		int closest = 0;
		float closestM = float.MAX;
		foreach (int i, vector point : m_aPoints)
		{
			float left = vector.DistanceXZ(point, goal);
			if (m_aCosts[i] == float.MAX || left >= closestM)
				continue;

			closest = i;
			closestM = left;
		}

		return closest;
	}

	//------------------------------------------------------------------------------------------------
	protected int NextPoint(vector goal)
	{
		int next = -1;
		float least = float.MAX;
		foreach (int i, vector point : m_aPoints)
		{
			if (m_aDone[i] || m_aCosts[i] == float.MAX)
				continue;

			float total = m_aCosts[i] + vector.Distance(point, goal);
			if (total >= least)
				continue;

			least = total;
			next = i;
		}

		return next;
	}

	//------------------------------------------------------------------------------------------------
	protected void AddRings(vector from)
	{
		bool onGround = IsOnGround(from);
		array<float> rings = {4, 8, 14, 22, 32};
		foreach (float ring : rings)
		{
			for (int i = 0; i < DIRECTIONS; i++)
			{
				float angle = Math.PI2 * i / DIRECTIONS;
				vector pos = from + Vector(Math.Sin(angle) * ring, 0, Math.Cos(angle) * ring);
				vector point;
				if (Snap(OnFloor(pos, onGround), point))
					AddPoint(point);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsOnGround(vector pos)
	{
		return Math.AbsFloat(GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]) - pos[1]) < 1;
	}

	//------------------------------------------------------------------------------------------------
	// 地面に立っているときだけ、地形の高さに合わせる。橋や建物の床の上で、下の地面を探さない
	protected vector OnFloor(vector pos, bool onGround)
	{
		if (onGround)
			pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);

		return pos;
	}

	//------------------------------------------------------------------------------------------------
	protected void AddPoint(vector point)
	{
		m_aPoints.Insert(point);
		m_aCosts.Insert(float.MAX);
		m_aPrevious.Insert(-1);
		m_aDone.Insert(false);
	}

	//------------------------------------------------------------------------------------------------
	protected bool Snap(vector pos, out vector snapped)
	{
		// 読み込まれていない区画では、見通しがいつも「通れない」になる。次に探すときのために、読み込みを頼む
		if (m_Navmesh && !m_Navmesh.IsTileLoaded(pos))
		{
			if (!m_Navmesh.IsTileRequested(pos))
				m_Navmesh.LoadTileIn(pos);

			return false;
		}

		return m_Pathfinding.GetClosestPositionOnNavmesh(pos, SNAP_M, snapped);
	}
}
