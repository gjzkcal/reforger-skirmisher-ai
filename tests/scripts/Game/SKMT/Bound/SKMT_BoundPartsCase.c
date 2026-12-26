//! 点を指定して作る道筋。本体の側では、兵士の道筋からしか作れない
class SKMT_BoundRoute : SKM_BoundRoute
{
	//------------------------------------------------------------------------------------------------
	void SKMT_BoundRoute(notnull array<vector> points)
	{
		m_aPoints.Copy(points);
	}
}

//! 区切った移動の、部品ごとの決まりを確かめる。ほかの BOUND_ のケースでは、道や敵の並びによって、たまたま通ることがあるもの
class SKMT_BoundPartsCase : SKMT_HideSiteCase
{
	protected static const ResourceName FENCE = "{5EE5B7AA967CD253}Prefabs/Structures/Walls/Wooden/WoodenRural_01/WoodenRural_01_8m.et";
	protected static const float FENCE_LENGTH_M = 8;
	protected static const int FENCES_EACH_SIDE = 4;
	// 林の中の、検索の中心から塀までの距離
	protected static const float FENCE_AHEAD_M = 5;

	protected vector m_vForest;
	protected vector m_vTown;
	protected vector m_vOpen;
	protected int m_iBeyond;

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		SearchAtOnce();
		if (!CheckRoute() || !CheckNeeded() || !CheckDanger())
			return;

		if (!FindSite("FOREST", m_vForest) || !FindSite("TOWN", m_vTown) || !FindOpenField())
		{
			Fail("no site");
			return;
		}

		m_Group = SpawnHoldingFire(GROUP_US, m_vForest);
		if (!GetUtility(m_Group))
		{
			Fail("no group");
			return;
		}

		m_Queue.CallLater(Load, 12000);
	}

	//------------------------------------------------------------------------------------------------
	protected bool Expect(bool ok, string problem)
	{
		if (!ok)
			Fail(problem);

		return ok;
	}

	//------------------------------------------------------------------------------------------------
	//! 折り返して、すぐ横を戻ってくる道筋で、先の区間に飛ばないか
	protected bool CheckRoute()
	{
		array<vector> points = {Vector(0, 0, 0), Vector(100, 0, 0), Vector(100, 0, 10), Vector(0, 0, 10)};
		SKMT_BoundRoute route = new SKMT_BoundRoute(points);
		if (!Expect(route.GetLengthM() == 210, "wrong route length"))
			return false;

		vector pos = "50 0 6";
		float windowed = route.FindAlong(pos, 20, 80);
		float whole = route.FindAlong(pos);
		float tie = route.FindAlong("50 0 5");
		float before = route.FindAlong(pos, 70, 80);
		vector back, start, end;
		vector backPos = route.PointAt(160, back);
		vector startPos = route.PointAt(-5, start);
		vector endPos = route.PointAt(999, end);
		SKMT_Log.Line(string.Format("BOUNDALONG,windowed=%1,whole=%2,tie=%3,before=%4,back=%5,end=%6", windowed, whole, tie, before, backPos, endPos));
		if (!Expect(IsNear(windowed, 50) && IsNear(whole, 160) && IsNear(tie, 50) && IsNear(before, 70), "wrong place along the route"))
			return false;

		return Expect(vector.Distance(backPos, "50 0 10") < 0.1 && back[0] < -0.99 && vector.Distance(startPos, "0 0 0") < 0.1 && start[0] > 0.99 && vector.Distance(endPos, "0 0 10") < 0.1 && end[0] < -0.99, "wrong point on the route");
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsNear(float value, float expected)
	{
		return Math.AbsFloat(value - expected) < 0.1;
	}

	//------------------------------------------------------------------------------------------------
	//! 検索の返す数の上限より多くを求めると、大きな分隊は、どこにも寄れない
	protected bool CheckNeeded()
	{
		return Expect(SKM_SquadBounds.SpotsNeeded(4) == 2 && SKM_SquadBounds.SpotsNeeded(5) == 3 && SKM_SquadBounds.SpotsNeeded(26) == SKM_SquadHidingSpots.MAX_SPOTS, "wrong number of spots");
	}

	//------------------------------------------------------------------------------------------------
	//! 自分で聞いた銃声を、味方の戦闘より優先し、味方の戦闘どうしでは、新しいものを使うか
	protected bool CheckDanger()
	{
		SKM_SquadState state = new SKM_SquadState();
		if (!Expect(!IsDangerAt(state, "1 0 1"), "danger is known from the start"))
			return false;

		state.SetFriendlyFightPos("1 0 1");
		state.SetFriendlyFightPos("2 0 2");
		if (!Expect(IsDangerAt(state, "2 0 2"), "an old fight of friends was kept"))
			return false;

		vector firePos;
		if (!Expect(!state.GetEnemyFirePos(firePos, 1000), "a fight of friends counts as enemy fire"))
			return false;

		state.SetDangerPos("3 0 3");
		state.SetFriendlyFightPos("4 0 4");
		if (!Expect(state.GetEnemyFirePos(firePos, 1000) && firePos == "3 0 3", "fresh enemy fire is not known"))
			return false;

		// 今と同じ時刻に聞いたものも、負の上限なら、古いものになる
		if (!Expect(!state.GetEnemyFirePos(firePos, -1), "old enemy fire counts as fresh"))
			return false;

		return Expect(IsDangerAt(state, "3 0 3"), "a fight of friends replaced a gunshot");
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsDangerAt(notnull SKM_SquadState state, vector expected)
	{
		vector pos;
		return state.GetDangerPos(pos) && pos == expected;
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity GetBody()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		if (agents.IsEmpty())
			return null;

		return agents[0].GetControlledEntity();
	}

	//------------------------------------------------------------------------------------------------
	protected SKMT_HidingSpotSearch NewSearch(vector center)
	{
		return new SKMT_HidingSpotSearch(SKM_EHidePurpose.HIDE, SKMT_Threat.At(center + "0 0 -60"), center, AIPathfindingComponent.Cast(GetBody().FindComponent(AIPathfindingComponent)));
	}

	//------------------------------------------------------------------------------------------------
	protected void Load()
	{
		KeepAwake(m_Group);
		if (!Expect(GetBody() != null, "no soldiers") || !CheckThreat() || !CheckGunshot() || !CheckLate())
			return;

		LoadNavmesh(m_vForest, GetBody());
		m_Queue.CallLater(CheckBarriers, LOAD_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected bool CheckLate()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		if (!Expect(agents.Count() >= 2, "not enough soldiers"))
			return false;

		SKM_SquadBounds bounds = new SKM_SquadBounds();
		string problem = bounds.SKMT_CheckLate(GetUtility(m_Group), SCR_ChimeraAIAgent.Cast(agents[0]), SCR_ChimeraAIAgent.Cast(agents[1]));
		return Expect(problem.IsEmpty(), problem);
	}

	//------------------------------------------------------------------------------------------------
	//! 動き出す前に取りやめたとき、割り当てた場所を、手放すか
	protected bool CheckRelease()
	{
		vector pos;
		if (!Expect(TakeSpot(pos), "no spot to take") || !Expect(!SKM_HidingSpot.IsFree(pos), "a taken spot is free"))
			return false;

		SKM_SquadBounds bounds = new SKM_SquadBounds();
		bounds.SKMT_StopWhileTaking(GetUtility(m_Group));
		return Expect(SKM_HidingSpot.IsFree(pos), "a spot was kept after the bound was called off");
	}

	//------------------------------------------------------------------------------------------------
	// 場所を、呼び出し元の変数に残すと、手放した後も、空かなくなる
	protected bool TakeSpot(out vector pos)
	{
		SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(m_Group.GetLeaderAgent());
		if (!soldier)
			return false;

		SKM_HidingSpot spot = GetUtility(m_Group).SKM_GetHidingSpots().Take(soldier, SKM_EHidePurpose.HIDE, SKMT_Threat.At(m_vForest + "0 0 -60"), m_vForest);
		if (!spot)
			return false;

		pos = spot.m_vPos;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 方向だけの敵を、次に寄る所より先に置くか。寄る所が、覚えた位置を通り過ぎていても、目的地そのものでも
	protected bool CheckThreat()
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		vector squad = m_vForest;
		vector near = squad + "0 0 35";
		vector far = squad + "0 0 60";
		if (!IsBeyond(squad, far, far) || !IsBeyond(squad, near, far))
			return Expect(false, "the assumed enemy is not ahead without a danger");

		utility.SKM_GetState().SetDangerPos(squad + "0 0 50");
		if (!Expect(IsBeyond(squad, near, far) && IsBeyond(squad, far, far), "the assumed enemy is not ahead of the next center"))
			return false;

		// 敵が、寄る所の真横にいるとき、分隊の位置から向きを取ると、斜め前になる
		utility.SKM_GetState().SetDangerPos(far + "20 0 0");
		SKM_SquadBounds bounds = new SKM_SquadBounds();
		SKM_Threat threat = bounds.SKMT_FindThreat(utility, squad, far, far + "0 0 60");
		return Expect(threat && threat.GetPos()[0] - far[0] > 25 && Math.AbsFloat(threat.GetPos()[2] - far[2]) < 5, "the direction to the enemy is not taken from the next center");
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsBeyond(vector squad, vector center, vector destination)
	{
		SKM_SquadBounds bounds = new SKM_SquadBounds();
		SKM_Threat threat = bounds.SKMT_FindThreat(GetUtility(m_Group), squad, center, destination);
		if (!threat)
			return false;

		return threat.GetPos()[2] - center[2] > 25;
	}

	//------------------------------------------------------------------------------------------------
	//! 至近弾の銃声でも、撃った所を覚えるか
	protected bool CheckGunshot()
	{
		vector shot = m_vForest + "70 0 0";
		SKM_AlertEvents.OnGunshot(GetUtility(m_Group), shot, true);
		return Expect(IsDangerAt(GetUtility(m_Group).SKM_GetState(), shot), "a gunshot close by did not tell where the enemy is");
	}

	//------------------------------------------------------------------------------------------------
	//! 木も茂みも建物もない場所
	protected bool FindOpenField()
	{
		vector mins, maxs;
		GetGame().GetWorldEntity().GetWorldBounds(mins, maxs);
		for (int x = 1; x < SITE_GRID; x++)
		{
			for (int z = 1; z < SITE_GRID; z++)
			{
				m_vOpen = OnGround(Vector(maxs[0] * x / SITE_GRID, 0, maxs[2] * z / SITE_GRID));
				Score("TOWN", m_vOpen);
				if (m_vOpen[1] >= 3 && m_iTrees + m_iBushes + m_iBuildings == 0)
					return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! pos を通る、東西の塀
	protected bool SpawnFence(vector pos)
	{
		for (int i = -FENCES_EACH_SIDE; i <= FENCES_EACH_SIDE; i++)
		{
			// 塀は傾けずに置く。斜面では、高いほうの端に合わせる。地面より下の部分が 1.4 m あるので、低いほうにも、すき間はできない
			vector start = OnGround(pos + Vector(i * FENCE_LENGTH_M, 0, 0));
			vector end = OnGround(start + Vector(FENCE_LENGTH_M, 0, 0));
			start[1] = Math.Max(start[1], end[1]);
			if (!SpawnAt(FENCE, start))
				return Expect(false, "no fence");
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 塀の向こうになる所 (林の中心から、塀より先) に見つかった、隠れる場所の数
	protected int CountBeyond()
	{
		array<ref SKM_HidingSpot> spots = {};
		NewSearch(m_vForest).SKMT_Run(200, spots);
		int beyond;
		foreach (SKM_HidingSpot spot : spots)
		{
			if (spot.m_vPos[2] > m_vForest[2] + FENCE_AHEAD_M + 0.3)
			{
				beyond++;
				SKMT_Log.Line(string.Format("BOUNDSPOT,fromCenter=%1,kind=%2", spot.m_vPos - m_vForest, spot.m_eKind));
			}
		}

		SKMT_Log.Line(string.Format("BOUNDFENCE,spots=%1,beyond=%2", spots.Count(), beyond));
		return beyond;
	}

	//------------------------------------------------------------------------------------------------
	protected bool TouchBuilding(IEntity entity)
	{
		vector mins, maxs;
		entity.GetBounds(mins, maxs);
		vector center = entity.CoordToParent((mins + maxs) * 0.5);
		if (!BaseBuilding.Cast(entity) || maxs[1] - mins[1] < 3 || maxs[0] - mins[0] < 6 || maxs[2] - mins[2] < 6)
			return true;

		// 建物の両側。塀などが混ざっていない建物が、1つでもあればよい
		float reachM = Math.Max(maxs[0] - mins[0], maxs[2] - mins[2]) * 0.5 + 3;
		vector from = OnGround(center - Vector(reachM, 0, 0));
		vector to = OnGround(center + Vector(reachM, 0, 0));
		if (NewSearch(m_vTown).IsSameSide(from, to))
			m_iBeyond++;

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 塀と水は、隔てているとみなし、開けた所と建物は、みなさないか
	protected void CheckBarriers()
	{
		SKMT_HidingSpotSearch search = NewSearch(m_vOpen);
		vector south = OnGround(m_vOpen + "0 0 -10");
		vector north = OnGround(m_vOpen + "0 0 10");
		vector slanted = OnGround(m_vOpen + "12 0 10");
		if (!Expect(search.IsSameSide(south, north) && search.IsSameSide(south, slanted), "an open field is not passable"))
			return;

		if (!Expect(HasShoreBarrier(search), "the sea is passable"))
			return;

		GetGame().GetWorld().QueryEntitiesBySphere(m_vTown, SITE_RADIUS_M, TouchBuilding);
		if (!Expect(m_iBeyond > 0, "every building is a barrier"))
			return;

		if (!Expect(CountBeyond() > 0, "no spots where the fence will be"))
			return;

		// 右の端は、まっすぐ進む線の 2 m 横
		if (!Expect(SpawnAt(FENCE, OnGround(m_vOpen + "-6 0 -21")) != null, "no short fence"))
			return;

		if (!SpawnFence(m_vOpen) || !SpawnFence(m_vForest + Vector(0, 0, FENCE_AHEAD_M)))
			return;

		m_Queue.CallLater(CheckFence, 1000);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckFence()
	{
		SKMT_HidingSpotSearch search = NewSearch(m_vOpen);
		vector south = OnGround(m_vOpen + "0 0 -10");
		vector north = OnGround(m_vOpen + "0 0 10");
		vector slanted = OnGround(m_vOpen + "12 0 10");
		vector east = OnGround(m_vOpen + "15 0 -10");
		search.LogObstacle(OnGround(m_vOpen + "1 0 -2"), OnGround(m_vOpen + "1 0 2"));
		if (!Expect(!search.IsSameSide(south, north) && !search.IsSameSide(south, slanted), "a fence is passable"))
			return;

		if (!Expect(search.IsSameSide(south, east), "a fence alongside is a barrier"))
			return;

		vector before = OnGround(m_vOpen + "0 0 -30");
		vector behind = OnGround(m_vOpen + "0 0 -12");
		search.LogObstacle(OnGround(m_vOpen + "-1 0 -23"), OnGround(m_vOpen + "-1 0 -19"));
		if (!Expect(search.IsSameSide(before, behind), "a short obstacle is a barrier"))
			return;

		// 塀のすぐ裏へ、斜めに近づく
		if (!Expect(!search.IsSameSide(OnGround(m_vOpen + "-12 0 -7"), OnGround(m_vOpen + "0 0 0.4")), "a place right behind the fence is on the same side"))
			return;

		int beyond = CountBeyond();
		SKMT_Log.Line(string.Format("BOUNDBEYOND,left=%1", beyond));
		if (Expect(beyond == 0, "found a spot beyond the fence") && CheckRelease())
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	//! 海に向かう線が、どれも、隔てられているとみなされるか
	protected bool HasShoreBarrier(notnull SKMT_HidingSpotSearch search)
	{
		vector mins, maxs;
		GetGame().GetWorldEntity().GetWorldBounds(mins, maxs);
		int waters;
		for (int x = 1; x < SITE_GRID; x++)
		{
			for (int z = 1; z < SITE_GRID; z++)
			{
				vector pos = OnGround(Vector(maxs[0] * x / SITE_GRID, 0, maxs[2] * z / SITE_GRID));
				if (pos[1] > -2)
					continue;

				waters++;
				if (search.IsSameSide(OnGround(pos + "20 0 0"), pos))
					return false;
			}
		}

		return waters > 0;
	}
}
