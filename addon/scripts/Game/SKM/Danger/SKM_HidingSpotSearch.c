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
	protected static const int MAX_CHECKED = 40;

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
	// 床を探す範囲
	protected static const float FLOOR_ABOVE_M = 0.5;
	protected static const float FLOOR_BELOW_M = 2;
	// 陰から横に出て撃つ位置。近いほうから試す
	protected static const float PEEK_STEP_M = 0.8;
	protected static const int PEEK_STEPS = 3;
	protected static const float PEEK_HEIGHT_MAX_M = 1;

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
	}

	//------------------------------------------------------------------------------------------------
	//! 見つけた場所を、center に近い順に、outSpots に入れる
	void Run(int maxSpots, notnull array<ref SKM_HidingSpot> outSpots)
	{
		// 本体の遮蔽物は、読み込まれていない区画からは返らないと見ている。木も建物もない所でも、読み込みを頼むため、先に見る
		IsNavmeshReady(m_vCenter);
		array<ref SKM_HidingCandidate> candidates = {};
		AddCovers(candidates);
		GetGame().GetWorld().QueryEntitiesBySphere(m_vCenter, RADIUS_M, OnEntity);
		AddPlants(candidates);
		AddBuildings(candidates);

		candidates.Sort();
		int checked;
		foreach (SKM_HidingCandidate candidate : candidates)
		{
			if (checked >= MAX_CHECKED || outSpots.Count() >= maxSpots)
				return;

			// 使用中の場所は、線を調べないので、数に入れない。入れると、近くが埋まっているときに、空いた場所まで届かない
			if (!SKM_HidingSpot.IsFree(candidate.m_vPos) || !IsNavmeshReady(candidate.m_vPos))
				continue;

			checked++;
			SKM_HidingSpot spot = Check(candidate);
			if (spot)
				outSpots.Insert(spot);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 歩ける場所のデータが読み込まれていないために、調べられなかった候補があるか。少し後に探し直すと、見つかることがある
	bool IsIncomplete()
	{
		return m_bIncomplete;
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
	//! 前に見つけた場所が、この敵に対しても、目的に合うか。合えば、隠れる姿勢を改める
	bool StillFits(notnull SKM_HidingSpot spot)
	{
		ECharacterStance stance;
		if (!FindHideStance(spot.m_vPos, stance))
			return false;

		if (m_ePurpose == SKM_EHidePurpose.HIDE_AND_FIRE && !CanFireFrom(spot.m_vFirePos))
			return false;

		spot.m_eHideStance = stance;
		return true;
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

		// 角から伸びる2つの壁のうち、敵から遠いほう
		vector wall = corners[(outer + 1) % 4] - corners[outer];
		vector otherWall = corners[(outer + 3) % 4] - corners[outer];
		vector front = otherWall;
		if (vector.Dot(otherWall, away) > vector.Dot(wall, away))
		{
			front = wall;
			wall = otherWall;
		}

		wall[1] = 0;
		front[1] = 0;
		float lengthM = wall.Length();
		wall.Normalize();
		vector outward = -front.Normalized();
		float inwardPerM = -vector.Dot(wall, side);
		if (inwardPerM < 0.1)
			return;

		// 壁から離れる分だけ、横にもずれるので、その分も、壁に沿って内側に入る
		float alongM = (BUILDING_CORNER_M + BUILDING_OFFSET_M * vector.Dot(outward, side)) / inwardPerM;
		if (alongM < lengthM)
			AddOnGround(candidates, corners[outer] + wall * alongM + outward * BUILDING_OFFSET_M);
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
	protected bool FindWalkable(vector pos, out vector walkable)
	{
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
		if (!FindHideStance(pos, hideStance))
			return null;

		vector firePos;
		if (m_ePurpose == SKM_EHidePurpose.HIDE_AND_FIRE && !FindFirePos(pos, hideStance, firePos))
			return null;

		SKM_HidingSpot spot = new SKM_HidingSpot(candidate.m_eKind, pos, candidate.m_Cover);
		spot.m_eHideStance = hideStance;
		spot.m_vFirePos = firePos;
		return spot;
	}

	//------------------------------------------------------------------------------------------------
	//! 敵から見えない、いちばん高い姿勢を探す。伏せても見えるなら偽
	protected bool FindHideStance(vector pos, out ECharacterStance stance)
	{
		// 撃つための場所では、敵が左右に動いた分までは見ない。どのみち、撃つときに姿を見せる。
		// 見ると、幹や建物の角など、横に出て撃てる場所が、ほとんど残らない
		m_Threat.GetEyes(pos, m_ePurpose == SKM_EHidePurpose.HIDE, m_aEyes);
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
			if (CanPeekTo(pos + side * (PEEK_STEP_M * i), firePos) || CanPeekTo(pos - side * (PEEK_STEP_M * i), firePos))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool CanPeekTo(vector pos, out vector firePos)
	{
		// 歩ける位置に寄せると、最大で 0.5 m 動き、陰に戻ることがあるので、寄せた後に、もう一度調べる。
		// 寄せるほうが重いので、先に、寄せる前の位置で見込みのないものを除く
		if (!CanFireFrom(pos) || !FindWalkable(pos, firePos))
			return false;

		// 段差や橋の縁では、下の段に寄ることがある。横に一歩出て、戻れる場所ではない
		return Math.AbsFloat(firePos[1] - pos[1]) <= PEEK_HEIGHT_MAX_M && SKM_HidingSpot.IsFree(firePos) && CanFireFrom(firePos);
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
	protected bool IsClear(vector eye, vector point)
	{
		vector dir = vector.Direction(eye, point);
		if (dir.LengthSq() > 4 * NEAR_THREAT_M * NEAR_THREAT_M)
			eye += dir.Normalized() * NEAR_THREAT_M;

		return IsLineClear(eye, point);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsLineClear(vector from, vector to)
	{
		m_Trace.Start = from;
		m_Trace.End = to;
		return ChimeraCharacter.TraceMoveWithoutCharacters(GetGame().GetWorld(), m_Trace) >= 1;
	}
}
