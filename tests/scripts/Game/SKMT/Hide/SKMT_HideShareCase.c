//! 2つの分隊の兵士に場所を割り当て、重ならないこと、検索を使い回すこと、使い終わった場所が空くことを見る。
//! 平時の分隊と、休止している兵士では、検索しないことも、ここで見る
class SKMT_HideShareCase : SKMT_HideSiteCase
{
	// 検索し直す距離 (10 m) より遠い
	protected static const float MOVED_M = 15;
	protected static const float SPACING_M = 2;
	// 同じ条件とみなす距離 (10 m) より近い。2回続くと、超える
	protected static const float DRIFT_M = 8;
	// 調べ直しは、2秒に1回まで
	protected static const int RECHECK_MS = 2500;
	// 歩ける場所のデータが読み込まれるまで、探し直す回数
	protected static const int LOAD_TRIES = 12;

	protected vector m_vSite;
	protected ref SKM_Threat m_Threat;
	protected ref array<vector> m_aTaken = {};
	protected vector m_vReleased;
	protected vector m_vDead;
	protected vector m_vUnconscious;
	protected vector m_vLeft;
	protected AIAgent m_Leaver;
	protected ref SKM_Threat m_Exposing;
	protected int m_iCalmS;
	protected vector m_vCenter;
	protected vector m_vKept;
	protected vector m_vFar;
	protected int m_iTries;
	protected int m_iSearches;

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		if (!FindSite("FOREST", m_vSite))
		{
			Fail("no site");
			return;
		}

		m_Group = SpawnHoldingFire(GROUP_US, m_vSite);
		m_ThirdGroup = SpawnHoldingFire(GROUP_US, m_vSite + Vector(4, 0, 3));
		if (!GetUtility(m_Group) || !GetUtility(m_ThirdGroup))
		{
			Fail("no group");
			return;
		}

		vector east = m_vSite + "60 0 0";
		vector north = m_vSite + "0 0 60";
		SKM_Threat known = SKMT_Threat.AtAll({east, north});
		if (!known.IsSamePlace(SKMT_Threat.AtAll({north, east}), 10) || known.IsSamePlace(SKMT_Threat.At(east), 10) || known.IsSamePlace(SKMT_Threat.AtAll({east, north + "0 0 20"}), 10))
		{
			Fail("same enemies are not recognized");
			return;
		}

		if (!CheckDirections())
			return;

		m_Threat = SKM_Threat.FromDirection(m_vSite, Vector(0.8, 0, 0.6));
		m_Queue.CallLater(CheckRefused, 12000);
	}

	//------------------------------------------------------------------------------------------------
	//! 方向だけの敵が、海の底や、尾根の裏に置かれないか。島のあちこちで、8方向を調べる
	protected bool CheckDirections()
	{
		vector mins, maxs;
		GetGame().GetWorldEntity().GetWorldBounds(mins, maxs);
		int checked;
		int shortened;
		int hollow;
		for (int x = 1; x < SITE_GRID; x += 3)
		{
			for (int z = 1; z < SITE_GRID; z += 3)
			{
				vector from = Vector(maxs[0] * x / SITE_GRID, 0, maxs[2] * z / SITE_GRID);
				from[1] = GetGame().GetWorld().GetSurfaceY(from[0], from[2]);
				if (from[1] < 1)
					continue;

				for (int angle = 0; angle < 360; angle += 45)
				{
					vector pos = SKM_Threat.FromDirection(from, Vector(Math.Sin(angle * Math.DEG2RAD), 0, Math.Cos(angle * Math.DEG2RAD))).GetPos();
					float distanceM = vector.DistanceXZ(from, pos);
					checked++;
					if (distanceM < SKM_Threat.ASSUMED_DISTANCE_M - 1)
						shortened++;

					TraceParam trace = new TraceParam();
					trace.Start = from + "0 1.6 0";
					trace.End = pos + "0 1.6 0";
					trace.LayerMask = -1;
					trace.Flags = TraceFlags.WORLD;
					bool blocked = GetGame().GetWorld().TraceMove(trace, null) < 1;
					// 30 m 先でも見通せない所では、そこに置く
					if (blocked && distanceM <= 31)
						hollow++;

					if (pos[1] < 0 || blocked && distanceM > 31)
					{
						Fail(string.Format("enemy was assumed out of sight,from=%1,pos=%2", from, pos));
						return false;
					}
				}
			}
		}

		SKMT_Log.Line(string.Format("HIDEDIRECTION,checked=%1,shortened=%2,hollow=%3", checked, shortened, hollow));
		if (shortened > 0 && shortened < checked && hollow * 10 < checked)
			return true;

		Fail("assumed distances are wrong");
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_HidingSpot TakeFor(SCR_AIGroup group, AIAgent agent)
	{
		return GetUtility(group).SKM_GetHidingSpots().Take(SCR_ChimeraAIAgent.Cast(agent), SKM_EHidePurpose.HIDE, m_Threat, m_vSite);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckRefused()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		array<AIAgent> others = {};
		m_ThirdGroup.GetAgents(others);
		if (agents.Count() < 4 || others.IsEmpty())
		{
			Fail("too few soldiers");
			return;
		}

		KeepAwake(m_Group);
		if (TakeFor(m_Group, agents[0]) || GetUtility(m_Group).SKM_GetHidingSpots().GetSearchCount() != 0)
		{
			Fail("searched while calm");
			return;
		}

		SetWary(m_Group);
		SetWary(m_ThirdGroup);
		agents[0].AllowMaxLOD();
		agents[0].SetPermanentLOD(AIAgent.GetMaxLOD());
		// 休止の印は、少し後で変わる
		m_Queue.CallLater(CheckDormant, 1000);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckDormant()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		SKM_SquadHidingSpots spots = GetUtility(m_Group).SKM_GetHidingSpots();
		int dormantLod = agents[0].GetLOD();
		if (dormantLod < AIAgent.GetMaxLOD() || TakeFor(m_Group, agents[0]) || spots.GetSearchCount() != 0)
		{
			Fail(string.Format("searched while dormant,lod=%1", dormantLod));
			return;
		}

		KeepAwake(m_Group);
		KeepAwake(m_ThirdGroup);
		m_Queue.CallLater(TakeForEveryone, 1000);
	}

	//------------------------------------------------------------------------------------------------
	protected void TakeForEveryone()
	{
		array<AIAgent> agents = {};
		array<AIAgent> others = {};
		m_Group.GetAgents(agents);
		m_ThirdGroup.GetAgents(others);
		// 最後の1人は、次のフレームに回す。検索の結果を、フレームをまたいで使い回すかを見るため
		agents.Resize(3);
		if (!TakeAll(m_Group, agents))
			return;

		if (TakeFor(m_ThirdGroup, others[0]))
		{
			Fail("two squads searched in one frame");
			return;
		}

		m_Queue.CallLater(TakeForOthers, 100);
	}

	//------------------------------------------------------------------------------------------------
	protected void TakeForOthers()
	{
		array<AIAgent> agents = {};
		array<AIAgent> others = {};
		m_Group.GetAgents(agents);
		m_ThirdGroup.GetAgents(others);
		SKM_SquadHidingSpots spots = GetUtility(m_Group).SKM_GetHidingSpots();
		array<AIAgent> last = {agents[3]};
		if (!TakeAll(m_Group, last) || !TakeAll(m_ThirdGroup, others))
			return;

		LogSearchTime(SKM_EHidePurpose.HIDE, m_Threat, m_vSite, agents[0].GetControlledEntity());
		int searches = spots.GetSearchCount();
		SKMT_Log.Line(string.Format("HIDESHARE,taken=%1,searches=%2", m_aTaken.Count(), searches));
		if (searches != 1)
		{
			Fail("search was not shared");
			return;
		}

		if (TakeFor(m_Group, agents[0]) != spots.GetTaken(agents[0]) || vector.Distance(spots.GetTaken(agents[0]).m_vPos, m_aTaken[0]) > 0.1)
		{
			Fail("soldier was moved to another spot");
			return;
		}

		m_vReleased = spots.GetTaken(agents[1]).m_vPos;
		m_vDead = spots.GetTaken(agents[2]).m_vPos;
		m_vUnconscious = spots.GetTaken(agents[3]).m_vPos;
		spots.Release(agents[1]);
		if (!SKM_HidingSpot.IsFree(m_vReleased) || SKM_HidingSpot.IsFree(m_vDead))
		{
			Fail("release did not free only that spot");
			return;
		}

		SCR_CharacterDamageManagerComponent damage = SCR_CharacterDamageManagerComponent.Cast(agents[2].GetControlledEntity().FindComponent(SCR_CharacterDamageManagerComponent));
		damage.Kill(Instigator.CreateInstigator(null));
		SCR_CharacterDamageManagerComponent.Cast(agents[3].GetControlledEntity().FindComponent(SCR_CharacterDamageManagerComponent)).ForceUnconsciousness();
		m_Leaver = others[0];
		m_vLeft = GetUtility(m_ThirdGroup).SKM_GetHidingSpots().GetTaken(m_Leaver).m_vPos;
		m_ThirdGroup.RemoveAgent(m_Leaver);
		m_Group.AddAgent(m_Leaver);
		// 検索の結果を使い回す時間 (5秒) と、手放すのを見直す周期 (2秒) の、両方が過ぎるまで待つ
		m_Queue.CallLater(CheckFreed, 9000);
	}

	//------------------------------------------------------------------------------------------------
	protected bool TakeAll(notnull SCR_AIGroup group, notnull array<AIAgent> agents)
	{
		foreach (AIAgent agent : agents)
		{
			SKM_HidingSpot spot = TakeFor(group, agent);
			if (!spot)
			{
				Fail(string.Format("no spot,taken=%1", m_aTaken.Count()));
				return false;
			}

			foreach (vector other : m_aTaken)
			{
				if (vector.Distance(other, spot.m_vPos) < SPACING_M)
				{
					Fail("two soldiers share a spot");
					return false;
				}
			}

			m_aTaken.Insert(spot.m_vPos);
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckFreed()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		SKM_SquadHidingSpots spots = GetUtility(m_Group).SKM_GetHidingSpots();
		bool keeps = spots.GetTaken(agents[0]) != null;
		bool deadFree = SKM_HidingSpot.IsFree(m_vDead);
		bool unconsciousFree = SKM_HidingSpot.IsFree(m_vUnconscious);
		bool leftFree = SKM_HidingSpot.IsFree(m_vLeft);
		spots.Release(agents[0]);
		SKM_HidingSpot again = TakeFor(m_Group, agents[0]);
		SKMT_Log.Line(string.Format("HIDEFREED,keeps=%1,deadFree=%2,again=%3,searches=%4,unconsciousFree=%5,leftFree=%6", keeps, deadFree, again != null, spots.GetSearchCount(), unconsciousFree, leftFree));
		if (!keeps)
			Fail("living soldier lost the spot");
		else if (!deadFree)
			Fail("spot of the dead soldier is still taken");
		else if (!unconsciousFree)
			Fail("spot of the unconscious soldier is still taken");
		else if (!leftFree)
			Fail("spot of the soldier who left is still taken");
		else if (!again || spots.GetSearchCount() != 2)
			Fail("old result was used");
		else
			m_Queue.CallLater(CheckTooSoon, 500);
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊が離れても、前の検索から2秒は空ける。同じフレームでは、1フレームに1回の決まりだけでも断られるので、後のフレームで見る
	protected void CheckTooSoon()
	{
		if (TakeFrom(m_Threat, m_vSite + Vector(MOVED_M, 0, 0)) || GetSpots().GetSearchCount() != 2)
			Fail("searched again too soon");
		else
			m_Queue.CallLater(CheckMoved, 2000);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckMoved()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		if (!TakeFrom(m_Threat, m_vSite + Vector(MOVED_M, 0, 0)) || GetSpots().GetSearchCount() != 3)
		{
			Fail("did not search again after the squad moved");
			return;
		}

		m_vCenter = m_vSite + Vector(MOVED_M, 0, 0);
		m_vKept = GetSpots().GetTaken(agents[0]).m_vPos;
		CheckEnemyMoved();
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_SquadHidingSpots GetSpots()
	{
		return GetUtility(m_Group).SKM_GetHidingSpots();
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_HidingSpot TakeFrom(SKM_Threat threat, vector center)
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		return GetSpots().Take(SCR_ChimeraAIAgent.Cast(agents[0]), SKM_EHidePurpose.HIDE, threat, center);
	}

	//------------------------------------------------------------------------------------------------
	//! 今の場所にいても見えない、別の位置の敵
	protected SKM_Threat FindHarmlessThreat(notnull SKM_Threat previous)
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		AIPathfindingComponent pathfinding = AIPathfindingComponent.Cast(agents[0].GetControlledEntity().FindComponent(AIPathfindingComponent));
		for (int angle = 0; angle < 360; angle += 10)
		{
			vector pos = m_vKept + Vector(Math.Sin(angle * Math.DEG2RAD), 0, Math.Cos(angle * Math.DEG2RAD)) * 100;
			pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
			SKM_Threat threat = SKMT_Threat.At(pos);
			SKM_HidingSpotSearch search = new SKM_HidingSpotSearch(SKM_EHidePurpose.HIDE, threat, m_vCenter, pathfinding);
			if (!threat.IsSamePlace(previous, 30) && search.StillFits(GetSpots().GetTaken(agents[0])))
				return threat;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! 敵だけが動き、今の場所でまだ隠れられるなら、検索せずに、同じ場所を返す
	protected void CheckEnemyMoved()
	{
		SKM_Threat threat = FindHarmlessThreat(m_Threat);
		if (!threat)
		{
			Fail("no enemy position hides the spot");
			return;
		}

		m_Threat = threat;
		SKM_HidingSpot spot = TakeFrom(m_Threat, m_vCenter);
		if (!spot || spot.m_vPos != m_vKept || GetSpots().GetSearchCount() != 3)
		{
			Fail("soldier left a spot that still hides");
			return;
		}

		m_Queue.CallLater(CheckBothMoved, RECHECK_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckBothMoved()
	{
		m_Threat = FindHarmlessThreat(m_Threat);
		if (!m_Threat)
		{
			Fail("no enemy position hides the spot");
			return;
		}

		SKM_HidingSpot spot = TakeFrom(m_Threat, m_vCenter + Vector(DRIFT_M, 0, 0));
		if (!spot || spot.m_vPos != m_vKept || GetSpots().GetSearchCount() != 3)
		{
			Fail("soldier left a spot that still hides");
			return;
		}

		m_Queue.CallLater(CheckDrifted, RECHECK_MS);
	}

	//------------------------------------------------------------------------------------------------
	//! 敵が動くたびに少しずつ中心が離れても、割り当てたときの中心から離れたら、探し直す
	protected void CheckDrifted()
	{
		SKM_HidingSpot spot = TakeFrom(m_Threat, m_vCenter + Vector(DRIFT_M * 2, 0, 0));
		if (GetSpots().GetSearchCount() < 4)
		{
			Fail("kept a spot far from the squad");
			return;
		}

		if (!spot)
		{
			m_iTries++;
			if (m_iTries < LOAD_TRIES)
				m_Queue.CallLater(CheckDrifted, RECHECK_MS);
			else
				Fail("did not find another spot near the squad");

			return;
		}

		m_iSearches = GetSpots().GetSearchCount();
		m_vCenter = m_vCenter + Vector(DRIFT_M * 2, 0, 0);
		if (spot.m_vPos == m_vKept || vector.DistanceXZ(spot.m_vPos, m_vCenter) > SKM_HidingSpotSearch.RADIUS_M + 1)
		{
			Fail("the new spot is not near the squad");
			return;
		}

		m_vKept = spot.m_vPos;
		m_Queue.CallLater(CheckStep, RECHECK_MS);
	}

	//------------------------------------------------------------------------------------------------
	//! 今の場所は隠れるが、敵が 9 m 動くと見える、敵の位置。同じ条件とみなす距離 (10 m) より、近くにする
	protected SKM_Threat FindStep(out SKM_Threat exposing)
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		AIPathfindingComponent pathfinding = AIPathfindingComponent.Cast(agents[0].GetControlledEntity().FindComponent(AIPathfindingComponent));
		SKM_HidingSpot held = GetSpots().GetTaken(agents[0]);
		for (float distanceM = 15; distanceM <= 45; distanceM += 10)
		{
			for (int angle = 0; angle < 360; angle += 5)
			{
				vector dir = Vector(Math.Sin(angle * Math.DEG2RAD), 0, Math.Cos(angle * Math.DEG2RAD));
				vector pos = m_vKept + dir * distanceM;
				vector moved = pos + Vector(-dir[2], 0, dir[0]) * 9;
				pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
				moved[1] = GetGame().GetWorld().GetSurfaceY(moved[0], moved[2]);
				SKM_Threat threat = SKMT_Threat.At(pos);
				exposing = SKMT_Threat.At(moved);
				SKM_HidingSpotSearch before = new SKM_HidingSpotSearch(SKM_EHidePurpose.HIDE, threat, m_vCenter, pathfinding);
				SKM_HidingSpotSearch after = new SKM_HidingSpotSearch(SKM_EHidePurpose.HIDE, exposing, m_vCenter, pathfinding);
				if (!after.StillFits(held) && before.StillFits(held))
					return threat;
			}
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! 調べ直すのは、2秒に1回まで。その間は、見える位置に敵が来ても、前の判断のままにする
	protected void CheckStep()
	{
		SKM_Threat threat = FindStep(m_Exposing);
		if (!threat)
		{
			Fail("no step of the enemy exposes the spot");
			return;
		}

		SKM_HidingSpot spot = TakeFrom(threat, m_vCenter);
		if (!spot || spot.m_vPos != m_vKept || GetSpots().GetSearchCount() != m_iSearches)
		{
			Fail("soldier left a spot that still hides");
			return;
		}

		spot = TakeFrom(SKMT_Threat.At(m_vKept), m_vCenter);
		if (!spot || spot.m_vPos != m_vKept || GetSpots().GetSearchCount() != m_iSearches)
		{
			Fail("checked the spot again too soon");
			return;
		}

		m_Queue.CallLater(CheckSteppedOut, RECHECK_MS);
	}

	//------------------------------------------------------------------------------------------------
	//! 敵が、同じ条件とみなす距離の中で動いても、見えるようになったら、その場所を返さない
	protected void CheckSteppedOut()
	{
		SKM_HidingSpot spot = TakeFrom(m_Exposing, m_vCenter);
		if (spot && spot.m_vPos == m_vKept || GetSpots().GetSearchCount() != m_iSearches + 1)
		{
			Fail("kept a spot exposed by a short step");
			return;
		}

		m_iSearches = GetSpots().GetSearchCount();
		if (spot)
			m_vKept = spot.m_vPos;

		m_Queue.CallLater(CheckExposed, RECHECK_MS);
	}

	//------------------------------------------------------------------------------------------------
	//! 敵が真横に来て、隠れられなくなったら、同じ場所を返さない
	protected void CheckExposed()
	{
		SKM_HidingSpot spot = TakeFrom(SKMT_Threat.At(m_vKept), m_vCenter);
		SKMT_Log.Line(string.Format("HIDEMOVED,searches=%1,found=%2", GetSpots().GetSearchCount(), spot != null));
		if (spot && spot.m_vPos == m_vKept || GetSpots().GetSearchCount() != m_iSearches + 1)
		{
			Fail("kept an exposed spot");
			return;
		}

		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		agents[0].AllowMaxLOD();
		agents[0].SetPermanentLOD(AIAgent.GetMaxLOD());
		// 休止の印が変わるまでと、手放すのを見直す周期 (2秒) を待つ
		m_Queue.CallLater(CheckDormantFreed, 5000);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckDormantFreed()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		if (GetUtility(m_Group).SKM_GetHidingSpots().GetTaken(agents[0]))
			Fail("dormant soldier keeps the spot");
		else if (!FindUnvisitedSite())
			Fail("no unvisited site");
		else
			StartFar();
	}

	//------------------------------------------------------------------------------------------------
	//! 歩ける場所のデータが、まだ読み込まれていない、木の多い場所
	protected bool FindUnvisitedSite()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		NavmeshWorldComponent navmesh = AIPathfindingComponent.Cast(agents[0].GetControlledEntity().FindComponent(AIPathfindingComponent)).GetNavmeshComponent();
		vector mins, maxs;
		GetGame().GetWorldEntity().GetWorldBounds(mins, maxs);
		int best;
		for (int x = 1; x < SITE_GRID; x++)
		{
			for (int z = 1; z < SITE_GRID; z++)
			{
				vector pos = Vector(maxs[0] * x / SITE_GRID, 0, maxs[2] * z / SITE_GRID);
				pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
				if (pos[1] < 3 || vector.DistanceXZ(pos, m_vSite) < 500 || navmesh.IsTileLoaded(pos))
					continue;

				int score = Score("FOREST", pos);
				if (score <= best)
					continue;

				best = score;
				m_vFar = pos;
			}
		}

		return best > 0;
	}

	//------------------------------------------------------------------------------------------------
	protected void StartFar()
	{
		KeepAwake(m_Group);
		m_iTries = 0;
		m_iSearches = GetSpots().GetSearchCount();
		m_Threat = SKM_Threat.FromDirection(m_vFar, vector.Forward);
		m_Queue.CallLater(CheckFar, 1000);
	}

	//------------------------------------------------------------------------------------------------
	//! 誰も近くに行ったことのない場所でも、少し待てば見つかる
	protected void CheckFar()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		SetWary(m_Group);
		m_iTries++;
		SKM_HidingSpot spot = TakeFrom(m_Threat, m_vFar);
		// 読み込みを待つ間は、見つからなかった結果を、2.5秒後には捨てている
		if (m_iTries <= 2 && GetSpots().GetSearchCount() != m_iSearches + m_iTries)
		{
			Fail("did not search again while waiting for the navmesh");
			return;
		}

		if (!spot && m_iTries < LOAD_TRIES)
		{
			m_Queue.CallLater(CheckFar, RECHECK_MS);
			return;
		}

		SKMT_Log.Line(string.Format("HIDEFAR,tries=%1,found=%2,distance=%3", m_iTries, spot != null, vector.DistanceXZ(m_vFar, agents[0].GetControlledEntity().GetOrigin())));
		if (!spot)
			Fail("no spot where no soldier has been");
		else if (m_iTries < 2 || vector.DistanceXZ(spot.m_vPos, m_vFar) > SKM_HidingSpotSearch.RADIUS_M + 1)
			Fail("the far spot is wrong");
		else
			WaitForCalm();
	}

	//------------------------------------------------------------------------------------------------
	protected void WaitForCalm()
	{
		SaveHoldTimes();
		SKM_AlertTuning.s_iWaryHoldMs = 0;
		m_Queue.CallLater(CheckCalmed, 1000, true);
	}

	//------------------------------------------------------------------------------------------------
	//! 平時に戻った分隊は、起きていても、場所を手放す
	protected void CheckCalmed()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		m_iCalmS++;
		bool calm = GetUtility(m_Group).SKM_GetState().GetStage() == SKM_EAlertStage.CALM;
		if (calm && agents[0].GetLOD() < AIAgent.GetMaxLOD() && !GetSpots().GetTaken(agents[0]))
			Finish();
		else if (m_iCalmS > 30)
			Fail(string.Format("calm squad keeps the spot,calm=%1", calm));
	}
}
