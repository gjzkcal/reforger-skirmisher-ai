//! 区切って移動する分隊の、目的地までの道筋。本体が、隊形の先頭の兵士のために計算したものを写して使う。
//! まっすぐ向かうと、海や、渡れない川、建物に突き当たる
class SKM_BoundRoute : Managed
{
	// 道筋の終わりが、これより目的地から離れていれば、別の移動のものとみなす
	protected static const float END_TOLERANCE_M = 30;

	protected ref array<vector> m_aPoints = {};

	//------------------------------------------------------------------------------------------------
	//! \return 目的地までの道筋を、写せたか
	bool Capture(notnull AIAgent agent, vector destination)
	{
		AIBaseMovementComponent movement = agent.GetMovementComponent();
		if (!movement)
			return false;

		m_aPoints.Clear();
		movement.GetCurrentPath(m_aPoints);
		return m_aPoints.Count() >= 2 && vector.DistanceXZ(m_aPoints[m_aPoints.Count() - 1], destination) <= END_TOLERANCE_M;
	}

	//------------------------------------------------------------------------------------------------
	//! pos にいちばん近い所から、道筋に沿って aheadM 進んだ点と、そこでの向き
	//! \return pos にいちばん近い所から、終わりまでの長さ
	float Advance(vector pos, float aheadM, out vector point, out vector direction)
	{
		int nearestLeg;
		vector nearest = m_aPoints[0];
		float nearestM = float.MAX;
		for (int i = 0; i < m_aPoints.Count() - 1; i++)
		{
			vector candidate = NearestOn(m_aPoints[i], m_aPoints[i + 1], pos);
			float distanceM = vector.DistanceXZ(candidate, pos);
			if (distanceM > nearestM)
				continue;

			nearestM = distanceM;
			nearest = candidate;
			nearestLeg = i;
		}

		point = m_aPoints[m_aPoints.Count() - 1];
		float leftM = aheadM;
		float totalM;
		bool found;
		vector from = nearest;
		for (int j = nearestLeg + 1; j < m_aPoints.Count(); j++)
		{
			float legM = vector.DistanceXZ(from, m_aPoints[j]);
			totalM += legM;
			if (!found && legM > 0.1)
			{
				direction = m_aPoints[j] - from;
				direction[1] = 0;
				direction.Normalize();
				if (legM >= leftM)
				{
					point = vector.Lerp(from, m_aPoints[j], leftM / legM);
					found = true;
				}

				leftM -= legM;
			}

			from = m_aPoints[j];
		}

		return totalM;
	}

	//------------------------------------------------------------------------------------------------
	//! 道筋の上の、終わりまでの長さが remainingM の点
	vector PointBeforeEnd(float remainingM)
	{
		float leftM = remainingM;
		for (int i = m_aPoints.Count() - 1; i > 0; i--)
		{
			float legM = vector.DistanceXZ(m_aPoints[i], m_aPoints[i - 1]);
			if (legM > 0.1 && legM >= leftM)
				return vector.Lerp(m_aPoints[i], m_aPoints[i - 1], leftM / legM);

			leftM -= legM;
		}

		return m_aPoints[0];
	}

	//------------------------------------------------------------------------------------------------
	protected vector NearestOn(vector from, vector to, vector pos)
	{
		vector leg = to - from;
		leg[1] = 0;
		vector offset = pos - from;
		offset[1] = 0;
		float lengthSq = leg.LengthSq();
		if (lengthSq < 0.01)
			return from;

		return vector.Lerp(from, to, Math.Clamp(vector.Dot(offset, leg) / lengthSq, 0, 1));
	}

	//------------------------------------------------------------------------------------------------
	int GetCount()
	{
		return m_aPoints.Count();
	}
}
