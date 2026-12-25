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

	// 本体は、10秒気づかないだけで、敵を「見失った」とする。そのくらいでは、まだ近くにいるので、今いる敵と同じに扱う
	protected static const float LOST_RECENT_S = 30;
	// 方向だけの敵どうしを、同じ敵とみなす、方向の差 (約10度) の余弦
	protected static const float SAME_DIRECTION_COS = 0.985;

	protected ref array<vector> m_aPositions = {};
	// 方向だけから作ったときに入る。どこから見て、どの方向か
	protected vector m_vFrom;
	protected vector m_vDirection;

	//------------------------------------------------------------------------------------------------
	//! 分隊が知っている、生きている敵から作る。知っている敵がいなければ null
	//! \param from 隠れる場所を探す所。近い敵を、ここから測って選ぶ。分隊長の位置を渡すと、プレイヤーの分隊では、
	//! 命令を出した場所に残っている分隊長に近い敵が、先に選ばれる
	static SKM_Threat FromKnownEnemies(notnull SCR_AIGroupUtilityComponent utility, vector from)
	{
		if (!utility.m_Perception)
			return null;

		float nowS;
		PerceptionManager manager = GetGame().GetPerceptionManager();
		if (manager)
			nowS = manager.GetTime();

		// 見失った敵の位置は、2分ほど前のものもある。今いる敵を、近さによらず、先に入れる
		array<vector> known = {};
		array<vector> recent = {};
		array<vector> lost = {};
		foreach (SCR_AIGroupTargetCluster cluster : utility.m_Perception.m_aTargetClusters)
		{
			if (!cluster)
				continue;

			foreach (SCR_AITargetInfo target : cluster.m_aTargets)
			{
				if (!SKM_Exposure.IsLiveEnemy(target))
					continue;

				if (target.m_eCategory != EAITargetInfoCategory.LOST)
					known.Insert(target.m_vWorldPos);
				else if (nowS - target.m_fTimestamp <= LOST_RECENT_S)
					recent.Insert(target.m_vWorldPos);
				else
					lost.Insert(target.m_vWorldPos);
			}
		}

		SKM_Threat threat = new SKM_Threat();
		// 撃つ相手は先頭で決まるので、先頭は、今いる敵にする。残りは、見失ったばかりの敵も混ぜて、近い順に入れる。
		// 混ぜないと、すぐ近くの塀の裏に入った敵が、遠くの敵に押し出される
		threat.AddNearest(known, from, 1);
		known.InsertAll(recent);
		threat.AddNearest(known, from, MAX_POSITIONS);
		threat.AddNearest(lost, from, MAX_POSITIONS);
		if (threat.m_aPositions.IsEmpty())
			return null;

		return threat;
	}

	//------------------------------------------------------------------------------------------------
	//! 敵のいる方向だけが分かるとき (撃たれた方向など) に使う。方向の長さは、見ない
	//! \param from 分隊の位置か、隠れる場所を探す所。兵士ごとの位置を渡すと、敵の位置が兵士ごとに変わり、検索の結果を、分隊で使い回せない
	static SKM_Threat FromDirection(vector from, vector direction)
	{
		direction[1] = 0;
		if (direction.LengthSq() < 0.0001)
			return null;

		SKM_Threat threat = new SKM_Threat();
		threat.m_vFrom = from;
		threat.m_vDirection = direction.Normalized();
		threat.m_aPositions.Insert(FindAssumedPos(from, threat.m_vDirection));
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
			pos[1] = GroundY(pos);
			if (IsTerrainClear(pos, from))
				return pos;
		}

		return pos;
	}

	//------------------------------------------------------------------------------------------------
	protected static float GroundY(vector pos)
	{
		return Math.Max(GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]), GetGame().GetWorld().GetOceanBaseHeight());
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
	//! 主な敵の位置 (足もと)。見失っていない敵のうち、いちばん近いもの。
	//! 全員を見失っていれば、最後に知った位置。方向だけの敵なら、いると見なした位置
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
			outEyes.Insert(StandingAt(eye + side, eye));
			outEyes.Insert(StandingAt(eye - side, eye));
		}
	}

	//------------------------------------------------------------------------------------------------
	// 斜面では、横に動くと、目の高さも変わる。地面からの高さを保つ。建物の上の敵なら、その階の高さのまま
	protected static vector StandingAt(vector movedEye, vector eye)
	{
		movedEye[1] = GroundY(movedEye) + eye[1] - GroundY(eye);
		return movedEye;
	}

	//------------------------------------------------------------------------------------------------
	//! どちらの敵も、相手の側の近くに敵がいるか。並び順と、近くの敵をまとめた数は、見ない。
	//! 隠れると敵を見失い、敵が動いていなくても、並び順が変わるため
	bool IsSamePlace(notnull SKM_Threat other, float toleranceM)
	{
		if (IsDirectionOnly() && other.IsDirectionOnly())
			return IsSameDirection(other, toleranceM);

		return IsCoveredBy(other, toleranceM) && other.IsCoveredBy(this, toleranceM);
	}

	//------------------------------------------------------------------------------------------------
	//! 主な敵が、同じ場所にいるか
	bool IsSameMain(notnull SKM_Threat other, float toleranceM)
	{
		if (IsDirectionOnly() && other.IsDirectionOnly())
			return IsSameDirection(other, toleranceM);

		return vector.DistanceXZ(GetPos(), other.GetPos()) <= toleranceM;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsDirectionOnly()
	{
		return m_vDirection != vector.Zero;
	}

	//------------------------------------------------------------------------------------------------
	// いると見なした位置では、比べない。分隊が 1 m 動いただけでも、尾根の見え方が変わり、30 m 跳ぶことがある
	protected bool IsSameDirection(notnull SKM_Threat other, float toleranceM)
	{
		return vector.Dot(m_vDirection, other.m_vDirection) >= SAME_DIRECTION_COS && vector.DistanceXZ(m_vFrom, other.m_vFrom) <= toleranceM;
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
	protected void AddNearest(notnull array<vector> known, vector from, int maxPositions)
	{
		while (m_aPositions.Count() < maxPositions)
		{
			int nearest = FindNearestNew(known, from);
			if (nearest < 0)
				return;

			m_aPositions.Insert(known[nearest]);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected int FindNearestNew(notnull array<vector> known, vector from)
	{
		int nearest = -1;
		float nearestM = float.MAX;
		foreach (int i, vector pos : known)
		{
			float distanceM = vector.DistanceXZ(pos, from);
			if (distanceM < nearestM && !HasNear(pos, SAME_PLACE_M))
			{
				nearest = i;
				nearestM = distanceM;
			}
		}

		return nearest;
	}
}
