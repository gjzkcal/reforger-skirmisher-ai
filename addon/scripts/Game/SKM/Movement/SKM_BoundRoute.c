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
	float GetLengthM()
	{
		float totalM;
		for (int i = 0; i < m_aPoints.Count() - 1; i++)
		{
			totalM += vector.DistanceXZ(m_aPoints[i], m_aPoints[i + 1]);
		}

		return totalM;
	}

	//------------------------------------------------------------------------------------------------
	//! 道筋の fromM から toM までの間で、pos にいちばん近い所。道筋の始まりからの長さで返す。
	//! 間を限るのは、橋への回り道などで、道筋が折り返して戻ってくると、先の区間のほうが近いことがあるため
	float FindAlong(vector pos, float fromM = 0, float toM = float.MAX)
	{
		float bestM = Math.Max(fromM, 0);
		float nearestM = float.MAX;
		float startM;
		for (int i = 0; i < m_aPoints.Count() - 1; i++)
		{
			float legM = vector.DistanceXZ(m_aPoints[i], m_aPoints[i + 1]);
			float endM = startM + legM;
			if (legM > 0.1 && endM >= fromM && startM <= toM)
			{
				vector leg = m_aPoints[i + 1] - m_aPoints[i];
				leg[1] = 0;
				vector offset = pos - m_aPoints[i];
				offset[1] = 0;
				float alongM = Math.Clamp(vector.Dot(offset, leg) / legM, Math.Max(fromM - startM, 0), Math.Min(toM - startM, legM));
				float distanceM = vector.DistanceXZ(vector.Lerp(m_aPoints[i], m_aPoints[i + 1], alongM / legM), pos);
				if (distanceM < nearestM)
				{
					nearestM = distanceM;
					bestM = startM + alongM;
				}
			}

			startM = endM;
		}

		return bestM;
	}

	//------------------------------------------------------------------------------------------------
	//! 道筋の始まりから alongM の点と、そこでの向き。道筋の外なら、始まりか、終わりの点
	vector PointAt(float alongM, out vector direction)
	{
		float leftM = Math.Max(alongM, 0);
		for (int i = 0; i < m_aPoints.Count() - 1; i++)
		{
			float legM = vector.DistanceXZ(m_aPoints[i], m_aPoints[i + 1]);
			if (legM <= 0.1)
				continue;

			direction = m_aPoints[i + 1] - m_aPoints[i];
			direction[1] = 0;
			direction.Normalize();
			if (legM >= leftM)
				return vector.Lerp(m_aPoints[i], m_aPoints[i + 1], leftM / legM);

			leftM -= legM;
		}

		return m_aPoints[m_aPoints.Count() - 1];
	}

	//------------------------------------------------------------------------------------------------
	int GetCount()
	{
		return m_aPoints.Count();
	}
}
