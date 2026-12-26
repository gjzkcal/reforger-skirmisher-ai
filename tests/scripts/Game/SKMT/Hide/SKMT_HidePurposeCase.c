//! 1つの分隊で、隠れるだけの場所と、撃つための場所を、並べて割り当てる。互いの結果を使わず、消しもしないこと、
//! 撃てなくなった場所を持ち続けないこと、敵が動くと、隠れる姿勢を改めることを見る
class SKMT_HidePurposeCase : SKMT_HideSiteCase
{
	protected static const int FRAME_MS = 100;
	protected static const int RECHECK_MS = 2500;
	protected static const float ENEMY_M = 50;

	protected vector m_vSite;
	protected ref SKM_Threat m_Threat;
	protected ref array<AIAgent> m_aAgents = {};
	protected vector m_vHidePos;
	protected vector m_vFirePos;
	protected int m_iSearches;

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		SearchAtOnce();
		if (!FindSite("BUSH", m_vSite))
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

		m_Queue.CallLater(Prepare, 12000);
	}

	//------------------------------------------------------------------------------------------------
	protected AIPathfindingComponent GetPathfinding()
	{
		return AIPathfindingComponent.Cast(m_aAgents[0].GetControlledEntity().FindComponent(AIPathfindingComponent));
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_Threat ThreatAround(vector center, float angle, float distanceM)
	{
		vector pos = center + Vector(Math.Sin(angle * Math.DEG2RAD), 0, Math.Cos(angle * Math.DEG2RAD)) * distanceM;
		pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
		return SKMT_Threat.At(pos);
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_SquadHidingSpots GetSpots()
	{
		return GetUtility(m_Group).SKM_GetHidingSpots();
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_HidingSpot Take(int soldier, SKM_EHidePurpose purpose, notnull SKM_Threat threat)
	{
		return GetSpots().Take(SCR_ChimeraAIAgent.Cast(m_aAgents[soldier]), purpose, threat, m_vSite);
	}

	//------------------------------------------------------------------------------------------------
	protected void Prepare()
	{
		KeepAwake(m_Group);
		SetWary(m_Group);
		m_Group.GetAgents(m_aAgents);
		if (m_aAgents.Count() < 3)
		{
			Fail("too few soldiers");
			return;
		}

		// 撃てる場所が2つ以上ある、敵の向きを選ぶ
		for (int angle = 7; angle < 360; angle += 15)
		{
			m_Threat = ThreatAround(m_vSite, angle, ENEMY_M);
			SKM_HidingSpotSearch search = new SKM_HidingSpotSearch(SKM_EHidePurpose.HIDE_AND_FIRE, m_Threat, m_vSite, GetPathfinding());
			array<ref SKM_HidingSpot> spots = {};
			search.SKMT_Run(12, spots);
			if (spots.Count() < 8)
				continue;

			m_Queue.CallLater(TakeHiding, 1000);
			return;
		}

		Fail("no direction to fire at");
	}

	//------------------------------------------------------------------------------------------------
	protected void TakeHiding()
	{
		if (!Take(0, SKM_EHidePurpose.HIDE, m_Threat))
		{
			Fail("no hiding spot");
			return;
		}

		m_Queue.CallLater(TakeFiring, FRAME_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void TakeFiring()
	{
		SKM_HidingSpot spot = Take(1, SKM_EHidePurpose.HIDE_AND_FIRE, m_Threat);
		if (!spot || spot.m_vFirePos == vector.Zero)
		{
			Fail("no firing spot");
			return;
		}

		m_vHidePos = spot.m_vPos;
		m_vFirePos = spot.m_vFirePos;
		m_Queue.CallLater(TakeHidingAgain, FRAME_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void TakeHidingAgain()
	{
		if (!Take(2, SKM_EHidePurpose.HIDE, m_Threat) || GetSpots().GetSearchCount() != 2)
		{
			Fail(string.Format("results of the two purposes are mixed,searches=%1", GetSpots().GetSearchCount()));
			return;
		}

		SKM_HidingSpot spot = Take(0, SKM_EHidePurpose.HIDE_AND_FIRE, m_Threat);
		if (!spot || spot.m_vFirePos == vector.Zero || GetSpots().GetSearchCount() != 2)
		{
			Fail("kept a hiding spot when asked for a firing spot");
			return;
		}

		m_Queue.CallLater(CheckBlocked, RECHECK_MS);
	}

	//------------------------------------------------------------------------------------------------
	//! 隠れてはいるが、撃てない位置に、敵が動いた
	protected void CheckBlocked()
	{
		m_iSearches = GetSpots().GetSearchCount();
		SKM_HidingSpot held = GetSpots().GetTaken(m_aAgents[1]);
		SKM_Threat threat;
		for (int i = 0; i < 72 && !threat; i++)
		{
			SKM_Threat moved = ThreatAround(m_vHidePos, i * 5, ENEMY_M);
			SKMT_HidingSpotSearch search = new SKMT_HidingSpotSearch(SKM_EHidePurpose.HIDE_AND_FIRE, moved, m_vSite, GetPathfinding());
			if (!moved.IsSamePlace(m_Threat, 20) && search.IsHidden(m_vHidePos) && !search.StillFits(held))
				threat = moved;
		}

		if (!threat)
		{
			Fail("no enemy position blocks the line of fire");
			return;
		}

		SKM_HidingSpot spot = Take(1, SKM_EHidePurpose.HIDE_AND_FIRE, threat);
		if (spot && spot.m_vPos == m_vHidePos || GetSpots().GetSearchCount() != m_iSearches + 1)
		{
			Fail("kept a spot that cannot fire");
			return;
		}

		CheckStance();
	}

	//------------------------------------------------------------------------------------------------
	//! 敵の位置によって、隠れられる姿勢は変わる。調べ直したら、姿勢も改める
	protected void CheckStance()
	{
		SKM_HidingSpot held = GetSpots().GetTaken(m_aAgents[2]);
		array<ECharacterStance> stances = {};
		for (int angle = 0; angle < 360; angle += 5)
		{
			for (float distanceM = 20; distanceM <= 80; distanceM += 20)
			{
				SKM_HidingSpotSearch search = new SKM_HidingSpotSearch(SKM_EHidePurpose.HIDE, ThreatAround(held.m_vPos, angle, distanceM), m_vSite, GetPathfinding());
				if (search.StillFits(held) && !stances.Contains(held.m_eHideStance))
					stances.Insert(held.m_eHideStance);
			}
		}

		SKMT_Log.Line(string.Format("HIDEPURPOSE,searches=%1,stances=%2", GetSpots().GetSearchCount(), stances.Count()));
		if (stances.Count() > 1)
			Finish();
		else
			Fail("the stance does not follow the enemy");
	}
}
