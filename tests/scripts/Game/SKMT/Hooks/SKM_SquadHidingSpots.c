//! 配る前の検索の結果と、次の検索の時点で、その場所が空いているかを、テストから見る
modded class SKM_SquadHidingSpots
{
	// 最後の検索の前に、配らずに残っていた場所の数と、そのうち、検索の時点で空いていなかった数
	int m_iSKMT_Waited;
	int m_iSKMT_Stuck;
	//! この回数だけ、割り当てを断る
	int m_iSKMT_RefuseTakes;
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

		return super.Take(soldier, purpose, threat, center);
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

		return super.Search(soldier, pathfinding, basis, nowMs);
	}
}
