//! 検索の中の部品を、1つずつ確かめるための窓口
class SKMT_HidingSpotSearch : SKM_HidingSpotSearch
{
	//! 調べる順に、この数までの候補を、見えることにする
	int m_iRejected;
	//! すべての線を引いたうえで、どの候補も、見えることにする。いちばん時間のかかる場合を測る
	bool m_bRejectAll;
	//! どこからでも、射線が通ることにする
	bool m_bAlwaysFires;
	int m_iTried;

	//------------------------------------------------------------------------------------------------
	override protected bool FindHideStance(vector pos, bool withSides, out ECharacterStance stance)
	{
		m_iTried++;
		if (m_iTried <= m_iRejected)
		{
			// 実際に見える候補も、最初の数本の線で分かる
			IsClear(m_Threat.GetEye(), pos);
			return false;
		}

		return super.FindHideStance(pos, withSides, stance) && !m_bRejectAll;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool CanFireFrom(vector pos)
	{
		return m_bAlwaysFires || super.CanFireFrom(pos);
	}

	//------------------------------------------------------------------------------------------------
	//! from から to への、塀を調べる高さの線を遮る物の種類を、ログに残す
	void LogObstacle(vector from, vector to)
	{
		m_Trace.LayerMask = EPhysicsLayerDefs.Static;
		bool clear = IsLineClear(from + Vector(0, BARRIER_HEIGHT_M, 0), to + Vector(0, BARRIER_HEIGHT_M, 0));
		m_Trace.LayerMask = BLOCKING_LAYERS;
		string kind = "none";
		if (!clear && m_Trace.TraceEnt)
			kind = m_Trace.TraceEnt.ClassName();

		SKMT_Log.Line(string.Format("OBSTACLE,clear=%1,class=%2,building=%3", clear, kind, !clear && IsBuilding(m_Trace.TraceEnt)));
	}

	//------------------------------------------------------------------------------------------------
	int GetLines()
	{
		return m_iLines;
	}

	//------------------------------------------------------------------------------------------------
	//! 敵が左右に動いた分は見ずに、伏せれば隠れるか
	bool IsHidden(vector pos)
	{
		ECharacterStance stance;
		return super.FindHideStance(pos, false, stance);
	}

	//------------------------------------------------------------------------------------------------
	//! 敵の目から point へ引いた線が、何かに遮られるか
	bool IsPointHidden(vector point)
	{
		return !IsClear(m_Threat.GetEye(), point);
	}

	//------------------------------------------------------------------------------------------------
	bool FindFloor(vector pos)
	{
		vector floorPos;
		return SnapToFloor(pos, floorPos);
	}

	//------------------------------------------------------------------------------------------------
	//! 本体の遮蔽物の検索が、この場所を返すか。返すなら、だれも占有していない
	bool ReturnsCover(vector pos)
	{
		array<ref SKM_HidingCandidate> candidates = {};
		AddCovers(candidates);
		foreach (SKM_HidingCandidate candidate : candidates)
		{
			if (vector.DistanceXZ(candidate.m_vPos, pos) < 0.1)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 建物の、敵から見て左右の両方の端のすぐ内側に、撃つための候補ができるか
	bool HasBothCorners(notnull IEntity building)
	{
		vector mins, maxs;
		building.GetBounds(mins, maxs);
		vector away = AwayFromThreat(building.CoordToParent((mins + maxs) * 0.5));
		vector side = Vector(-away[2], 0, away[0]);
		return HasCorner(building, mins, maxs, away, side) && HasCorner(building, mins, maxs, away, -side);
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasCorner(notnull IEntity building, vector mins, vector maxs, vector away, vector side)
	{
		array<ref SKM_HidingCandidate> candidates = {};
		AddCorner(candidates, building, mins, maxs, away, side);
		if (candidates.Count() != 1)
			return false;

		// 建物の向きと敵の向きがほぼ同じときは、手前の角が、横に 0.25 m ほど出ていても、奥の角を使う
		vector fromCenter = candidates[0].m_vPos - building.CoordToParent((mins + maxs) * 0.5);
		if (Math.AbsFloat(HalfExtent(building, mins, maxs, side) - vector.Dot(fromCenter, side) - BUILDING_CORNER_M) >= 0.3)
			return false;

		// 候補が建物の外にあり、敵との間に建物がある
		vector pos = building.CoordToLocal(candidates[0].m_vPos);
		if (pos[0] > mins[0] && pos[0] < maxs[0] && pos[2] > mins[2] && pos[2] < maxs[2])
			return false;

		vector towards = building.VectorToLocal(-away);
		for (float distanceM = 0.1; distanceM < 60; distanceM += 0.1)
		{
			vector between = pos + towards * distanceM;
			if (between[0] > mins[0] && between[0] < maxs[0] && between[2] > mins[2] && between[2] < maxs[2])
				return true;
		}

		return false;
	}
}
