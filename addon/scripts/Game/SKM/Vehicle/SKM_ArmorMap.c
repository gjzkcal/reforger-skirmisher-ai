//! ある車種を、8つの向きから撃ったときに、部品へ届くまでの装甲。車種ごとに1つ作り、同じ車種で使い回す
class SKM_ArmorMap
{
	static const int SIDES = 8;

	// 狙いのずれが 1 m ほどあるので、これより細かく測っても、狙い分けられない
	protected static const float ACROSS_STEP_M = 0.4;
	protected static const float UP_STEP_M = 0.3;
	protected static const float OUTSIDE_M = 1;
	// 測る間隔より細かいずれは、見分けられない
	protected static const float MIN_SPREAD_M = 0.3;
	// 続けて試す場所が、同じ所に固まらないようにする
	protected static const float APART_M = 0.5;

	protected ref array<ref array<ref SKM_ArmorHit>> m_aSides = {};
	protected ref SKM_ArmorLine m_Line = new SKM_ArmorLine();
	protected bool m_bReadable;
	protected bool m_bReady;
	protected int m_iColumn;
	protected int m_iRow;

	//------------------------------------------------------------------------------------------------
	void SKM_ArmorMap()
	{
		m_aSides.Insert({});
	}

	//------------------------------------------------------------------------------------------------
	//! すべての向きを測り終えたか
	bool IsReady()
	{
		return m_bReady;
	}

	//------------------------------------------------------------------------------------------------
	//! 装甲も部品も読めたか。読めない車両では、場所を選べない
	bool IsUsable()
	{
		if (!m_bReady || !m_bReadable)
			return false;

		foreach (array<ref SKM_ArmorHit> hits : m_aSides)
		{
			if (!hits.IsEmpty())
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! \param lines 引く線の数
	void Measure(notnull IEntity vehicle, int lines)
	{
		vector mins, maxs;
		vehicle.GetBounds(mins, maxs);
		vector center = (mins + maxs) * 0.5;
		vector half = (maxs - mins) * 0.5;
		while (lines > 0 && !m_bReady)
		{
			vector away = GetSideDirection(m_aSides.Count() - 1);
			vector across = Vector(away[2], 0, -away[0]);
			float reach = half[0] * Math.AbsFloat(away[0]) + half[2] * Math.AbsFloat(away[2]) + OUTSIDE_M;
			float width = half[0] * Math.AbsFloat(across[0]) + half[2] * Math.AbsFloat(across[2]);
			vector at = center + across * (m_iColumn * ACROSS_STEP_M - width);
			at[1] = mins[1] + m_iRow * UP_STEP_M;
			m_Line.Trace(vehicle.CoordToParent(at + away * reach), vehicle.CoordToParent(at - away * reach), vehicle);
			m_bReadable = m_bReadable || m_Line.m_bReadable;
			foreach (SKM_ArmorHit hit : m_Line.m_aHits)
			{
				m_aSides[m_aSides.Count() - 1].Insert(hit);
			}

			lines--;
			Advance(width * 2, maxs[1] - mins[1]);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Advance(float width, float height)
	{
		m_iColumn++;
		if (m_iColumn * ACROSS_STEP_M <= width)
			return;

		m_iColumn = 0;
		m_iRow++;
		if (m_iRow * UP_STEP_M <= height)
			return;

		m_iRow = 0;
		if (m_aSides.Count() == SIDES)
			m_bReady = true;
		else
			m_aSides.Insert({});
	}

	//------------------------------------------------------------------------------------------------
	//! 車両から見た、撃つ側の向き
	protected static vector GetSideDirection(int side)
	{
		float yaw = side * Math.PI2 / SIDES;
		return Vector(Math.Sin(yaw), 0, Math.Cos(yaw));
	}

	//------------------------------------------------------------------------------------------------
	static int GetSide(vector shooterLocal)
	{
		int side = Math.Round(Math.Atan2(shooterLocal[0], shooterLocal[2]) * SIDES / Math.PI2);
		return (side + SIDES) % SIDES;
	}

	//------------------------------------------------------------------------------------------------
	//! 狙いがずれることも見込んで、壊したい部品か砲手の席に当たりやすい場所から選ぶ。ずれを見込まず、いちばん壊したい部品だけを見ると、
	//! 車体の端を狙い、外れる弾が増えた (1.9.0.42、2026-12-30)
	//! \param open GetOpen で得たもの
	//! \param shooterLocal 車両から見た、撃つ側の位置
	//! \param spread 狙いのずれの標準偏差 (m)
	static void GetSpots(notnull array<SKM_ArmorHit> open, vector shooterLocal, float spread, int maxSpots, notnull array<SKM_ArmorHit> outSpots)
	{
		outSpots.Clear();
		array<float> scores = {};
		foreach (SKM_ArmorHit hit : open)
		{
			scores.Insert(GetValue(hit.m_vLocal, shooterLocal, spread, open));
		}

		while (outSpots.Count() < maxSpots)
		{
			int best = -1;
			foreach (int i, float score : scores)
			{
				if (score > 0 && (best < 0 || score > scores[best]))
					best = i;
			}

			if (best < 0)
				return;

			outSpots.Insert(open[best]);
			vector spot = open[best].m_vLocal;
			foreach (int i, SKM_ArmorHit hit : open)
			{
				// 部品は、遮られていても候補に残っている。そのそばの、見えている席まで落とさない
				bool isSeatByPart = hit.m_ePart == SKM_EVehiclePart.GUNNER && open[best].m_ePart != SKM_EVehiclePart.GUNNER;
				if (!isSeatByPart && vector.Distance(hit.m_vLocal, spot) < APART_M)
					scores[i] = 0;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 撃つ側から見て、装甲を抜けて部品に届く所
	//! \param broken もう壊れた部品の名前。表は車種ごとなので、車両ごとの壊れ具合は、使うときに受け取る
	void GetOpen(vector shooterLocal, notnull SKM_ShellPower power, notnull set<string> broken, notnull array<SKM_ArmorHit> outOpen)
	{
		outOpen.Clear();
		foreach (SKM_ArmorHit hit : m_aSides[GetSide(shooterLocal)])
		{
			if (!broken.Contains(hit.m_sZone) && IsFirst(hit, broken) && power.Pierces(hit.m_fKinetic, hit.m_fChemical))
				outOpen.Insert(hit);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 線の上で、まだ壊れていない同じ種類の部品のうち、いちばん手前か
	protected static bool IsFirst(notnull SKM_ArmorHit hit, notnull set<string> broken)
	{
		foreach (string zone : hit.m_aBefore)
		{
			if (!broken.Contains(zone))
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 車両から見た aimLocal を狙ったときの、壊したい部品か砲手の席への当たりやすさ
	static float GetValue(vector aimLocal, vector shooterLocal, float spread, notnull array<SKM_ArmorHit> open)
	{
		vector across = Vector(shooterLocal[2], 0, -shooterLocal[0]).Normalized();
		float variance = Math.Pow(Math.Max(spread, MIN_SPREAD_M), 2);
		float score;
		foreach (SKM_ArmorHit hit : open)
		{
			vector apart = hit.m_vLocal - aimLocal;
			float side = vector.Dot(apart, across);
			score += GetWeight(hit.m_ePart) * Math.Pow(Math.E, -(side * side + apart[1] * apart[1]) / (2 * variance));
		}

		return score;
	}

	//------------------------------------------------------------------------------------------------
	// 弾薬に当てると、ほとんどの弾で車両ごと壊れた。燃料と機関部は、当てても壊れるまでに時間がかかり、その間も砲手が撃ち返す。
	// 砲手を燃料と機関部より軽くすると、軽い装甲車両の機関部を撃ち続けて、本体の点を狙うより、砲手が長く残った (1.9.0.42、2026-12-30)
	protected static float GetWeight(SKM_EVehiclePart part)
	{
		switch (part)
		{
			case SKM_EVehiclePart.AMMO: return 12;
			case SKM_EVehiclePart.GUNNER: return 3;
			case SKM_EVehiclePart.FUEL: return 1.5;
			case SKM_EVehiclePart.ENGINE: return 1;
		}

		return 0;
	}
}
