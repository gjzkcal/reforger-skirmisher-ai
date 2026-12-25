//! 何を条件に探した場所か
class SKM_HidingBasis : Managed
{
	SKM_EHidePurpose m_ePurpose;
	ref SKM_Threat m_Threat;
	vector m_vCenter;

	//------------------------------------------------------------------------------------------------
	void SKM_HidingBasis(SKM_EHidePurpose purpose, notnull SKM_Threat threat, vector center)
	{
		m_ePurpose = purpose;
		m_Threat = threat;
		m_vCenter = center;
	}

	//------------------------------------------------------------------------------------------------
	//! 探し直さなくてよいほど、同じ条件か
	bool IsSame(notnull SKM_HidingBasis other, float toleranceM)
	{
		if (!IsSameGoal(other, toleranceM) || !m_Threat.IsSamePlace(other.m_Threat, toleranceM))
			return false;

		// 撃つ位置は、主な敵への射線だけを調べている
		return m_ePurpose == SKM_EHidePurpose.HIDE || m_Threat.IsSameMain(other.m_Threat, toleranceM);
	}

	//------------------------------------------------------------------------------------------------
	//! 敵のほかは、同じ条件か
	bool IsSameGoal(notnull SKM_HidingBasis other, float toleranceM)
	{
		return m_ePurpose == other.m_ePurpose && vector.DistanceXZ(m_vCenter, other.m_vCenter) <= toleranceM;
	}
}

//! 兵士に割り当てた場所
class SKM_TakenSpot : Managed
{
	ref SKM_HidingSpot m_Spot;
	ref SKM_HidingBasis m_Basis;
	// m_Basis の条件で、目的に合うと、最後に確かめた時刻
	float m_fFitMs;
	// 最後に調べ直した時刻と、その結果
	float m_fCheckedMs = -1;
	bool m_bFits = true;
}

//! 1回の検索の結果
class SKM_HidingSearchResult : Managed
{
	ref SKM_HidingBasis m_Basis;
	float m_fMs;
	float m_fKeepMs;
	bool m_bIncomplete;
	ref array<ref SKM_HidingSpot> m_aSpots = {};
}

//! 分隊の兵士に、身を隠せる場所を割り当てる。分隊ごとに1つ持つ。
//! 検索は、兵士ごとではなく、分隊でまとめて行い、結果を数秒間使い回す。見つけた場所は、配るまでの間も押さえておくので、
//! ほかの分隊には取られない。本体の兵士に取られないのは、本体の遮蔽物だけ。木、茂み、建物の陰は、本体に占有の仕組みがない
class SKM_SquadHidingSpots
{
	protected static const float KEEP_RESULT_MS = 5000;
	// 敵か分隊が大きく動いたら、結果が古くなる前でも、検索し直す。ただし、車両の敵などで、毎回検索しないように、間を空ける
	protected static const float MOVED_M = 10;
	protected static const float MIN_INTERVAL_MS = 2000;
	protected static const int PRUNE_INTERVAL_MS = 2000;
	// 分隊の全員に1つずつ配り、少し余る数だけ探す。多く押さえると、近くのほかの分隊と、別の目的の検索が、場所を見つけられない
	protected static const int SPARE_SPOTS = 2;
	static const int MAX_SPOTS = 12;

	// 最後に検索した時刻。すべての分隊で共有する
	protected static float s_fLastSearchMs = -1;
	// 割り当てた場所の調べ直し。場所が1人ずつ違うので、検索と違って、分隊でまとめられない。1回は、多いと 200本ほどの線を引く。
	// 分隊の全員が同時に呼びうるので、1フレームの数を限る。1つの分隊が、同じフレームに全員分を呼んでも、足りる数にする。
	// 足りないと、いつも後に呼ばれる兵士の場所が、調べ直されない。使い回す結果から配る前の確かめも、同じ数に入れる。その分で
	// 足りなくなった兵士は、次に呼ばれたときに調べる。先に調べた兵士は、2秒の間、数を使わない
	protected static const int CHECKS_PER_FRAME = 12;
	protected static float s_fLastCheckMs = -1;
	protected static int s_iChecksInFrame;

	protected SCR_AIGroupUtilityComponent m_Utility;
	protected ref array<ref SKM_HidingSearchResult> m_aResults = {};
	protected ref map<AIAgent, ref SKM_TakenSpot> m_mTaken = new map<AIAgent, ref SKM_TakenSpot>();
	protected bool m_bPruneScheduled;
	protected int m_iSearches;

	//------------------------------------------------------------------------------------------------
	void SKM_SquadHidingSpots(notnull SCR_AIGroupUtilityComponent utility)
	{
		m_Utility = utility;
	}

	//------------------------------------------------------------------------------------------------
	void ~SKM_SquadHidingSpots()
	{
		if (m_bPruneScheduled && GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Prune);
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士に、いちばん近い場所を割り当てる。目的と center が、割り当てたときとほぼ同じなら、そこがまだ目的に合う間は
	//! (隠れられる。HIDE_AND_FIRE では、撃つ位置から撃てることも)、同じ場所を返す。呼ぶたびに、場所の間を行き来させないため。
	//! 合うかは、1人につき2秒に1回、調べ直す。その間は、前の判断のままにする。
	//! 前に割り当てた場所は、新しい場所が見つかったときに、手放す。
	//! 場所が見つからないときと、検索か、配る前の確かめを、次の機会に回したときは null。そのときは、前に割り当てた場所を、そのまま持つ。
	//! 平時の分隊と、休止している兵士も null。その場所は、数秒のうちに手放す
	//! \param center この周りを探す。分隊でまとめて検索するので、兵士ごとの位置ではなく、分隊の位置や、次の移動先を渡す
	SKM_HidingSpot Take(notnull SCR_ChimeraAIAgent soldier, SKM_EHidePurpose purpose, notnull SKM_Threat threat, vector center)
	{
		AIPathfindingComponent pathfinding = FindPathfinding(soldier);
		if (!pathfinding)
			return null;

		IEntity body = soldier.GetControlledEntity();

		SKM_HidingBasis basis = new SKM_HidingBasis(purpose, threat, center);
		SKM_TakenSpot current = m_mTaken.Get(soldier);
		if (current && KeepsSpot(current, basis, pathfinding))
			return current.m_Spot;

		SKM_HidingSearchResult result = GetResult(pathfinding, basis);
		if (!result)
			return null;

		int nearest = FindNearest(result, body.GetOrigin());
		if (nearest < 0)
			return null;

		SKM_TakenSpot taken = new SKM_TakenSpot();
		taken.m_Basis = result.m_Basis;
		taken.m_fFitMs = result.m_fMs;
		// 結果を使い回している間に、敵が数メートル動いて、陰の裏が見えるようになっていることがある
		float nowMs = GetGame().GetWorld().GetWorldTime();
		if (nowMs - result.m_fMs >= MIN_INTERVAL_MS)
		{
			if (!CountCheck(nowMs))
				return null;

			if (StillFits(result.m_aSpots[nearest], basis, pathfinding))
			{
				taken.m_Basis = new SKM_HidingBasis(purpose, threat, result.m_Basis.m_vCenter);
				taken.m_fFitMs = nowMs;
			}
			else
			{
				// 残りの場所も、同じく見えている見込みが高い。1つずつ調べずに、探し直す
				result.m_fKeepMs = MIN_INTERVAL_MS;
				// 変数が前の結果を持ったままだと、押さえていた場所が、次の検索の間も空かない
				result = null;
				result = GetResult(pathfinding, basis);
				if (!result)
					return null;

				nearest = FindNearest(result, body.GetOrigin());
				if (nearest < 0)
					return null;

				taken.m_Basis = result.m_Basis;
				taken.m_fFitMs = result.m_fMs;
			}
		}

		taken.m_Spot = result.m_aSpots[nearest];
		m_mTaken.Set(soldier, taken);
		result.m_aSpots.Remove(nearest);
		// 配り切った結果を使い回すと、その間に空いた場所があっても、だれも受け取れない
		if (result.m_aSpots.IsEmpty())
			result.m_fKeepMs = MIN_INTERVAL_MS;

		return taken.m_Spot;
	}

	//------------------------------------------------------------------------------------------------
	//! その条件で見つかる場所の数。割り当てはしないので、行き先を選ぶのに使う。続けて Take を呼べば、同じ結果から割り当てる。
	//! 検索を次の機会に回したときと、平時の分隊、休止している兵士では、負の値
	//! \param incomplete 歩ける場所のデータを読み込んでいる途中で、少し後に探し直すと、増えるかもしれない
	int Count(notnull SCR_ChimeraAIAgent soldier, SKM_EHidePurpose purpose, notnull SKM_Threat threat, vector center, out bool incomplete)
	{
		incomplete = false;
		AIPathfindingComponent pathfinding = FindPathfinding(soldier);
		if (!pathfinding)
			return -1;

		SKM_HidingSearchResult result = GetResult(pathfinding, new SKM_HidingBasis(purpose, threat, center));
		if (!result)
			return -1;

		incomplete = result.m_bIncomplete;
		return result.m_aSpots.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! 検索に使う、兵士の経路探索。検索してはいけない兵士なら null
	protected AIPathfindingComponent FindPathfinding(notnull SCR_ChimeraAIAgent soldier)
	{
		IEntity body = soldier.GetControlledEntity();
		if (!body || !MaySearch(soldier))
			return null;

		return AIPathfindingComponent.Cast(body.FindComponent(AIPathfindingComponent));
	}

	//------------------------------------------------------------------------------------------------
	//! from にいちばん近い場所の番号。1つもなければ -1
	protected int FindNearest(notnull SKM_HidingSearchResult result, vector from)
	{
		int nearest = -1;
		float nearestSq = float.MAX;
		foreach (int i, SKM_HidingSpot spot : result.m_aSpots)
		{
			float distanceSq = vector.DistanceSq(spot.m_vPos, from);
			if (distanceSq < nearestSq)
			{
				nearest = i;
				nearestSq = distanceSq;
			}
		}

		return nearest;
	}

	//------------------------------------------------------------------------------------------------
	//! 敵が動いても、今の場所でまだ隠れられるなら、移らせない。移る間は、姿を見せるため
	protected bool KeepsSpot(notnull SKM_TakenSpot current, notnull SKM_HidingBasis basis, notnull AIPathfindingComponent pathfinding)
	{
		if (!current.m_Basis.IsSameGoal(basis, MOVED_M))
			return false;

		// 敵がほとんど動いていなくても、確かめたばかりでなければ、調べ直す。近くの敵は、数メートル動くだけで、陰の裏が見える。
		// 遮っていた車両が走り去ることも、塀が壊れることもある
		float nowMs = GetGame().GetWorld().GetWorldTime();
		if (nowMs - current.m_fFitMs < MIN_INTERVAL_MS && current.m_Basis.IsSame(basis, MOVED_M))
			return true;

		if (current.m_fCheckedMs >= 0 && nowMs - current.m_fCheckedMs < MIN_INTERVAL_MS)
			return current.m_bFits;

		if (!CountCheck(nowMs))
			return current.m_bFits;

		current.m_fCheckedMs = nowMs;
		current.m_bFits = StillFits(current.m_Spot, basis, pathfinding);
		// 中心は、割り当てたときのままにする。敵と一緒に改めると、分隊が少しずつ離れていっても、同じ場所を持ち続ける
		if (current.m_bFits)
		{
			current.m_Basis = new SKM_HidingBasis(basis.m_ePurpose, basis.m_Threat, current.m_Basis.m_vCenter);
			current.m_fFitMs = nowMs;
		}

		return current.m_bFits;
	}

	//------------------------------------------------------------------------------------------------
	//! このフレームで、もう1か所を調べ直してよいか。よければ、数に入れる
	protected static bool CountCheck(float nowMs)
	{
		if (nowMs != s_fLastCheckMs)
			s_iChecksInFrame = 0;

		if (s_iChecksInFrame >= CHECKS_PER_FRAME)
			return false;

		s_fLastCheckMs = nowMs;
		s_iChecksInFrame++;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool StillFits(notnull SKM_HidingSpot spot, notnull SKM_HidingBasis basis, notnull AIPathfindingComponent pathfinding)
	{
		SKM_HidingSpotSearch search = new SKM_HidingSpotSearch(basis.m_ePurpose, basis.m_Threat, basis.m_vCenter, pathfinding);
		return search.StillFits(spot);
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士に割り当てている場所。なければ null
	SKM_HidingSpot GetTaken(notnull AIAgent soldier)
	{
		SKM_TakenSpot taken = m_mTaken.Get(soldier);
		if (!taken)
			return null;

		return taken.m_Spot;
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士が、割り当てた場所を使い終わった
	void Release(notnull AIAgent soldier)
	{
		m_mTaken.Remove(soldier);
	}

	//------------------------------------------------------------------------------------------------
	//! 検索した回数。テストの判定に使う
	int GetSearchCount()
	{
		return m_iSearches;
	}

	//------------------------------------------------------------------------------------------------
	protected bool MaySearch(notnull SCR_ChimeraAIAgent soldier)
	{
		return Replication.IsServer() && m_Utility && m_Utility.SKM_GetState().GetStage() > SKM_EAlertStage.CALM && soldier.GetLOD() < AIAgent.GetMaxLOD();
	}

	//------------------------------------------------------------------------------------------------
	//! 使い回せる結果か、新しく検索した結果。今は検索できないときは null
	protected SKM_HidingSearchResult GetResult(notnull AIPathfindingComponent pathfinding, notnull SKM_HidingBasis basis)
	{
		float nowMs = GetGame().GetWorld().GetWorldTime();
		for (int i = m_aResults.Count() - 1; i >= 0; i--)
		{
			SKM_HidingSearchResult known = m_aResults[i];
			if (known.m_Basis.m_ePurpose != basis.m_ePurpose)
				continue;

			float ageMs = nowMs - known.m_fMs;
			if (ageMs < known.m_fKeepMs && known.m_Basis.IsSame(basis, MOVED_M))
				return known;

			if (ageMs < MIN_INTERVAL_MS)
				return null;

			if (nowMs == s_fLastSearchMs)
				return null;

			// 前の結果で押さえていた場所も、次の検索で、また見つかるように、先に手放す。このフレームで検索できないときは、
			// 手放さない。ほかの分隊に、先に取られる
			m_aResults.Remove(i);
		}

		// 1回に数ミリ秒かかる。戦闘が始まると、いくつもの分隊が同時に探し始めるので、1フレームに1回だけにする
		if (nowMs == s_fLastSearchMs)
			return null;

		s_fLastSearchMs = nowMs;
		return Search(pathfinding, basis, nowMs);
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_HidingSearchResult Search(notnull AIPathfindingComponent pathfinding, notnull SKM_HidingBasis basis, float nowMs)
	{
		SKM_HidingSearchResult result = new SKM_HidingSearchResult();
		result.m_Basis = basis;
		result.m_fMs = nowMs;
		SKM_HidingSpotSearch search = new SKM_HidingSpotSearch(basis.m_ePurpose, basis.m_Threat, basis.m_vCenter, pathfinding);
		search.Run(Math.Min(m_Utility.m_Owner.GetAgentsCount() + SPARE_SPOTS, MAX_SPOTS), result.m_aSpots);
		result.m_bIncomplete = search.IsIncomplete();
		// 歩ける場所のデータの読み込みを待っている間は、早めに探し直す
		result.m_fKeepMs = KEEP_RESULT_MS;
		if (search.IsIncomplete())
			result.m_fKeepMs = MIN_INTERVAL_MS;

		m_aResults.Insert(result);
		m_iSearches++;
		SchedulePrune();
		SKM_Log.Line(string.Format("HIDING,SEARCH,%1,found=%2,cut=%3,squad=%4", typename.EnumToString(SKM_EHidePurpose, basis.m_ePurpose), result.m_aSpots.Count(), search.IsCut(), m_Utility.m_Owner));
		return result;
	}

	//------------------------------------------------------------------------------------------------
	// 分隊の行動の更新に乗せると、分隊が休止したときに止まり、押さえた場所が、使えないまま残る。そのため、ゲームのキューで動かす。
	// 押さえている場所がない間は、動かさない。休止した兵士の場所も手放すので、休止した分隊では、数秒で止まる
	protected void SchedulePrune()
	{
		if (m_bPruneScheduled)
			return;

		m_bPruneScheduled = true;
		GetGame().GetCallqueue().CallLater(Prune, PRUNE_INTERVAL_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	//! 古くなった検索の結果と、倒れた兵士 (意識のない兵士を含む)、分隊を離れた兵士、休止した兵士、平時に戻った分隊の場所を、手放す
	protected void Prune()
	{
		float nowMs = GetGame().GetWorld().GetWorldTime();
		for (int i = m_aResults.Count() - 1; i >= 0; i--)
		{
			if (nowMs - m_aResults[i].m_fMs >= m_aResults[i].m_fKeepMs)
				m_aResults.Remove(i);
		}

		for (int j = m_mTaken.Count() - 1; j >= 0; j--)
		{
			if (!IsInUse(m_mTaken.GetKey(j)))
				m_mTaken.RemoveElement(j);
		}

		if (!m_aResults.IsEmpty() || !m_mTaken.IsEmpty())
			return;

		m_bPruneScheduled = false;
		GetGame().GetCallqueue().Remove(Prune);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsInUse(AIAgent soldier)
	{
		if (!soldier || !m_Utility || soldier.GetParentGroup() != m_Utility.m_Owner || soldier.GetLOD() >= AIAgent.GetMaxLOD())
			return false;

		if (m_Utility.SKM_GetState().GetStage() == SKM_EAlertStage.CALM)
			return false;

		IEntity body = soldier.GetControlledEntity();
		return body && SCR_AIDamageHandling.IsConscious(body);
	}
}
