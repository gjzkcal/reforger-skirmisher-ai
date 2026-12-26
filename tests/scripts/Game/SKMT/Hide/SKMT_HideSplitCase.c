//! 2つの分隊に、線を多く引く検索を、同じフレームで始めさせる。1フレームに引く線の数が、合わせて限られること、
//! 分けて調べても、1フレームで調べたときと同じ場所が見つかること、互いの場所が重ならないことを見る。
//! 順番を長く待たせ、結果を使い回す時間 (5秒) より後に終わった検索の結果も、捨てずに使うことと、先に始めた検索から終わることも見る。
//! 検索の途中で兵士が倒れたら、その検索をやめて、別の兵士で始め直せることも、ここで見る
class SKMT_HideSplitCase : SKMT_HideSiteCase
{
	// 上限に達する直前の候補1つは、最後まで調べる。その分の余裕
	protected static const int ONE_CANDIDATE_LINES = 400;
	protected static const int WAIT_TICKS = 40;
	protected static const int TICK_MS = 100;
	protected static const float SPACING_M = 2;
	protected static const int EXPIRED_MS = 2500;
	protected static const int PAUSE_MS = 6000;

	protected vector m_vSite;
	protected ref SKM_Threat m_Threat;
	protected ref array<vector> m_aExpected = {};
	protected ref array<AIAgent> m_aAgents = {};
	protected ref array<AIAgent> m_aOthers = {};
	protected int m_iMostLines;
	protected int m_iFrames;
	protected bool m_bCounting;
	protected bool m_bOvertaken;
	protected int m_iTicks;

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

		m_Queue.CallLater(Load, 12000);
	}

	//------------------------------------------------------------------------------------------------
	override void Cleanup()
	{
		StopCounting();
		super.Cleanup();
	}

	//------------------------------------------------------------------------------------------------
	protected void Load()
	{
		KeepAwake(m_Group);
		KeepAwake(m_ThirdGroup);
		SetWary(m_Group);
		SetWary(m_ThirdGroup);
		m_Group.GetAgents(m_aAgents);
		m_ThirdGroup.GetAgents(m_aOthers);
		if (m_aAgents.Count() < 3 || m_aOthers.IsEmpty())
		{
			Fail("too few soldiers");
			return;
		}

		LoadNavmesh(m_vSite, m_aAgents[0].GetControlledEntity());
		m_Queue.CallLater(ChooseThreat, LOAD_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_SquadHidingSpots GetSpots(notnull SCR_AIGroup group)
	{
		return GetUtility(group).SKM_GetHidingSpots();
	}

	//------------------------------------------------------------------------------------------------
	// 場所を、呼び出し元の変数に残すと、押さえたままになる
	protected bool Take(notnull SCR_AIGroup group, notnull AIAgent agent)
	{
		return GetSpots(group).Take(SCR_ChimeraAIAgent.Cast(agent), SKM_EHidePurpose.HIDE, m_Threat, m_vSite) != null;
	}

	//------------------------------------------------------------------------------------------------
	//! 1フレームで調べたときに見つかる場所。押さえたままにしないよう、位置だけを残す
	protected int FindExpected(notnull SKM_Threat threat)
	{
		m_aExpected.Clear();
		array<ref SKM_HidingSpot> spots = {};
		AIPathfindingComponent pathfinding = AIPathfindingComponent.Cast(m_aAgents[0].GetControlledEntity().FindComponent(AIPathfindingComponent));
		SKM_HidingSpotSearch search = new SKM_HidingSpotSearch(SKM_EHidePurpose.HIDE, threat, m_vSite, pathfinding);
		// 分隊の人数に、2 を足した数まで探す (SKM_SquadHidingSpots)
		search.Run(m_aAgents.Count() + 2, spots);
		foreach (SKM_HidingSpot spot : spots)
		{
			m_aExpected.Insert(spot.m_vPos);
		}

		return search.GetLineCount();
	}

	//------------------------------------------------------------------------------------------------
	protected void ChooseThreat()
	{
		// 線の数が、1フレームの上限より、ずっと多くなる敵の並びを選ぶ
		int most;
		for (int angle = 7; angle < 360; angle += 30)
		{
			SKM_Threat threat = SKMT_Threat.AtAll({Around(angle), Around(angle + 90), Around(angle + 180)});
			int lines = FindExpected(threat);
			if (m_aExpected.Count() < 3 || lines <= most)
				continue;

			most = lines;
			m_Threat = threat;
		}

		if (most < SKM_HidingSpotSearch.s_iLinesPerFrame * 2)
		{
			Fail(string.Format("no heavy search,lines=%1", most));
			return;
		}

		FindExpected(m_Threat);
		// 上の下調べで引いた線が、このフレームの分に入っているので、次のフレームから始める
		m_Queue.CallLater(StartBoth, TICK_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected vector Around(float angle)
	{
		return OnGround(m_vSite + Vector(Math.Sin(angle * Math.DEG2RAD), 0, Math.Cos(angle * Math.DEG2RAD)) * 60);
	}

	//------------------------------------------------------------------------------------------------
	protected void StartBoth()
	{
		bool given = Take(m_Group, m_aAgents[0]) || Take(m_ThirdGroup, m_aOthers[0]);
		if (given || !GetSpots(m_Group).IsSearching() || !GetSpots(m_ThirdGroup).IsSearching())
		{
			Fail("a heavy search was not split");
			return;
		}

		// 途中で聞き直しても、始め直さない
		Take(m_Group, m_aAgents[1]);
		if (GetSpots(m_Group).GetSearchCount() != 1)
		{
			Fail("started the same search twice");
			return;
		}

		m_bCounting = true;
		GetGame().GetCallqueue().CallLater(CountFrame, 0, true);
		PauseSearch();
		m_Queue.CallLater(EndPause, PAUSE_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void EndPause()
	{
		if (!GetSpots(m_Group).IsSearching() || !GetSpots(m_ThirdGroup).IsSearching())
		{
			Fail("a search did not wait for its turn");
			return;
		}

		ResumeSearch();
		m_Queue.CallLater(WaitBoth, TICK_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void CountFrame()
	{
		if (GetSpots(m_Group).IsSearching() && !GetSpots(m_ThirdGroup).IsSearching())
			m_bOvertaken = true;

		m_iMostLines = Math.Max(m_iMostLines, SKM_HidingSpotSearch.s_iSKMT_FrameLines);
		if (GetSpots(m_Group).IsSearching() || GetSpots(m_ThirdGroup).IsSearching())
			m_iFrames++;
	}

	//------------------------------------------------------------------------------------------------
	protected void StopCounting()
	{
		if (m_bCounting && GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(CountFrame);

		m_bCounting = false;
	}

	//------------------------------------------------------------------------------------------------
	protected void WaitBoth()
	{
		m_iTicks++;
		if (GetSpots(m_Group).IsSearching() || GetSpots(m_ThirdGroup).IsSearching())
		{
			if (m_iTicks < WAIT_TICKS)
				m_Queue.CallLater(WaitBoth, TICK_MS);
			else
				Fail("a split search did not end");

			return;
		}

		StopCounting();
		int missing = m_aExpected.Count();
		int shared;
		for (int i = 0; i < GetSpots(m_Group).SKMT_CountWaiting(); i++)
		{
			vector pos = GetSpots(m_Group).SKMT_GetWaiting(i).m_vPos;
			foreach (vector expected : m_aExpected)
			{
				if (vector.Distance(expected, pos) < 0.1)
					missing--;
			}

			for (int j = 0; j < GetSpots(m_ThirdGroup).SKMT_CountWaiting(); j++)
			{
				if (vector.Distance(GetSpots(m_ThirdGroup).SKMT_GetWaiting(j).m_vPos, pos) < SPACING_M)
					shared++;
			}
		}

		int found = GetSpots(m_Group).SKMT_CountWaiting();
		SKMT_Log.Line(string.Format("HIDESPLIT,expected=%1,found=%2,missing=%3,others=%4,shared=%5,frames=%6,mostLines=%7", m_aExpected.Count(), found, missing, GetSpots(m_ThirdGroup).SKMT_CountWaiting(), shared, m_iFrames, m_iMostLines));
		if (missing != 0 || found != m_aExpected.Count())
			Fail("a split search found other spots");
		else if (shared > 0)
			Fail("two squads hold the same spot");
		else if (m_iMostLines > SKM_HidingSpotSearch.s_iLinesPerFrame + ONE_CANDIDATE_LINES)
			Fail("too many lines in one frame");
		else if (m_bOvertaken)
			Fail("a later search ended first");
		else
			// 古くなった結果の後始末 (2秒おき) が、1回は動いてから使う
			m_Queue.CallLater(TakeLater, EXPIRED_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void TakeLater()
	{
		if (!Take(m_Group, m_aAgents[0]) || GetSpots(m_Group).GetSearchCount() != 1)
			Fail("the result of a split search was not used");
		else
			StartWithVictim();
	}

	//------------------------------------------------------------------------------------------------
	protected void StartWithVictim()
	{
		GetSpots(m_Group).SKMT_Expire();
		if (Take(m_Group, m_aAgents[1]) || !GetSpots(m_Group).IsSearching())
		{
			Fail("the second heavy search was not split");
			return;
		}

		SCR_CharacterDamageManagerComponent.Cast(m_aAgents[1].GetControlledEntity().FindComponent(SCR_CharacterDamageManagerComponent)).Kill(Instigator.CreateInstigator(null));
		m_Queue.CallLater(CheckAbandoned, EXPIRED_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckAbandoned()
	{
		// 倒れた兵士の検索が、最後まで進んでいれば、その結果が残っている
		if (GetSpots(m_Group).IsSearching() || GetSpots(m_Group).SKMT_CountWaiting() > 0)
		{
			Fail("kept searching with a dead soldier");
			return;
		}

		m_iTicks = 0;
		TakeWithAnother();
	}

	//------------------------------------------------------------------------------------------------
	protected void TakeWithAnother()
	{
		m_iTicks++;
		if (Take(m_Group, m_aAgents[2]))
			Finish();
		else if (m_iTicks < WAIT_TICKS)
			m_Queue.CallLater(TakeWithAnother, TICK_MS);
		else
			Fail("did not search again with another soldier");
	}
}
