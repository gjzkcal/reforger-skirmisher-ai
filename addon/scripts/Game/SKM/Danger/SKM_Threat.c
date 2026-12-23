//! 身を隠す相手。敵のいる (いそうな) 位置と、そこから見る目の位置を持つ。
//! 作るのは、下の2つの関数だけにする。敵のエンティティや、その今の位置を、直接は受け取らない。分隊が知らない敵の位置を、
//! 使わせないため
class SKM_Threat : Managed
{
	//! 方向しか分からない敵を、いると見なす距離
	static const float ASSUMED_DISTANCE_M = 150;
	// 遠い順に、この間隔で、地形に遮られない位置を探す
	protected static const float ASSUMED_STEP_M = 30;

	protected static const float EYE_HEIGHT_M = 1.6;
	// 知っている敵が多いときに、線を調べる回数が増えすぎないようにする
	protected static const int MAX_POSITIONS = 3;
	// これより近い敵どうしは、同じ場所から見ているとみなす。まとめた中の、どの敵が代表になっても、「敵が動いた」と
	// 読まれないように、検索し直す距離 (SKM_SquadHidingSpots.MOVED_M) より大きくしない
	protected static const float SAME_PLACE_M = 10;
	// 知っている位置は、おおよそのもので、敵は動く。1点からだけ隠れると、敵が数歩動いただけで見えるので、
	// 左右にずれた位置からも隠れる場所を選ぶ。ずらす幅は、敵までの距離に対する割合
	protected static const float SIDE_RATIO = 0.1;
	protected static const float SIDE_MAX_M = 10;

	protected ref array<vector> m_aPositions = {};

	//------------------------------------------------------------------------------------------------
	//! 分隊が知っている、生きている敵から作る。知っている敵がいなければ null
	static SKM_Threat FromKnownEnemies(notnull SCR_AIGroupUtilityComponent utility)
	{
		vector squadPos;
		if (!utility.m_Perception || !SKM_AlertEvents.GetSquadPos(utility, squadPos))
			return null;

		// 見失った敵の位置は、2分ほど前のものもある。今いる敵を、近さによらず、先に入れる
		array<vector> known = {};
		array<vector> lost = {};
		foreach (SCR_AIGroupTargetCluster cluster : utility.m_Perception.m_aTargetClusters)
		{
			if (!cluster)
				continue;

			foreach (SCR_AITargetInfo target : cluster.m_aTargets)
			{
				// 武器をなくした敵も、本体と同じく、倒した敵として扱う (SCR_AITargetClusterState.ProcessTargets)
				if (!target || target.m_eCategory == EAITargetInfoCategory.DESTROYED || target.m_eCategory == EAITargetInfoCategory.DISARMED)
					continue;

				if (target.m_eCategory == EAITargetInfoCategory.LOST)
					lost.Insert(target.m_vWorldPos);
				else
					known.Insert(target.m_vWorldPos);
			}
		}

		SKM_Threat threat = new SKM_Threat();
		threat.AddNearest(known, squadPos);
		threat.AddNearest(lost, squadPos);
		if (threat.m_aPositions.IsEmpty())
			return null;

		return threat;
	}

	//------------------------------------------------------------------------------------------------
	//! 敵のいる方向だけが分かるとき (撃たれた方向など) に使う。方向の長さは、見ない
	//! \param from 分隊の位置。兵士ごとの位置を渡すと、敵の位置が兵士ごとに変わり、検索の結果を、分隊で使い回せない
	static SKM_Threat FromDirection(vector from, vector direction)
	{
		direction[1] = 0;
		if (direction.LengthSq() < 0.0001)
			return null;

		SKM_Threat threat = new SKM_Threat();
		threat.m_aPositions.Insert(FindAssumedPos(from, direction.Normalized()));
		return threat;
	}

	//------------------------------------------------------------------------------------------------
	// 尾根の裏や海の底に置くと、どの場所も「隠れている」と判定される。撃ってきた敵は、こちらが見える所にいるはずなので、
	// 地形に遮られない、いちばん遠い位置に置く。どこも見通せない、くぼ地などでは、いちばん近い位置に置く。海の上は、船にいるものとして、海面の高さにする
	protected static vector FindAssumedPos(vector from, vector dir)
	{
		vector pos;
		for (float distanceM = ASSUMED_DISTANCE_M; distanceM >= ASSUMED_STEP_M; distanceM -= ASSUMED_STEP_M)
		{
			pos = from + dir * distanceM;
			pos[1] = Math.Max(GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]), GetGame().GetWorld().GetOceanBaseHeight());
			if (IsTerrainClear(pos, from))
				return pos;
		}

		return pos;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsTerrainClear(vector pos, vector otherPos)
	{
		TraceParam trace = new TraceParam();
		trace.Start = pos + Vector(0, EYE_HEIGHT_M, 0);
		trace.End = otherPos + Vector(0, EYE_HEIGHT_M, 0);
		trace.LayerMask = EPhysicsLayerDefs.Terrain;
		trace.Flags = TraceFlags.WORLD;
		return GetGame().GetWorld().TraceMove(trace, null) >= 1;
	}

	//------------------------------------------------------------------------------------------------
	//! 主な敵の位置 (足もと)。見失っていない敵のうち、いちばん近いもの
	vector GetPos()
	{
		return m_aPositions[0];
	}

	//------------------------------------------------------------------------------------------------
	//! 主な敵の、目の位置
	vector GetEye()
	{
		return m_aPositions[0] + Vector(0, EYE_HEIGHT_M, 0);
	}

	//------------------------------------------------------------------------------------------------
	//! target から見て、隠れるときに調べる、敵の目の位置
	//! \param withSides 敵が左右に動いた位置も、入れるか
	void GetEyes(vector target, bool withSides, notnull array<vector> outEyes)
	{
		outEyes.Clear();
		foreach (vector pos : m_aPositions)
		{
			vector eye = pos + Vector(0, EYE_HEIGHT_M, 0);
			outEyes.Insert(eye);
			if (!withSides)
				continue;

			vector dir = vector.Direction(pos, target);
			dir[1] = 0;
			if (dir.LengthSq() < 1)
				continue;

			float sideM = Math.Min(dir.Length() * SIDE_RATIO, SIDE_MAX_M);
			dir.Normalize();
			vector side = Vector(-dir[2], 0, dir[0]) * sideM;
			outEyes.Insert(eye + side);
			outEyes.Insert(eye - side);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! どちらの敵も、相手の側の近くに敵がいるか。並び順と、近くの敵をまとめた数は、見ない。
	//! 隠れると敵を見失い、敵が動いていなくても、並び順が変わるため
	bool IsSamePlace(notnull SKM_Threat other, float toleranceM)
	{
		return IsCoveredBy(other, toleranceM) && other.IsCoveredBy(this, toleranceM);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsCoveredBy(notnull SKM_Threat other, float toleranceM)
	{
		foreach (vector pos : m_aPositions)
		{
			if (!other.HasNear(pos, toleranceM))
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasNear(vector pos, float distanceM)
	{
		foreach (vector known : m_aPositions)
		{
			if (vector.DistanceXZ(pos, known) <= distanceM)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void AddNearest(notnull array<vector> known, vector squadPos)
	{
		while (m_aPositions.Count() < MAX_POSITIONS)
		{
			int nearest = FindNearestNew(known, squadPos);
			if (nearest < 0)
				return;

			m_aPositions.Insert(known[nearest]);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected int FindNearestNew(notnull array<vector> known, vector squadPos)
	{
		int nearest = -1;
		float nearestM = float.MAX;
		foreach (int i, vector pos : known)
		{
			float distanceM = vector.DistanceXZ(pos, squadPos);
			if (distanceM < nearestM && !HasNear(pos, SAME_PLACE_M))
			{
				nearest = i;
				nearestM = distanceM;
			}
		}

		return nearest;
	}
}
