//! 身を隠せるかを調べる前の、場所の候補
class SKM_HidingCandidate : Managed
{
	SKM_EHideKind m_eKind;
	vector m_vPos;
	ref SCR_AICoverLock m_Cover;

	// 並べ替えに使う。近い順に調べる
	[SortAttribute()]
	float m_fDistanceSq;

	//------------------------------------------------------------------------------------------------
	void SKM_HidingCandidate(SKM_EHideKind kind, vector pos, vector center, SCR_AICoverLock cover = null)
	{
		m_eKind = kind;
		m_vPos = pos;
		m_Cover = cover;
		m_fDistanceSq = vector.DistanceSq(pos, center);
	}
}

//! 敵から身を隠せる場所を、1回検索する。重いので、直接は呼ばず、結果を使い回す SKM_SquadHidingSpots を通す。
//! 本体の遮蔽物の検索は、弾を止める物のそばを返すだけで、敵から見えないかは調べない。実際に、隠れられない場所を多く返した。
//! 茂みは、まったく返さない (1.9.0.37、2026-12-23、専用サーバー)。
//! そのため、木、茂み、建物の陰も候補に入れ、どの候補も、敵の目からの線が遮られるかを調べてから返す
class SKM_HidingSpotSearch
{
	static const float RADIUS_M = 30;

	protected static const int MAX_COVERS = 12;
	// 1回の検索で引く線の、おおよその上限。候補の数では限らない。隠れられない候補は、数本の線で分かるので、数で限ると、
	// 細い木の多い所で、近くの候補だけを見て終わり、その奥の建物まで届かない
	protected static const int MAX_LINES = 3000;
	// 歩ける位置を1回探す時間を、線の本数に直した値
	protected static const int WALKABLE_LINES = 5;
	// 候補を集める時間を、線の本数に直した値
	protected static const int GATHER_LINES = 200;
	// 1フレームに引く線の、おおよその上限。すべての分隊を合わせて数える。検索を1フレームで終わらせると、多くの分隊が戦う所では、
	// 1回に 30 ms を超え、サーバーのフレームが、目に見えて長くなった (1.9.0.42、2026-12-26 に、120人で測った)
	static int s_iLinesPerFrame = 400;
	// 見つけた場所の確かめを、次の機会に回す線の数。検索と合わせて数える。検索の上限に達したフレームでも、少しは確かめられるように、
	// それより大きくする
	protected static const int CHECK_LINES_PER_FRAME = 800;

	// 候補の絞り込みに使う、植物の大きさ。背の低い草花 (イラクサなど) は、しゃがんでも隠れない
	protected static const float PLANT_MIN_HEIGHT_M = 1.2;
	// これより高ければ、幹の陰に寄る。葉は頭の上にあり、離れると、幹から体がはみ出す
	protected static const float TREE_HEIGHT_M = 6;
	protected static const float TRUNK_OFFSET_M = 0.7;
	protected static const float BUSH_OFFSET_MAX_M = 1.5;
	protected static const float BUILDING_MIN_HEIGHT_M = 2;
	protected static const float BUILDING_OFFSET_M = 1;
	protected static const float BUILDING_SPACING_M = 3;
	protected static const float BUILDING_CORNER_M = 0.7;

	// 体の幅の半分。体の中心だけを調べると、細い幹の両側から、肩が見える
	protected static const float BODY_HALF_WIDTH_M = 0.2;
	protected static const float PRONE_HALF_WIDTH_M = 0.45;
	// 立って撃つときに、射線を調べる高さ。しゃがんで隠れるかを調べる高さ (1.1 m) より上にする。
	// 同じにすると、しゃがめば隠れ、立てば撃てる低い塀を、見つけられない
	protected static const float FIRE_HEAD_M = 1.5;
	protected static const float FIRE_CHEST_M = 1.25;
	// 敵のすぐ前の物で遮られていても、敵が一歩動けば見える。その分は、線を調べない
	protected static const float NEAR_THREAT_M = 5;
	// 歩く間に見えるかを調べる間隔
	protected static const float WAY_STEP_M = 4;
	// 床を探す範囲
	protected static const float FLOOR_ABOVE_M = 0.5;
	protected static const float FLOOR_BELOW_M = 2;
	// 陰から横に出て撃つ位置。近いほうから試す
	protected static const float PEEK_STEP_M = 0.8;
	protected static const int PEEK_STEPS = 3;
	protected static const float LOOK_STEP_M = 1.2;
	protected static const int LOOK_STEPS = 4;
	protected static const float PEEK_HEIGHT_MAX_M = 1;
	// 横に出る道を遮る物を調べる高さ。またげる高さの物は、遮ると見ない
	protected static const float STEP_OVER_M = 0.5;
	protected static const float WAIST_M = 1.1;
	// 塀や川に隔てられていないかを調べる間隔と、並べて引く線の間隔。1本だけでは、木の幹に当たっても、塀と見分けられない
	protected static const float BARRIER_STEP_M = 4;
	protected static const float BARRIER_SIDE_M = 1;
	// 3本が遮られた区間が、この数の中に収まれば、同じ塀とみなす。塀を斜めに横切ると、線ごとに、当たる区間がずれる
	protected static const int BARRIER_STEPS = 3;
	// 牧場の木の塀は、1 m ほどしかないが、本体の経路探索は越えられない。腰の高さでは、線がその上を通る (1.9.0.37、2026-12-25)
	protected static const float BARRIER_HEIGHT_M = 0.7;
	// 線の太さの半分。細い線は、横木のすき間を抜ける
	protected static const float BARRIER_RADIUS_M = 0.2;
	// 遮られた所から、これだけ横を通れれば、すぐ回り込める、岩や土のうとみなす
	protected static const float DETOUR_M = 4;

	// AI の視界の設定 (ChimeraSystemsConfig.conf の VisionTraceLayer) は、ViewGeometry だけ。しかし、スクリプトの線は、
	// そのレイヤーでは、AI の視界を実際に遮る茂みと幹に当たらない。茂みは Foliage、幹と墓石などは Projectile で当たる
	// (1.9.0.37、2026-12-23、専用サーバーで、茂みと木を消す前と後の、AI の見え方を比べた)
	protected static const int BLOCKING_LAYERS = EPhysicsLayerDefs.ViewGeometry | EPhysicsLayerDefs.Foliage | EPhysicsLayerDefs.Projectile;

	protected SKM_EHidePurpose m_ePurpose;
	protected ref SKM_Threat m_Threat;
	protected vector m_vCenter;
	protected AIPathfindingComponent m_Pathfinding;
	protected ref array<IEntity> m_aPlants = {};
	protected ref array<IEntity> m_aBuildings = {};
	protected ref array<vector> m_aEyes = {};
	protected ref TraceParam m_Trace = new TraceParam();
	protected bool m_bIncomplete;
	protected bool m_bCut;
	protected int m_iLines;
	// 検索を続けるときの、残りの候補。始めるまでは null
	protected ref array<ref SKM_HidingCandidate> m_aCandidates;
	protected int m_iNext;

	protected static float s_fFrameMs = -1;
	protected static int s_iFrameLines;

	//------------------------------------------------------------------------------------------------
	//! \param pathfinding 移動する分隊の、兵士の1人の経路探索。歩ける場所かを、これで調べる
	void SKM_HidingSpotSearch(SKM_EHidePurpose purpose, notnull SKM_Threat threat, vector center, notnull AIPathfindingComponent pathfinding)
	{
		m_ePurpose = purpose;
		m_Threat = threat;
		m_vCenter = center;
		m_Pathfinding = pathfinding;
		m_Trace.LayerMask = BLOCKING_LAYERS;
		m_Trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		NoteFrame();
	}

	//------------------------------------------------------------------------------------------------
	//! 見つけた場所を、center に近い順に、outSpots に入れる。1フレームで終わらせるので、重い
	void Run(int maxSpots, notnull array<ref SKM_HidingSpot> outSpots)
	{
		Gather();
		CheckCandidates(maxSpots, outSpots, false);
	}

	//------------------------------------------------------------------------------------------------
	//! Run と同じ検索を、このフレームで引ける線の分だけ進める。終わるまで、フレームごとに、同じ引数で呼ぶ
	//! \return 検索が終わったか
	bool Continue(int maxSpots, notnull array<ref SKM_HidingSpot> outSpots)
	{
		if (!HasLinesLeft())
			return false;

		if (!m_aCandidates)
		{
			Gather();
			s_iFrameLines += GATHER_LINES;
		}

		return CheckCandidates(maxSpots, outSpots, true);
	}

	//------------------------------------------------------------------------------------------------
	//! このフレームで、検索を進めてよいか
	static bool HasLinesLeft()
	{
		NoteFrame();
		return s_iFrameLines < s_iLinesPerFrame;
	}

	//------------------------------------------------------------------------------------------------
	//! このフレームで、見つけた場所を確かめてよいか
	static bool MayCheckSpot()
	{
		NoteFrame();
		return s_iFrameLines < CHECK_LINES_PER_FRAME || s_iFrameLines < s_iLinesPerFrame;
	}

	//------------------------------------------------------------------------------------------------
	protected static void NoteFrame()
	{
		float nowMs = GetGame().GetWorld().GetWorldTime();
		if (nowMs == s_fFrameMs)
			return;

		s_fFrameMs = nowMs;
		s_iFrameLines = 0;
	}

	//------------------------------------------------------------------------------------------------
	protected void CountLines(int count)
	{
		m_iLines += count;
		s_iFrameLines += count;
	}

	//------------------------------------------------------------------------------------------------
	protected void Gather()
	{
		// 本体の遮蔽物は、読み込まれていない区画からは返らないと見ている。木も建物もない所でも、読み込みを頼むため、先に見る。
		// 区画の境目では、範囲が、隣の区画にもかかる
		for (int x = -1; x <= 1; x++)
		{
			for (int z = -1; z <= 1; z++)
			{
				IsNavmeshReady(m_vCenter + Vector(x * RADIUS_M, 0, z * RADIUS_M));
			}
		}

		m_iNext = 0;
		m_aCandidates = {};
		AddCovers(m_aCandidates);
		GetGame().GetWorld().QueryEntitiesBySphere(m_vCenter, RADIUS_M, OnEntity);
		AddPlants(m_aCandidates);
		AddBuildings(m_aCandidates);
		// 次のフレームまで持つと、その間に消えた物を指すことがある
		m_aPlants.Clear();
		m_aBuildings.Clear();
		m_aCandidates.Sort();
	}

	//------------------------------------------------------------------------------------------------
	//! \param split このフレームで引ける線を使い切ったら、途中で返るか
	//! \return 最後まで調べたか
	protected bool CheckCandidates(int maxSpots, notnull array<ref SKM_HidingSpot> outSpots, bool split)
	{
		while (m_iNext < m_aCandidates.Count() && outSpots.Count() < maxSpots)
		{
			if (m_iLines >= MAX_LINES)
			{
				m_bCut = true;
				return true;
			}

			if (split && s_iFrameLines >= s_iLinesPerFrame)
				return false;

			SKM_HidingCandidate candidate = m_aCandidates[m_iNext];
			m_iNext++;
			if (!SKM_HidingSpot.IsFree(candidate.m_vPos) || !IsNavmeshReady(candidate.m_vPos))
				continue;

			SKM_HidingSpot spot = Check(candidate);
			if (spot)
				outSpots.Insert(spot);
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 歩ける場所のデータが読み込まれていないために、調べ残した所がありうるか。少し後に探し直すと、見つかることがある
	bool IsIncomplete()
	{
		return m_bIncomplete;
	}

	//------------------------------------------------------------------------------------------------
	//! 線の本数の上限に達して、候補を残したまま、終わったか
	bool IsCut()
	{
		return m_bCut;
	}

	//------------------------------------------------------------------------------------------------
	//! この検索で引いた線の数
	int GetLineCount()
	{
		return m_iLines;
	}

	//------------------------------------------------------------------------------------------------
	// navmesh は、AI のいる所の近くだけが読み込まれている。読み込まれていない所では、歩ける場所が1つも見つからない
	// (1.9.0.37、2026-12-23)。移動先のそばを探せるように、読み込みを頼んでおく。終わるまでに、何フレームもかかる
	protected bool IsNavmeshReady(vector pos)
	{
		NavmeshWorldComponent navmesh = m_Pathfinding.GetNavmeshComponent();
		if (!navmesh || navmesh.IsTileLoaded(pos))
			return true;

		// 海の上など、読み込めない区画では偽が返る。待っても変わらないので、探し直させない
		if (navmesh.IsTileRequested(pos) || navmesh.LoadTileIn(pos))
			m_bIncomplete = true;

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 前に見つけた場所が、この敵に対しても、目的に合うか。合えば、隠れる姿勢を改める。
	//! 探すときより、ゆるく見る。敵が左右に動けば見える場所でも、今見えないなら、移る間に姿を見せるより、とどまるほうがよい
	bool StillFits(notnull SKM_HidingSpot spot)
	{
		ECharacterStance stance;
		if (!FindHideStance(spot.m_vPos, m_ePurpose == SKM_EHidePurpose.HIDE, stance) && (m_ePurpose != SKM_EHidePurpose.HIDE || !FindHideStance(spot.m_vPos, false, stance)))
			return false;

		if (m_ePurpose == SKM_EHidePurpose.HIDE_AND_FIRE && !StillFires(spot, stance))
			return false;

		spot.m_eHideStance = stance;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool StillFires(notnull SKM_HidingSpot spot, ECharacterStance hideStance)
	{
		// 立っていても隠れる場所で、そのまま立って撃つことはできない
		if (hideStance == ECharacterStance.STAND && spot.m_vFirePos == spot.m_vPos)
			return false;

		return CanFireFrom(spot.m_vFirePos);
	}

	//------------------------------------------------------------------------------------------------
	protected bool OnEntity(IEntity entity)
	{
		if (BaseTree.Cast(entity))
			m_aPlants.Insert(entity);
		else if (BaseBuilding.Cast(entity))
			m_aBuildings.Insert(entity);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	// 本体の検索は、1回に1か所しか返さない。見つけるたびに占有して、次の1か所を探す
	protected void AddCovers(notnull array<ref SKM_HidingCandidate> candidates)
	{
		AIWorld aiWorld = GetGame().GetAIWorld();
		if (!aiWorld)
			return;

		ChimeraCoverManagerComponent covers = ChimeraCoverManagerComponent.Cast(aiWorld.FindComponent(ChimeraCoverManagerComponent));
		if (!covers)
			return;

		// 値は、本体の兵士が使うもの (SCR_AIFindCover と、CombatMove の Behavior Tree) と同じ
		CoverQueryProperties query = new CoverQueryProperties();
		query.m_iMaxCoversToCheck = 25;
		query.m_vNearestPolyHalfExtend = "1 2 1";
		query.m_vSectorPos = m_vCenter;
		query.m_vThreatPos = m_Threat.GetEye();
		query.m_fSectorDistMax = RADIUS_M;
		query.m_fCoverToThreatAngleCosMin = 0.5;
		query.m_fNmAreaCostScale = 0.333;

		vector pos, tallestPos;
		int tileX, tileY, id;
		for (int i = 0; i < MAX_COVERS; i++)
		{
			if (!covers.GetBestCover("Soldiers", m_Pathfinding, query, pos, tallestPos, tileX, tileY, id))
				return;

			candidates.Insert(new SKM_HidingCandidate(SKM_EHideKind.COVER, pos, m_vCenter, new SCR_AICoverLock(tileX, tileY, id, pos, tallestPos)));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void AddPlants(notnull array<ref SKM_HidingCandidate> candidates)
	{
		foreach (IEntity plant : m_aPlants)
		{
			vector mins, maxs;
			plant.GetWorldBounds(mins, maxs);
			vector origin = plant.GetOrigin();
			float heightM = maxs[1] - origin[1];
			if (heightM < PLANT_MIN_HEIGHT_M)
				continue;

			float offsetM = TRUNK_OFFSET_M;
			if (heightM < TREE_HEIGHT_M)
				offsetM = Math.Min((maxs[0] - mins[0]) * 0.5, BUSH_OFFSET_MAX_M);

			AddInRadius(candidates, SKM_EHideKind.PLANT, origin + AwayFromThreat(origin) * offsetM);
		}
	}

	//------------------------------------------------------------------------------------------------
	// 建物の、敵と反対の側。壁に沿って、何か所か並べる
	protected void AddBuildings(notnull array<ref SKM_HidingCandidate> candidates)
	{
		foreach (IEntity building : m_aBuildings)
		{
			vector mins, maxs;
			building.GetBounds(mins, maxs);
			if (maxs[1] - mins[1] < BUILDING_MIN_HEIGHT_M)
				continue;

			vector center = building.CoordToParent((mins + maxs) * 0.5);
			vector away = AwayFromThreat(center);
			vector side = Vector(-away[2], 0, away[0]);
			float depthM = HalfExtent(building, mins, maxs, away) + BUILDING_OFFSET_M;
			float halfWidthM = HalfExtent(building, mins, maxs, side);
			if (m_ePurpose == SKM_EHidePurpose.HIDE_AND_FIRE)
			{
				AddCorner(candidates, building, mins, maxs, away, side);
				AddCorner(candidates, building, mins, maxs, away, -side);
				continue;
			}

			for (float along = 0; along < halfWidthM; along += BUILDING_SPACING_M)
			{
				AddOnGround(candidates, center + away * depthM + side * along);
				if (along > 0)
					AddOnGround(candidates, center + away * depthM - side * along);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	// 敵から見て、side の側の端にある角の、すぐ内側。横に出れば撃てる
	protected void AddCorner(notnull array<ref SKM_HidingCandidate> candidates, notnull IEntity building, vector mins, vector maxs, vector away, vector side)
	{
		array<vector> corners = {
			building.CoordToParent(mins),
			building.CoordToParent(Vector(maxs[0], mins[1], mins[2])),
			building.CoordToParent(Vector(maxs[0], mins[1], maxs[2])),
			building.CoordToParent(Vector(mins[0], mins[1], maxs[2]))
		};

		// 敵に正面を向けた建物では、手前と奥の角が、横に同じ位置で並ぶ。わずかに奥を優先して、奥の角を選ぶ
		vector towards = side + away * 0.01;
		int outer;
		foreach (int i, vector corner : corners)
		{
			if (vector.Dot(corner, towards) > vector.Dot(corners[outer], towards))
				outer = i;
		}

		// 角から伸びる2つの壁のうち、敵から遠いほうの裏
		int far = (outer + 1) % 4;
		int near = (outer + 3) % 4;
		if (vector.Dot(corners[near] - corners[outer], away) > vector.Dot(corners[far] - corners[outer], away))
		{
			far = near;
			near = (outer + 1) % 4;
		}

		if (AddBehindWall(candidates, corners[outer], corners[far], corners[outer] - corners[near], corners[outer], side))
			return;

		// その壁が、敵から見て、ほぼ奥に向かって伸びていると、壁の裏に、角から入る所がない。その先の、奥の壁の裏にする
		AddBehindWall(candidates, corners[far], corners[(outer + 2) % 4], corners[far] - corners[outer], corners[outer], side);
	}

	//------------------------------------------------------------------------------------------------
	//! start から end への壁の裏で、敵から見た端 (edge) の、すぐ内側になる所を足す。壁の長さに収まらなければ偽
	//! \param outward 壁の裏の側への向き
	//! \param side 敵から見て、端のある側への向き
	protected bool AddBehindWall(notnull array<ref SKM_HidingCandidate> candidates, vector start, vector end, vector outward, vector edge, vector side)
	{
		vector wall = end - start;
		wall[1] = 0;
		outward[1] = 0;
		outward.Normalize();
		float lengthM = wall.Length();
		wall.Normalize();
		float inwardPerM = -vector.Dot(wall, side);
		if (inwardPerM < 0.1)
			return false;

		// 壁から離れる分だけ、横にもずれるので、その分も、壁に沿って内側に入る
		float alongM = (BUILDING_CORNER_M + BUILDING_OFFSET_M * vector.Dot(outward, side) + vector.Dot(start - edge, side)) / inwardPerM;
		if (alongM >= lengthM)
			return false;

		AddOnGround(candidates, start + wall * alongM + outward * BUILDING_OFFSET_M);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	// 向きの付いた外枠が、ある方向に、中心からどこまで届くか
	protected float HalfExtent(notnull IEntity entity, vector mins, vector maxs, vector worldDir)
	{
		vector dir = entity.VectorToLocal(worldDir);
		return 0.5 * (Math.AbsFloat(dir[0]) * (maxs[0] - mins[0]) + Math.AbsFloat(dir[2]) * (maxs[2] - mins[2]));
	}

	//------------------------------------------------------------------------------------------------
	protected void AddOnGround(notnull array<ref SKM_HidingCandidate> candidates, vector pos)
	{
		pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
		AddInRadius(candidates, SKM_EHideKind.BUILDING, pos);
	}

	//------------------------------------------------------------------------------------------------
	protected void AddInRadius(notnull array<ref SKM_HidingCandidate> candidates, SKM_EHideKind kind, vector pos)
	{
		if (vector.DistanceXZ(pos, m_vCenter) <= RADIUS_M)
			candidates.Insert(new SKM_HidingCandidate(kind, pos, m_vCenter));
	}

	//------------------------------------------------------------------------------------------------
	//! pos のすぐそばの、立てる所。床に合わせる。navmesh の外と、水の中では偽
	bool FindWalkable(vector pos, out vector walkable)
	{
		CountLines(WALKABLE_LINES);
		return m_Pathfinding.GetClosestPositionOnNavmesh(pos, "0.5 2 0.5", walkable) && SnapToFloor(walkable, walkable);
	}

	//------------------------------------------------------------------------------------------------
	// navmesh の高さは粗く、実際の床より 1 m ほど高いことがある。本体の遮蔽物も、0.5 m ほど高いことがある
	// (1.9.0.37、2026-12-23)。そのまま使うと、体の低い所が隠れるかを調べないまま、隠れられると判断する
	protected bool SnapToFloor(vector pos, out vector floorPos)
	{
		m_Trace.Start = pos + Vector(0, FLOOR_ABOVE_M, 0);
		m_Trace.End = pos - Vector(0, FLOOR_BELOW_M, 0);
		m_Trace.LayerMask = EPhysicsLayerDefs.Static | EPhysicsLayerDefs.Terrain;
		float share = ChimeraCharacter.TraceMoveWithoutCharacters(GetGame().GetWorld(), m_Trace);
		m_Trace.LayerMask = BLOCKING_LAYERS;
		if (share >= 1)
			return false;

		floorPos = vector.Lerp(m_Trace.Start, m_Trace.End, share);
		// 線は水面に当たらず、水底を床と見る。水の中で伏せさせない
		return !ChimeraWorldUtils.TryGetWaterSurfaceSimple(GetGame().GetWorld(), floorPos);
	}

	//------------------------------------------------------------------------------------------------
	protected vector AwayFromThreat(vector pos)
	{
		vector away = pos - m_Threat.GetPos();
		away[1] = 0;
		if (away.LengthSq() < 0.01)
			return vector.Forward;

		return away.Normalized();
	}

	//------------------------------------------------------------------------------------------------
	//! 目的に合う場所なら、使用中にして返す
	protected SKM_HidingSpot Check(notnull SKM_HidingCandidate candidate)
	{
		vector pos = candidate.m_vPos;
		// 本体の遮蔽物は、navmesh に焼き込まれた、歩ける場所
		if (candidate.m_Cover && !SnapToFloor(pos, pos) || !candidate.m_Cover && !FindWalkable(pos, pos))
			return null;

		if (!SKM_HidingSpot.IsFree(pos))
			return null;

		ECharacterStance hideStance;
		if (!FindHideStance(pos, m_ePurpose == SKM_EHidePurpose.HIDE, hideStance))
			return null;

		vector firePos;
		if (m_ePurpose == SKM_EHidePurpose.HIDE_AND_FIRE && !FindFirePos(pos, hideStance, firePos))
			return null;

		if (!IsSameSide(m_vCenter, pos))
			return null;

		SKM_HidingSpot spot = new SKM_HidingSpot(candidate.m_eKind, pos, candidate.m_Cover);
		spot.m_eHideStance = hideStance;
		spot.m_vFirePos = firePos;
		return spot;
	}

	//------------------------------------------------------------------------------------------------
	//! 敵から見えない、いちばん高い姿勢を探す。伏せても見えるなら偽
	//! \param withSides 敵が左右に動いた分も見るか。撃つための場所では、見ない。どのみち、撃つときに姿を見せる。
	//! 見ると、幹や建物の角など、横に出て撃てる場所が、ほとんど残らない
	protected bool FindHideStance(vector pos, bool withSides, out ECharacterStance stance)
	{
		m_Threat.GetEyes(pos, withSides, m_aEyes);
		// 体の幅だけ隠れる低い物の陰では、伏せた兵士が、のべ 8か所のうち4か所で見えた。体が物に当たって陰から押し出されるか、
		// 本体が伏せるのを断って、しゃがんだままになっていた。広く取ると、のべ 7か所のどこでも見えなかった
		// (同じ林で2回ずつ。1.9.0.37、2026-12-23)。撃つための場所では、広く取ると、見つかる数が半分ほどに減るので、体の幅のままにする
		float proneHalfWidthM = BODY_HALF_WIDTH_M;
		if (m_ePurpose == SKM_EHidePurpose.HIDE)
			proneHalfWidthM = PRONE_HALF_WIDTH_M;

		if (!IsHiddenAt(pos, 0.4, proneHalfWidthM) || !IsHiddenAt(pos, 0.2, proneHalfWidthM))
			return false;

		stance = ECharacterStance.PRONE;
		if (!IsHiddenAt(pos, 0.7) || !IsHiddenAt(pos, 1.1))
			return true;

		stance = ECharacterStance.CROUCH;
		if (IsHiddenAt(pos, 1.4) && IsHiddenAt(pos, 1.7))
			stance = ECharacterStance.STAND;

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsHiddenAt(vector pos, float heightM, float halfWidthM = BODY_HALF_WIDTH_M)
	{
		vector point = pos + Vector(0, heightM, 0);
		foreach (vector eye : m_aEyes)
		{
			vector side = SideOf(eye, pos) * halfWidthM;
			if (IsClear(eye, point) || IsClear(eye, point + side) || IsClear(eye, point - side))
				return false;

			// 幅を広く取ると、中心と端の間に、肩の見えるすき間が残ることがある
			vector shoulder = SideOf(eye, pos) * BODY_HALF_WIDTH_M;
			if (halfWidthM > BODY_HALF_WIDTH_M && (IsClear(eye, point + shoulder) || IsClear(eye, point - shoulder)))
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	// from から見た、pos の兵士の、体の横の向き
	protected vector SideOf(vector from, vector pos)
	{
		vector dir = pos - from;
		dir[1] = 0;
		if (dir.LengthSq() < 0.01)
			return vector.Right;

		dir.Normalize();
		return Vector(-dir[2], 0, dir[0]);
	}

	//------------------------------------------------------------------------------------------------
	// 立ち上がるか、横に出て立てば、主な敵を撃てるか。
	// しゃがむ姿勢は、試さない。草は、AI の視界を遮るが、線に当たらないので、低いほど、線が通っていても見えないことが増える
	// (1.9.0.37、2026-12-23、専用サーバー。互いに見えたのは、しゃがむと 19か所のうち10、立つと 55か所のうち43)
	protected bool FindFirePos(vector pos, ECharacterStance hideStance, out vector firePos)
	{
		firePos = pos;
		if (hideStance != ECharacterStance.STAND && CanFireFrom(pos))
			return true;

		vector side = SideOf(m_Threat.GetPos(), pos);
		for (int i = 1; i <= PEEK_STEPS; i++)
		{
			if (CanPeekTo(pos, pos + side * (PEEK_STEP_M * i), firePos) || CanPeekTo(pos, pos - side * (PEEK_STEP_M * i), firePos))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 主な敵のほうを見通せる、いちばん近い位置。撃つ位置を取れなかった場所から、探しに出るときに使う。
	//! その場所のすぐ横は、撃つ位置を探したときに調べてあるので、もっと離れた所を見る
	bool FindLookPos(vector pos, out vector lookPos)
	{
		lookPos = pos;
		if (CanFireFrom(pos))
			return true;

		vector side = SideOf(m_Threat.GetPos(), pos);
		for (int i = 1; i <= LOOK_STEPS; i++)
		{
			float sideM = PEEK_STEP_M * PEEK_STEPS + LOOK_STEP_M * i;
			if (CanPeekTo(pos, pos + side * sideM, lookPos) || CanPeekTo(pos, pos - side * sideM, lookPos))
				return true;
		}

		lookPos = pos;
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool CanPeekTo(vector hidePos, vector pos, out vector firePos)
	{
		// 歩ける位置に寄せると、最大で 0.5 m 動き、陰に戻ることがあるので、寄せた後に、もう一度調べる。
		// 寄せるほうが重いので、先に、寄せる前の位置で見込みのないものを除く
		if (!CanFireFrom(pos) || !FindWalkable(pos, firePos))
			return false;

		// 段差や橋の縁では、下の段に寄ることがある。横に一歩出て、戻れる場所ではない
		return Math.AbsFloat(firePos[1] - pos[1]) <= PEEK_HEIGHT_MAX_M && SKM_HidingSpot.IsFree(firePos) && IsWayClear(hidePos, firePos) && CanFireFrom(firePos);
	}

	//------------------------------------------------------------------------------------------------
	// 塀のすぐ裏では、横に出た位置が、塀の向こう側になることがある。そこへは、塀を回り込まないと行けない
	protected bool IsWayClear(vector from, vector to)
	{
		m_Trace.LayerMask = EPhysicsLayerDefs.Static | EPhysicsLayerDefs.Terrain;
		vector low = Vector(0, STEP_OVER_M, 0);
		vector waist = Vector(0, WAIST_M, 0);
		bool clear = IsLineClear(from + low, to + low) && IsLineClear(from + waist, to + waist);
		m_Trace.LayerMask = BLOCKING_LAYERS;
		return clear;
	}

	//------------------------------------------------------------------------------------------------
	//! from から to への間を、越えられない塀や、水が隔てていないか。
	//! 歩いて着けるかを尋ねる手段が、本体のスクリプトにないため (1.9.0.37、2026-12-25)、まっすぐな線で代わりに見る。
	//! 建物は、回り込めるので、隔てているとみなさない。岩や土のうなど、短い物も、すぐ横を回り込めれば、同じ。
	//! 遠回りすれば塀の切れ目に着く場合は、隔てているとみなす
	bool IsSameSide(vector from, vector to)
	{
		vector blockedPos;
		if (!FindBarrier(from, to, blockedPos))
			return true;

		vector side = SideOf(from, to) * DETOUR_M;
		return IsDetourClear(from, blockedPos + side, to) || IsDetourClear(from, blockedPos - side, to);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsDetourClear(vector from, vector past, vector to)
	{
		vector blockedPos;
		return !FindBarrier(from, past, blockedPos) && !FindBarrier(past, to, blockedPos);
	}

	//------------------------------------------------------------------------------------------------
	//! from から to へ、まっすぐ歩くと、塀や水に当たるか
	//! \param blockedPos 当たった所を、少し過ぎた位置
	protected bool FindBarrier(vector from, vector to, out vector blockedPos)
	{
		TraceSphere trace = new TraceSphere();
		trace.Radius = BARRIER_RADIUS_M;
		trace.LayerMask = EPhysicsLayerDefs.Static;
		trace.Flags = m_Trace.Flags;
		int steps = Math.Ceil(vector.DistanceXZ(from, to) / BARRIER_STEP_M);
		vector side = SideOf(from, to) * BARRIER_SIDE_M;
		// それぞれの線が、最後に遮られた区間。3本が、離れた所の別々の木に当たっただけのときと、見分ける
		array<int> blockedAt = {-BARRIER_STEPS, -BARRIER_STEPS, -BARRIER_STEPS};
		vector previous;
		for (int i = 0; i <= steps; i++)
		{
			vector pos = vector.Lerp(from, to, i / (float)Math.Max(steps, 1));
			pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
			// 渡す位置の高さは、地面から離れていることがあるので、最初の点も、地面に合わせてから比べる
			if (i == 0)
				previous = pos;

			blockedPos = pos;
			// 崖も、越えられない。川の橋の上から始まる線は、最初の点が水の中になる。橋の外へは、降りられない
			if (ChimeraWorldUtils.TryGetWaterSurfaceSimple(GetGame().GetWorld(), pos) || Math.AbsFloat(pos[1] - previous[1]) > BARRIER_STEP_M)
				return true;

			// 地面の起伏で、線が塀の上を越えないように、区切って、地面からの高さを保つ
			for (int line = 0; line < 3 && i > 0; line++)
			{
				vector up = Vector(0, BARRIER_HEIGHT_M, 0);
				trace.Start = previous + up;
				trace.End = pos + up;
				// 3本とも、同じ点から出て、同じ点に着かせる。塀のすぐ裏の場所へ、斜めに近づくと、横の線が、塀の手前で終わる
				if (i > 1)
					trace.Start = trace.Start + side * (line - 1);

				if (i < steps)
					trace.End = trace.End + side * (line - 1);

				CountLines(1);
				if (ChimeraCharacter.TraceMoveWithoutCharacters(GetGame().GetWorld(), trace) < 1 && !IsBuilding(trace.TraceEnt))
					blockedAt[line] = i;
			}

			if (Math.Min(Math.Min(blockedAt[0], blockedAt[1]), blockedAt[2]) > i - BARRIER_STEPS)
				return true;

			previous = pos;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsBuilding(IEntity entity)
	{
		return entity && BaseBuilding.Cast(entity.GetRootParent());
	}

	//------------------------------------------------------------------------------------------------
	protected bool CanFireFrom(vector pos)
	{
		// 線の1本だけが葉のすき間を抜けても、見えないことが多い (1.9.0.37、2026-12-23。茂みの多い場所で、13か所のうち7か所)。
		// 頭と胸の高さで、体の幅だけ開いている場所を選ぶ。敵のすぐ前の物も、射線は遮るので、ここでは除かない
		vector eye = m_Threat.GetEye();
		vector side = SideOf(eye, pos) * BODY_HALF_WIDTH_M;
		vector head = pos + Vector(0, FIRE_HEAD_M, 0);
		vector chest = pos + Vector(0, FIRE_CHEST_M, 0);
		return IsLineClear(eye, head + side) && IsLineClear(eye, head - side) && IsLineClear(eye, chest + side) && IsLineClear(eye, chest - side);
	}

	//------------------------------------------------------------------------------------------------
	//! from から to へ、まっすぐ歩く間に、主な敵から見える割合 (0〜1)。しゃがんだ兵士の高さで見る
	float ExposedShare(vector from, vector to)
	{
		int steps = Math.Ceil(vector.DistanceXZ(from, to) / WAY_STEP_M);
		if (steps < 1)
			return 0;

		int seen;
		for (int i = 1; i <= steps; i++)
		{
			vector pos = vector.Lerp(from, to, i / (float)steps);
			pos[1] = Math.Max(pos[1], GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]));
			if (IsClear(m_Threat.GetEye(), pos + Vector(0, WAIST_M, 0)))
				seen++;
		}

		return seen / (float)steps;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsClear(vector eye, vector point)
	{
		// 近い敵でも、半分までは飛ばす。敵の乗る車両の車体に、線が遮られて、どこでも「隠れている」とならないようにするため
		vector dir = vector.Direction(eye, point);
		float skippedM = Math.Min(NEAR_THREAT_M, dir.Length() * 0.5);
		return IsLineClear(eye + dir.Normalized() * skippedM, point);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsLineClear(vector from, vector to)
	{
		CountLines(1);
		m_Trace.Start = from;
		m_Trace.End = to;
		return ChimeraCharacter.TraceMoveWithoutCharacters(GetGame().GetWorld(), m_Trace) >= 1;
	}
}
