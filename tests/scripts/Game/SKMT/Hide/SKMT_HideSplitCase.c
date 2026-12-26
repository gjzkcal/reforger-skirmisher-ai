//! 2つの分隊に、線を多く引く検索を、同じフレームで始めさせる。1フレームに引く線の数が、合わせて限られること、
//! 分けて調べても、1フレームで調べたときと同じ場所が見つかること、互いの場所が重ならないことを見る。
//! 順番を長く待たせ、結果を使い回す時間 (5秒) より後に終わった検索の結果も、捨てずに使うことと、先に始めた検索から終わることも見る。
//! 順番を待つ間に分隊が動いたら、動いた先の周りを調べること、線を多く引いたフレームでは、配る前の確かめを、次の機会に回すことも見る。
//! 検索の途中や、順番を待つ間に兵士が倒れたら、その検索をすぐにやめて、押さえた遮蔽物を手放し、別の兵士で始め直せることも、ここで見る
class SKMT_HideSplitCase : SKMT_HideSiteCase
{
	// 1フレームに2つの検索が入るかを見るときに、上限を、検索1回分の線の数より、これだけ多くする。候補を集める分 (200本) も、上限に数えられるため
	protected static const int ONE_SEARCH_EXTRA_LINES = 250;
	// 配る前の確かめを、次の機会に回す線の数 (SKM_HidingSpotSearch)
	protected static const int CHECK_LINES = 800;
	// 前と同じ所とはみなされない距離 (10 m) より、遠くする
	protected static const float MOVED_M = 15;
	protected static const int QUEUED_MS = 500;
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
	// 1フレームで調べたときの、線の数
	protected int m_iWholeLines;
	protected int m_iHeldCovers;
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
		LoadNavmesh(MovedCenter(), m_aAgents[0].GetControlledEntity());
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
		return TakeAt(group, agent, m_vSite);
	}

	//------------------------------------------------------------------------------------------------
	protected bool TakeAt(notnull SCR_AIGroup group, notnull AIAgent agent, vector center)
	{
		return GetSpots(group).Take(SCR_ChimeraAIAgent.Cast(agent), SKM_EHidePurpose.HIDE, m_Threat, center) != null;
	}

	//------------------------------------------------------------------------------------------------
	protected vector MovedCenter()
	{
		return m_vSite + Vector(MOVED_M, 0, 0);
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
		search.SKMT_Run(m_aAgents.Count() + 2, spots);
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

		m_iWholeLines = FindExpected(m_Threat);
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

		// 途中で聞き直しても、始め直さない。別の所を聞いても、始めた所を、最後まで調べる
		TakeAt(m_Group, m_aAgents[1], MovedCenter());
		if (GetSpots(m_Group).GetSearchCount() != 1)
		{
			Fail("started the same search twice");
			return;
		}

		StartCounting();
		PauseSearch();
		// まだ始まっていない検索は、動いた先の周りに替わる
		TakeAt(m_ThirdGroup, m_aOthers[0], MovedCenter());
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
	protected void StartCounting()
	{
		m_iMostLines = 0;
		SKM_HidingSpotSearch.SKMT_ResetLines();
		m_bCounting = true;
		GetGame().GetCallqueue().CallLater(CountFrame, 0, true);
	}

	//------------------------------------------------------------------------------------------------
	//! 上限に達する直前の候補1つは、最後まで調べる。その分は、超えてよい
	protected bool IsOverLimit(int limit)
	{
		return m_iMostLines > limit + SKM_HidingSpotSearch.s_iSKMT_MostInCandidate;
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
		int others = GetSpots(m_ThirdGroup).SKMT_CountWaiting();
		SKMT_Log.Line(string.Format("HIDESPLIT,expected=%1,found=%2,missing=%3,others=%4,shared=%5,frames=%6,mostLines=%7,mostInCandidate=%8", m_aExpected.Count(), found, missing, others, shared, m_iFrames, m_iMostLines, SKM_HidingSpotSearch.s_iSKMT_MostInCandidate));
		if (missing != 0 || found != m_aExpected.Count())
			Fail("a split search found other spots");
		else if (others == 0)
			Fail("the other squad found nothing, so sharing was not tested");
		else if (shared > 0)
			Fail("two squads hold the same spot");
		else if (IsOverLimit(SKM_HidingSpotSearch.s_iLinesPerFrame))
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
		SKM_HidingSpotSearch.SKMT_UseLines(CHECK_LINES);
		if (Take(m_Group, m_aAgents[0]))
			Fail("checked a spot in a frame that had used up its lines");
		else
			m_Queue.CallLater(TakeNext, TICK_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void TakeNext()
	{
		// 検索が上限まで進んだフレームでも、少しは確かめられる
		SKM_HidingSpotSearch.SKMT_UseLines(SKM_HidingSpotSearch.s_iLinesPerFrame);
		if (!Take(m_Group, m_aAgents[0]) || GetSpots(m_Group).GetSearchCount() != 1)
			Fail("the result of a split search was not used");
		else if (!TakeAt(m_ThirdGroup, m_aOthers[0], MovedCenter()) || GetSpots(m_ThirdGroup).GetSearchCount() != 1)
			Fail("a search that waited for its turn did not follow the squad");
		else
			StartPair();
	}

	//------------------------------------------------------------------------------------------------
	//! 上限を、検索1回分ほどに広げる。1つの検索が、1フレームで終わる所では、上限を検索ごとに数えていると、同じフレームに2つ入る
	protected void StartPair()
	{
		GetSpots(m_Group).SKMT_Expire();
		GetSpots(m_ThirdGroup).SKMT_Expire();
		GetSpots(m_Group).Release(m_aAgents[0]);
		GetSpots(m_ThirdGroup).Release(m_aOthers[0]);
		PauseSearch();
		bool given = Take(m_Group, m_aAgents[0]) || Take(m_ThirdGroup, m_aOthers[0]);
		if (given || !GetSpots(m_Group).IsSearching() || !GetSpots(m_ThirdGroup).IsSearching())
		{
			Fail("the pair of searches did not wait");
			return;
		}

		StartCounting();
		LimitSearch(m_iWholeLines + ONE_SEARCH_EXTRA_LINES);
		m_Queue.CallLater(CheckPair, EXPIRED_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckPair()
	{
		StopCounting();
		ResumeSearch();
		int inCandidate = SKM_HidingSpotSearch.s_iSKMT_MostInCandidate;
		SKMT_Log.Line(string.Format("HIDESPLIT,pair,wholeLines=%1,mostLines=%2,mostInCandidate=%3,found=%4/%5", m_iWholeLines, m_iMostLines, inCandidate, GetSpots(m_Group).SKMT_CountWaiting(), GetSpots(m_ThirdGroup).SKMT_CountWaiting()));
		if (GetSpots(m_Group).IsSearching() || GetSpots(m_ThirdGroup).IsSearching())
			Fail("a pair of searches did not end");
		else if (m_iWholeLines <= ONE_SEARCH_EXTRA_LINES + inCandidate)
			Fail("the search is too light to tell one search from two");
		else if (IsOverLimit(m_iWholeLines + ONE_SEARCH_EXTRA_LINES))
			Fail("each search had its own limit");
		else
			StartWithVictim();
	}

	//------------------------------------------------------------------------------------------------
	protected void StartWithVictim()
	{
		GetSpots(m_Group).SKMT_Expire();
		GetSpots(m_ThirdGroup).SKMT_Expire();
		SKM_HidingSpotSearch.SKMT_ForgetCovers();
		if (Take(m_Group, m_aAgents[1]) || !GetSpots(m_Group).IsSearching())
		{
			Fail("the second heavy search was not split");
			return;
		}

		// 途中の検索の後ろで、もう1つの分隊の検索が、順番を待つ形にする
		PauseSearch();
		if (Take(m_ThirdGroup, m_aOthers[0]) || !GetSpots(m_ThirdGroup).IsSearching())
		{
			Fail("the search of the other squad did not wait");
			return;
		}

		Kill(m_aOthers[0]);
		m_Queue.CallLater(CheckQueued, QUEUED_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void Kill(notnull AIAgent agent)
	{
		SCR_CharacterDamageManagerComponent.Cast(agent.GetControlledEntity().FindComponent(SCR_CharacterDamageManagerComponent)).Kill(Instigator.CreateInstigator(null));
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckQueued()
	{
		if (GetSpots(m_ThirdGroup).IsSearching())
		{
			Fail("a dead soldier kept the place in the queue");
			return;
		}

		if (!GetSpots(m_Group).IsSearching())
		{
			Fail("the first search did not stay halfway");
			return;
		}

		m_iHeldCovers = SKM_HidingSpotSearch.SKMT_CountCovers();
		Kill(m_aAgents[1]);
		ResumeSearch();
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

		int covers = SKM_HidingSpotSearch.SKMT_CountCovers();
		SKMT_Log.Line(string.Format("HIDESPLIT,abandoned,covers=%1>%2", m_iHeldCovers, covers));
		if (covers > 0)
		{
			Fail("an abandoned search kept its covers");
			return;
		}

		if (m_iHeldCovers == 0)
			SKMT_Log.Line("UNTESTED," + m_sName + ",the abandoned search held no covers");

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
