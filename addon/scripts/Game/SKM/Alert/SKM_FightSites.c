//! 最近、戦闘が起きた場所の1つ
class SKM_FightSite
{
	Faction m_Faction;	//!< そこで交戦した分隊の陣営
	vector m_vPos;
	float m_fLastMs;	//!< 最後に、そこでの交戦が確かめられた時刻
	SCR_AIGroupUtilityComponent m_Reporter;	//!< 最後に、そこで交戦した分隊。分隊が消えると null
}

//! 最近、戦闘が起きた場所の記録。交戦している分隊が、自分の位置を書き、戦闘の場所へ向かう味方の分隊が読む。
//! 書くのは、交戦した分隊の位置で、敵の位置ではない。味方が知っていてよいのは、「あの分隊が、あそこで戦っている」まで
class SKM_FightSites
{
	// これより近い報告は、同じ戦闘として、1つの記録にまとめる。戦闘の間、分隊が少し動くたびに、記録が増えないようにする。
	// 位置は、新しい報告のものに置き換える。最初の位置のままにすると、動きながら戦う分隊の、今いる場所からずれていく
	protected static const float MERGE_M = 100;

	protected static ref array<ref SKM_FightSite> s_aSites;

	//------------------------------------------------------------------------------------------------
	static void Report(notnull Faction faction, notnull SCR_AIGroupUtilityComponent reporter, vector pos, float nowMs)
	{
		if (!s_aSites)
			s_aSites = {};

		Prune(nowMs);
		foreach (SKM_FightSite site : s_aSites)
		{
			if (site.m_Faction == faction && vector.DistanceXZ(site.m_vPos, pos) <= MERGE_M)
			{
				site.m_vPos = pos;
				site.m_fLastMs = nowMs;
				site.m_Reporter = reporter;
				return;
			}
		}

		SKM_FightSite added = new SKM_FightSite();
		added.m_Faction = faction;
		added.m_vPos = pos;
		added.m_fLastMs = nowMs;
		added.m_Reporter = reporter;
		s_aSites.Insert(added);
	}

	//------------------------------------------------------------------------------------------------
	//! pos から radiusM 以内にある、faction の味方の戦闘の場所を、outSites に入れる
	static void FindNear(notnull Faction faction, vector pos, float radiusM, float nowMs, notnull array<SKM_FightSite> outSites)
	{
		outSites.Clear();
		if (!s_aSites || s_aSites.IsEmpty())
			return;

		Prune(nowMs);
		foreach (SKM_FightSite site : s_aSites)
		{
			if (!site.m_Faction || vector.DistanceXZ(site.m_vPos, pos) > radiusM)
				continue;

			// 味方かどうかは、記録を読む側の陣営から見て決める。本体は、片方向だけの友好関係を作れる
			// (SCR_FactionManager.SetFactionFriendlyOneWay。1.9.0.37、2026-12-03 に、本体のスクリプトで確かめた)
			if (site.m_Faction != faction && !faction.IsFactionFriendly(site.m_Faction))
				continue;

			outSites.Insert(site);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 残す時間の中の記録が、1つでもあるか
	static bool HasAny(float nowMs)
	{
		if (!s_aSites || s_aSites.IsEmpty())
			return false;

		Prune(nowMs);
		return !s_aSites.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	//! 記録を、すべて消す。ミッションの開始時に呼ぶ。記録は、静的な変数に持つので、同じプロセスで、ミッションをやり直すと、
	//! 前の回の記録が残る
	static void Clear()
	{
		if (s_aSites)
			s_aSites.Clear();
	}

	//------------------------------------------------------------------------------------------------
	protected static void Prune(float nowMs)
	{
		for (int i = s_aSites.Count() - 1; i >= 0; i--)
		{
			SKM_FightSite site = s_aSites[i];
			// 時刻が今より先の記録は、ミッションをやり直す前のもの (時刻は、ミッションごとに 0 から数え直される)
			if (nowMs - site.m_fLastMs >= SKM_AlertTuning.s_iFightSiteKeepMs || site.m_fLastMs > nowMs)
				s_aSites.Remove(i);
		}
	}
}
