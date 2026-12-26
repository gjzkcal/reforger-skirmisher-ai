//! 検索の結果を使い回す間に、敵が数メートル動いて、見えるようになった場所を、配らないことを見る。
//! 探し直すときに、前の結果で押さえていた場所が、また候補に入ることも、ここで見る
class SKMT_HideReuseCase : SKMT_HideSiteCase
{
	protected static const float STEP_M = 9;
	// 結果を使い回す時間 (5秒) より短く、確かめずに配る時間 (2秒) より長い
	protected static const int REUSE_MS = 2500;
	protected static const int MIN_SPOTS = 5;

	protected vector m_vSite;
	protected ref SKM_Threat m_Threat;
	protected ref array<AIAgent> m_aAgents = {};

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		SearchAtOnce();
		if (!FindSite("GROVE", m_vSite))
		{
			Fail("no site");
			return;
		}

		m_Group = SpawnHoldingFire(GROUP_US, m_vSite);
		if (!GetUtility(m_Group))
		{
			Fail("no group");
			return;
		}

		m_Queue.CallLater(Load, 12000);
	}

	//------------------------------------------------------------------------------------------------
	protected void Load()
	{
		KeepAwake(m_Group);
		SetWary(m_Group);
		m_Group.GetAgents(m_aAgents);
		if (m_aAgents.Count() < 4)
		{
			Fail("too few soldiers");
			return;
		}

		LoadNavmesh(m_vSite, m_aAgents[0].GetControlledEntity());
		m_Queue.CallLater(TakeFirst, LOAD_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_SquadHidingSpots GetSpots()
	{
		return GetUtility(m_Group).SKM_GetHidingSpots();
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_HidingSpot Take(int soldier, notnull SKM_Threat threat)
	{
		return GetSpots().Take(SCR_ChimeraAIAgent.Cast(m_aAgents[soldier]), SKM_EHidePurpose.HIDE, threat, m_vSite);
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_HidingSpotSearch NewSearch(notnull SKM_Threat threat)
	{
		return new SKM_HidingSpotSearch(SKM_EHidePurpose.HIDE, threat, m_vSite, AIPathfindingComponent.Cast(m_aAgents[0].GetControlledEntity().FindComponent(AIPathfindingComponent)));
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_Threat ThreatAround(vector center, float angle, float distanceM)
	{
		vector pos = center + Vector(Math.Sin(angle * Math.DEG2RAD), 0, Math.Cos(angle * Math.DEG2RAD)) * distanceM;
		pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
		return SKMT_Threat.At(pos);
	}

	//------------------------------------------------------------------------------------------------
	//! 敵が STEP_M 動くと、見つかる場所のうち、いくつが見えるようになるか。いちばん多く見える動き方で数える
	protected int CountExposed(notnull SKM_Threat threat)
	{
		array<ref SKM_HidingSpot> spots = {};
		SKM_HidingSpotSearch before = NewSearch(threat);
		before.SKMT_Run(12, spots);
		if (spots.Count() < MIN_SPOTS)
			return 0;

		int most;
		for (int angle = 0; angle < 360; angle += 45)
		{
			SKM_HidingSpotSearch after = NewSearch(ThreatAround(threat.GetPos(), angle, STEP_M));
			int exposed;
			foreach (SKM_HidingSpot spot : spots)
			{
				if (!after.StillFits(spot))
					exposed++;
			}

			most = Math.Max(most, exposed);
		}

		return most;
	}

	//------------------------------------------------------------------------------------------------
	protected void TakeFirst()
	{
		int most;
		for (int angle = 7; angle < 360; angle += 30)
		{
			for (float distanceM = 10; distanceM <= 25; distanceM += 5)
			{
				SKM_Threat threat = ThreatAround(m_vSite, angle, distanceM);
				int exposed = CountExposed(threat);
				if (exposed <= most)
					continue;

				most = exposed;
				m_Threat = threat;
			}
		}

		SKMT_Log.Line(string.Format("HIDESTEP,exposed=%1", most));
		if (!m_Threat || !Take(0, m_Threat) || GetSpots().GetSearchCount() != 1)
		{
			Fail("no hiding spot");
			return;
		}

		m_Queue.CallLater(CheckReused, REUSE_MS);
	}

	//------------------------------------------------------------------------------------------------
	//! 配っていない場所のどれかが見える、敵の位置。同じ条件とみなす距離 (10 m) より、近くにする
	protected SKM_Threat FindExposing(out int index)
	{
		for (index = 0; index < GetSpots().SKMT_CountWaiting(); index++)
		{
			for (float distanceM = STEP_M; distanceM >= 3; distanceM -= 2)
			{
				for (int angle = 0; angle < 360; angle += 10)
				{
					SKM_Threat moved = ThreatAround(m_Threat.GetPos(), angle, distanceM);
					SKM_HidingSpotSearch search = NewSearch(moved);
					if (moved.IsSamePlace(m_Threat, 9.5) && !search.StillFits(GetSpots().SKMT_GetWaiting(index)))
						return moved;
				}
			}
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckReused()
	{
		if (!Take(1, m_Threat) || GetSpots().GetSearchCount() != 1)
		{
			Fail("a result that still fits was not used");
			return;
		}

		int exposed;
		SKM_Threat moved = FindExposing(exposed);
		if (!moved)
		{
			Fail("no step of the enemy exposes a spot");
			return;
		}

		m_Threat = moved;
		GetSpots().SKMT_GiveNext(exposed);
		SKM_HidingSpot spot = Take(2, m_Threat);
		SKM_HidingSpotSearch search = NewSearch(m_Threat);
		bool fits = spot && search.StillFits(spot);
		SKMT_Log.Line(string.Format("HIDEREUSE,searches=%1,found=%2,fits=%3,waited=%4,stuck=%5", GetSpots().GetSearchCount(), spot != null, fits, GetSpots().m_iSKMT_Waited, GetSpots().m_iSKMT_Stuck));
		if (!fits)
			Fail("gave a spot that the enemy can see now");
		else if (CheckFreed(2))
			m_Queue.CallLater(CheckExpired, REUSE_MS);
	}

	//------------------------------------------------------------------------------------------------
	//! 前の結果が押さえていた場所が、次の検索の時点で、空いていたか
	protected bool CheckFreed(int searches)
	{
		if (GetSpots().GetSearchCount() == searches && GetSpots().m_iSKMT_Waited > 1 && GetSpots().m_iSKMT_Stuck == 0)
			return true;

		Fail("the spots of the old result were not free for the new search");
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckExpired()
	{
		GetSpots().SKMT_Expire();
		Take(3, m_Threat);
		SKMT_Log.Line(string.Format("HIDEAGAIN,searches=%1,waited=%2,stuck=%3", GetSpots().GetSearchCount(), GetSpots().m_iSKMT_Waited, GetSpots().m_iSKMT_Stuck));
		if (CheckFreed(3))
			Finish();
	}
}
