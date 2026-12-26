//! 配る前の検索の結果と、次の検索の時点で、その場所が空いているかを、テストから見る
modded class SKM_SquadHidingSpots
{
	// 最後の検索の前に、配らずに残っていた場所の数と、そのうち、検索の時点で空いていなかった数
	int m_iSKMT_Waited;
	int m_iSKMT_Stuck;
	//! この回数だけ、割り当てを断る。場所の数は、そのまま返すので、配る前の確かめが、次の機会に回されたのと、同じ形になる
	int m_iSKMT_RefuseTakes;
	//! 0 以上なら、この数だけ配った後は、断る
	int m_iSKMT_GiveTakes = -1;
	//! 場所が、1つもないことにする
	bool m_bSKMT_NoSpots;
	//! 歩ける場所のデータの読み込みが、いつまでも終わらず、見つかる場所が、1つだけのままにする
	bool m_bSKMT_Loading;
	//! 隠れるだけの場所の検索が始まったら、検索を進ませない
	bool m_bSKMT_PauseAtHide;
	//! 目的ごとの、検索した回数
	int m_iSKMT_HideSearches;
	int m_iSKMT_FireSearches;
	protected int m_iSKMT_Next = -1;
	protected ref array<vector> m_aSKMT_Waiting = {};

	//------------------------------------------------------------------------------------------------
	override SKM_HidingSpot Take(notnull SCR_ChimeraAIAgent soldier, SKM_EHidePurpose purpose, notnull SKM_Threat threat, vector center)
	{
		if (m_iSKMT_RefuseTakes > 0)
		{
			m_iSKMT_RefuseTakes--;
			return null;
		}

		if (m_bSKMT_NoSpots || m_iSKMT_GiveTakes == 0)
			return null;

		SKM_HidingSpot spot = super.Take(soldier, purpose, threat, center);
		if (spot && m_iSKMT_GiveTakes > 0)
			m_iSKMT_GiveTakes--;

		return spot;
	}

	//------------------------------------------------------------------------------------------------
	override int Count(notnull SCR_ChimeraAIAgent soldier, SKM_EHidePurpose purpose, notnull SKM_Threat threat, vector center, out bool incomplete)
	{
		if (m_bSKMT_NoSpots)
		{
			incomplete = false;
			return 0;
		}

		int found = super.Count(soldier, purpose, threat, center, incomplete);
		if (!m_bSKMT_Loading || found < 0)
			return found;

		// 本体の側と同じく、読み込みを待つ間の結果は、早めに捨てて、探し直させる
		foreach (SKM_HidingSearchResult result : m_aResults)
		{
			result.m_fKeepMs = Math.Min(result.m_fKeepMs, MIN_INTERVAL_MS);
		}

		incomplete = true;
		return Math.Min(found, 1);
	}

	//------------------------------------------------------------------------------------------------
	//! 検索の結果を捨てる。次に呼ばれたときに、間を空けずに、検索し直させる
	void SKMT_DropResults()
	{
		m_aResults.Clear();
	}

	//------------------------------------------------------------------------------------------------
	int SKMT_CountWaiting()
	{
		if (m_aResults.IsEmpty())
			return 0;

		return m_aResults[0].m_aSpots.Count();
	}

	//------------------------------------------------------------------------------------------------
	SKM_HidingSpot SKMT_GetWaiting(int index)
	{
		return m_aResults[0].m_aSpots[index];
	}

	//------------------------------------------------------------------------------------------------
	//! 次に配る場所を、兵士からの近さによらず、決める
	void SKMT_GiveNext(int index)
	{
		m_iSKMT_Next = index;
	}

	//------------------------------------------------------------------------------------------------
	//! 次に呼ばれたときに、検索し直させる
	void SKMT_Expire()
	{
		foreach (SKM_HidingSearchResult result : m_aResults)
		{
			result.m_fKeepMs = 0;
		}
	}

	//------------------------------------------------------------------------------------------------
	override protected int FindNearest(notnull SKM_HidingSearchResult result, vector from)
	{
		if (m_iSKMT_Next < 0)
			return super.FindNearest(result, from);

		int next = m_iSKMT_Next;
		m_iSKMT_Next = -1;
		return next;
	}

	//------------------------------------------------------------------------------------------------
	override protected SKM_HidingSearchResult GetResult(notnull SCR_ChimeraAIAgent soldier, notnull AIPathfindingComponent pathfinding, notnull SKM_HidingBasis basis)
	{
		m_aSKMT_Waiting.Clear();
		RememberWaiting();
		return super.GetResult(soldier, pathfinding, basis);
	}

	//------------------------------------------------------------------------------------------------
	// 呼び出し元のローカル変数に場所を入れると、その変数が持ち続けて、空かなくなる。そのため、別のメソッドで、位置だけを写す
	protected void RememberWaiting()
	{
		for (int i = 0; i < SKMT_CountWaiting(); i++)
		{
			m_aSKMT_Waiting.Insert(m_aResults[0].m_aSpots[i].m_vPos);
		}
	}

	//------------------------------------------------------------------------------------------------
	override protected SKM_HidingSearchResult Search(notnull SCR_ChimeraAIAgent soldier, notnull AIPathfindingComponent pathfinding, notnull SKM_HidingBasis basis, float nowMs)
	{
		m_iSKMT_Waited = m_aSKMT_Waiting.Count();
		m_iSKMT_Stuck = 0;
		foreach (vector pos : m_aSKMT_Waiting)
		{
			if (!SKM_HidingSpot.IsFree(pos))
				m_iSKMT_Stuck++;
		}

		if (basis.m_ePurpose == SKM_EHidePurpose.HIDE)
			m_iSKMT_HideSearches++;
		else
			m_iSKMT_FireSearches++;

		if (m_bSKMT_PauseAtHide && basis.m_ePurpose == SKM_EHidePurpose.HIDE && SKMT_Runner.GetCurrentCase())
			SKMT_Runner.GetCurrentCase().PauseSearch();

		return super.Search(soldier, pathfinding, basis, nowMs);
	}
}
