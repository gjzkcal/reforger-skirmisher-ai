//! 見つけた場所に兵士を置き、敵の兵士の目から、本当に見えないかを確かめる。
//! 射線の通る場所 (HIDE_FIRE_) では、続けて、撃つ位置に置き、今度は見えることを確かめる。
//! 検索と同じ線の調べ方では、確かめない。調べ方そのものが誤っていても、合格するため
class SKMT_HideSeenCase : SKMT_HideSiteCase
{
	protected static const float WATCHER_M = 50;
	protected static const string OPEN = "OPEN";
	// 途中で見る方向を変えたときの、開けた場所。見えないか、見る側の兵士が置いた位置にとどまらなければ、その方向の場所は数えない
	protected static const string SIDE_OPEN = "SIDE_OPEN";
	protected static const int SPOTS_MAX_AROUND = 12;
	protected static const int SPOTS_PER_SIDE = 3;
	protected static const float SPACING_M = 2;
	protected static const int SPOTS_MAX = 10;
	protected static const int STEP_MS = 250;
	// 置いた直後は、前の場所で見た記録が残っている
	protected static const int SETTLE_STEPS = 8;
	// 見る側の兵士を、最初に置いたときと、別の位置に移したときに待つ長さ。短いと、開けた場所の兵士にも、まだ気づいていない
	// (1.9.0.37、2026-12-23)
	protected static const int SETTLE_STEPS_MOVED = 64;
	protected static const int SAMPLES = 12;
	protected static const float SHIFT_MAX_M = 0.7;
	// 見る側がずれると、検索で調べた目の位置と、本当の目の位置が違ってしまう。遠くの物の角から見えるかが変わるので、小さくする
	protected static const float WATCHER_SHIFT_MAX_M = 0.3;
	protected static const int TRIED_MIN = 4;
	// 撃つ位置は、今の版では 0.75〜0.85、射線の判定を外した版では 0〜0.23 が見えた。
	// 隠れ場所は、今の版では 0〜0.13、隠れる判定を外した版では、0.3〜0.4 が見えた。HIDE_TOWN では 0.13 で、見分けられない (1.9.0.37、2026-12-23)
	protected static const float FIRE_SEEN_MIN = 0.5;
	protected static const float HIDE_SEEN_MAX = 0.2;
	protected static const int STEPS_MAX = 80;
	protected static const int POSE_STEPS = 24;
	protected static const float SEEN_RECENT_S = 0.6;

	protected SKM_EHidePurpose m_ePurpose;
	protected IEntity m_Watcher;
	protected IEntity m_Hider;
	protected vector m_vSite;
	protected vector m_vWatcherPos;
	protected ref array<ref SKM_HidingSpot> m_aSpots = {};
	// 最初と最後は、開けた場所。その間に、隠れる位置と、撃つ位置を、順に回る
	protected ref array<vector> m_aPlaces = {};
	protected ref array<vector> m_aWatchedFrom = {};
	protected ref array<ECharacterStance> m_aStances = {};
	protected ref array<bool> m_aShouldSee = {};
	protected ref array<string> m_aLabels = {};
	protected int m_iPlace;
	protected int m_iStep;
	protected int m_iSeen;
	protected int m_iSamples;
	protected float m_fShiftM;
	protected float m_fWatcherShiftM;
	protected int m_iHideTried;
	protected int m_iHideSeen;
	protected int m_iFireTried;
	protected int m_iFireSeen;
	protected int m_iBuildingFireSeen;
	protected int m_iHideDisplaced;
	protected int m_iFireDisplaced;
	protected int m_iDisplacedSeen;
	protected int m_iBlindSides;
	protected vector m_vBlindFrom;
	protected bool m_bOverlap;
	protected vector m_vTrunkNear;

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		string kind = m_sName;
		if (kind.StartsWith("HIDE_FIRE_"))
		{
			m_ePurpose = SKM_EHidePurpose.HIDE_AND_FIRE;
			kind.Replace("HIDE_FIRE_", "");
		}
		else
		{
			kind.Replace("HIDE_", "");
		}

		vector open;
		if (!FindSite(kind, m_vSite) || !FindOpenLine(open))
		{
			Fail("no site");
			return;
		}

		AddPlace(open, m_vWatcherPos, ECharacterStance.STAND, true, OPEN);
		// 建物の中に出さないように、開けた場所に出す
		m_Group = SpawnHoldingFire(GROUP_US, open);
		m_EnemyGroup = SpawnHoldingFire(GROUP_USSR, m_vWatcherPos);
		if (!GetUtility(m_Group) || !GetUtility(m_EnemyGroup))
		{
			Fail("no group");
			return;
		}

		m_Queue.CallLater(Load, 12000);
	}

	//------------------------------------------------------------------------------------------------
	protected void Load()
	{
		KeepAwake(m_Group);
		KeepAwake(m_EnemyGroup);
		m_Hider = KeepOne(m_Group);
		m_Watcher = KeepOne(m_EnemyGroup);
		if (!m_Hider || !m_Watcher)
		{
			Fail("no soldiers");
			return;
		}

		LoadNavmesh(m_vSite, m_Hider);
		m_Queue.CallLater(Search, LOAD_MS);
	}

	//------------------------------------------------------------------------------------------------
	//! 敵の兵士の位置と、そこから見通せる、場所の近くの点を探す。見通せる点がないと、見えなかったことが、隠れたためだと言えない
	protected bool FindOpenLine(out vector open)
	{
		for (int angle = 7; angle < 360; angle += 15)
		{
			m_vWatcherPos = m_vSite + Vector(Math.Sin(angle * Math.DEG2RAD), 0, Math.Cos(angle * Math.DEG2RAD)) * WATCHER_M;
			m_vWatcherPos[1] = GetGame().GetWorld().GetSurfaceY(m_vWatcherPos[0], m_vWatcherPos[2]);
			if (m_vWatcherPos[1] < 1)
				continue;

			if (FindOpenPoint(m_vWatcherPos, open))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool FindOpenPoint(vector watchedFrom, out vector open)
	{
		for (float along = 0.95; along > 0.5; along -= 0.05)
		{
			open = vector.Lerp(watchedFrom, m_vSite, along);
			open[1] = GetGame().GetWorld().GetSurfaceY(open[0], open[2]);
			if (IsOpen(watchedFrom, open, 0.5) && IsOpen(watchedFrom, open, 1) && IsOpen(watchedFrom, open, 1.6))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsOpen(vector watchedFrom, vector pos, float heightM)
	{
		TraceParam trace = new TraceParam();
		trace.Start = watchedFrom + Vector(0, 1.6, 0);
		trace.End = pos + Vector(0, heightM, 0);
		trace.LayerMask = -1;
		trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		return GetGame().GetWorld().TraceMove(trace, null) >= 1;
	}

	//------------------------------------------------------------------------------------------------
	protected void AddPlace(vector pos, vector watchedFrom, ECharacterStance stance, bool shouldSee, string label)
	{
		m_aPlaces.Insert(pos);
		m_aWatchedFrom.Insert(watchedFrom);
		m_aStances.Insert(stance);
		m_aShouldSee.Insert(shouldSee);
		m_aLabels.Insert(label);
	}

	//------------------------------------------------------------------------------------------------
	protected void Search()
	{
		if (!m_Hider || !m_Watcher)
		{
			Fail("no soldiers");
			return;
		}

		SKM_Threat threat = SKMT_Threat.At(m_vWatcherPos);

		LogSearchTime(m_ePurpose, threat, m_vSite, m_Hider);
		AddSpots(threat, m_vWatcherPos, SPOTS_MAX);
		if (m_ePurpose == SKM_EHidePurpose.HIDE_AND_FIRE)
			AddAround();

		if (m_aSpots.IsEmpty())
		{
			Fail("no spots");
			return;
		}

		if (m_bOverlap)
		{
			Fail("spots overlap");
			return;
		}

		// 本体の遮蔽物だけでも、見えない場所は見つかる。木や茂みと、建物の候補が出なくなったことに、気づけるようにする
		if (m_sName == "HIDE_BUSH" && !HasKind(SKM_EHideKind.PLANT) || m_sName == "HIDE_TOWN" && !HasKind(SKM_EHideKind.BUILDING))
		{
			Fail("expected kind is missing");
			return;
		}

		if (m_sName == "HIDE_GROVE" && !HasTree())
		{
			Fail("no spot behind a tree");
			return;
		}

		// 見る側の目が、最後まで働いていたことを、確かめる
		AddPlace(m_aPlaces[0], m_vWatcherPos, ECharacterStance.STAND, true, OPEN);

		// 自分で動くと、置いた場所から離れる。見る側の AI は、止めない。止めると、知覚も止まり、開けた場所の兵士も見えない
		// (1.9.0.37、2026-12-23)
		ChimeraCharacter.Cast(m_Hider).GetCharacterController().GetAIControlComponent().DeactivateAI();
		// 見る側は、敵に気づくと歩き出し、置き直すまでの1秒で 2〜3 m 動く。知覚を止めずに、足だけを止める
		ChimeraCharacter.Cast(m_Watcher).GetCharacterController().SetDisableMovementControls(true);
		m_Queue.CallLater(Step, STEP_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	// 街では、1つの方向の敵を撃てる場所が、数か所しかない。敵を、周りのいくつもの方向に置いて、数をそろえる
	protected void AddAround()
	{
		for (int angle = 0; angle < 360 && m_aSpots.Count() < SPOTS_MAX_AROUND; angle += 15)
		{
			vector pos = m_vSite + Vector(Math.Sin(angle * Math.DEG2RAD), 0, Math.Cos(angle * Math.DEG2RAD)) * WATCHER_M;
			pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
			vector open;
			if (pos[1] < 1 || !FindOpenPoint(pos, open))
				continue;

			AddSpots(SKMT_Threat.At(pos), pos, SPOTS_PER_SIDE, open);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void AddSpots(notnull SKM_Threat threat, vector watchedFrom, int maxSpots, vector sideOpen = vector.Zero)
	{
		array<ref SKM_HidingSpot> spots = {};
		SKM_HidingSpotSearch search = new SKM_HidingSpotSearch(m_ePurpose, threat, m_vSite, AIPathfindingComponent.Cast(m_Hider.FindComponent(AIPathfindingComponent)));
		search.SKMT_Run(maxSpots, spots);
		foreach (SKM_HidingSpot spot : spots)
		{
			if (sideOpen != vector.Zero)
				AddPlace(sideOpen, watchedFrom, ECharacterStance.STAND, true, SIDE_OPEN);

			sideOpen = vector.Zero;
			if (Overlaps(spot))
				m_bOverlap = true;

			m_aSpots.Insert(spot);
			string kind = typename.EnumToString(SKM_EHideKind, spot.m_eKind);
			if (m_ePurpose == SKM_EHidePurpose.HIDE_AND_FIRE)
				SKMT_Log.Line(string.Format("HIDEFIRE,%1,stance=%2,sideways=%3", m_sName, typename.EnumToString(ECharacterStance, spot.m_eHideStance), vector.Distance(spot.m_vPos, spot.m_vFirePos)));

			AddPlace(spot.m_vPos, watchedFrom, spot.m_eHideStance, false, kind);
			if (m_ePurpose == SKM_EHidePurpose.HIDE_AND_FIRE)
				AddPlace(spot.m_vFirePos, watchedFrom, ECharacterStance.STAND, true, kind + "_FIRE");
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 同時に押さえている場所と、隠れる位置か撃つ位置が重なるか
	protected bool Overlaps(notnull SKM_HidingSpot spot)
	{
		foreach (SKM_HidingSpot other : m_aSpots)
		{
			if (vector.Distance(spot.m_vPos, other.m_vPos) < SPACING_M)
				return true;

			if (m_ePurpose == SKM_EHidePurpose.HIDE)
				continue;

			if (vector.Distance(spot.m_vFirePos, other.m_vFirePos) < SPACING_M || vector.Distance(spot.m_vFirePos, other.m_vPos) < SPACING_M || vector.Distance(spot.m_vPos, other.m_vFirePos) < SPACING_M)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasKind(SKM_EHideKind kind)
	{
		foreach (SKM_HidingSpot spot : m_aSpots)
		{
			if (spot.m_eKind == kind)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 木の陰の場所があるか。種類では、木と茂みを見分けられない
	protected bool HasTree()
	{
		foreach (SKM_HidingSpot spot : m_aSpots)
		{
			m_iTrees = 0;
			m_iBushes = 0;
			m_vTrunkNear = spot.m_vPos;
			GetGame().GetWorld().QueryEntitiesBySphere(spot.m_vPos, 1.5, CountTrunk);
			if (spot.m_eKind == SKM_EHideKind.PLANT && m_iTrees > 0 && m_iBushes == 0)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	// 枝の届く範囲では、離れた木も拾うので、幹の位置で見る
	protected bool CountTrunk(IEntity entity)
	{
		if (vector.DistanceXZ(entity.GetOrigin(), m_vTrunkNear) < 1.5)
			CountEntity(entity);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity KeepOne(notnull SCR_AIGroup group)
	{
		array<AIAgent> agents = {};
		group.GetAgents(agents);
		IEntity kept;
		foreach (AIAgent agent : agents)
		{
			IEntity body = agent.GetControlledEntity();
			if (body && kept)
				SCR_EntityHelper.DeleteEntityAndChildren(body);
			else if (body)
				kept = body;
		}

		return kept;
	}

	//------------------------------------------------------------------------------------------------
	protected void Step()
	{
		if (!m_Hider || !m_Watcher)
		{
			Fail("soldier lost");
			return;
		}

		// 置いた場所から、滑り落ちたり、押し出されたりするので、置き直し続ける
		if (m_iStep % 4 == 0)
		{
			Put(m_Watcher, m_aWatchedFrom[m_iPlace], m_aPlaces[m_iPlace]);
			Put(m_Hider, m_aPlaces[m_iPlace], m_aWatchedFrom[m_iPlace]);
			SetStance(m_Hider, m_aStances[m_iPlace]);
		}

		// 見る側は、敵に気づくと伏せる。目が下がると、間の草や地面で見えなくなり、隠れた場所のためだと言えないので、
		// 立たせ続け、立っている間だけを数える
		SetStance(m_Watcher, ECharacterStance.STAND);
		bool standing = ChimeraCharacter.Cast(m_Watcher).GetCharacterController().GetStance() == ECharacterStance.STAND;
		m_iStep++;
		int settle = SETTLE_STEPS;
		if (m_iPlace == 0 || m_aWatchedFrom[m_iPlace] != m_aWatchedFrom[m_iPlace - 1])
			settle = SETTLE_STEPS_MOVED;

		PerceptionComponent perception = PerceptionComponent.Cast(m_Watcher.FindComponent(PerceptionComponent));
		BaseTarget target = perception.FindTargetPerceptionObject(m_Hider);
		// 求めた姿勢になっていないと、低い姿勢のまま「見えない」と数えてしまう。
		// 物のすぐ陰では、本体が、伏せるのを断ることがある (1.9.0.37、2026-12-23)。実際の兵士も伏せられないので、そのままの姿勢で数える
		ECharacterStance stance = ChimeraCharacter.Cast(m_Hider).GetCharacterController().GetStance();
		bool posed = stance == m_aStances[m_iPlace] || m_aStances[m_iPlace] == ECharacterStance.PRONE && m_iStep > settle + POSE_STEPS;
		if (m_iStep > settle && standing && posed)
		{
			m_iSamples++;
			m_fShiftM = Math.Max(m_fShiftM, vector.Distance(m_Hider.GetOrigin(), m_aPlaces[m_iPlace]));
			m_fWatcherShiftM = Math.Max(m_fWatcherShiftM, vector.DistanceXZ(m_Watcher.GetOrigin(), m_aWatchedFrom[m_iPlace]));
			if (target && target.GetTimeSinceSeen() < SEEN_RECENT_S)
				m_iSeen++;
		}

		if (m_iSamples < SAMPLES)
		{
			if (m_iStep >= settle + STEPS_MAX)
				Fail(string.Format("soldiers did not take the stance,place=%1,samples=%2,watcher=%3,hider=%4", m_iPlace, m_iSamples, standing, posed));

			return;
		}

		float seenShare = m_iSeen / (float)m_iSamples;
		SKMT_Log.Line(string.Format("HIDEPLACE,%1,%2,%3,stance=%4,is=%9,distance=%5,seen=%6,shift=%7,watcherShift=%8", m_sName, m_iPlace, m_aLabels[m_iPlace], typename.EnumToString(ECharacterStance, m_aStances[m_iPlace]), vector.Distance(m_aWatchedFrom[m_iPlace], m_aPlaces[m_iPlace]), seenShare, m_fShiftM, m_fWatcherShiftM, typename.EnumToString(ECharacterStance, stance)));
		if (!CountPlace(seenShare))
			return;

		m_iStep = 0;
		m_iSeen = 0;
		m_iSamples = 0;
		m_fShiftM = 0;
		m_fWatcherShiftM = 0;
		m_iPlace++;
		while (m_vBlindFrom != vector.Zero && m_iPlace < m_aPlaces.Count() && m_aWatchedFrom[m_iPlace] == m_vBlindFrom)
		{
			m_iPlace++;
		}

		if (m_iPlace >= m_aPlaces.Count())
			Judge();
	}

	//------------------------------------------------------------------------------------------------
	protected bool CountPlace(float seenShare)
	{
		if (m_aLabels[m_iPlace] == SIDE_OPEN)
		{
			if (seenShare > 0.5 && m_fWatcherShiftM <= WATCHER_SHIFT_MAX_M)
				return true;

			// 線では見通せても、間の草などで、まったく見えない方向がある。隠れたためか、見分けられない。
			// 見る側が物に押し出される方向では、検索が遮られると見た物の横から見えてしまう (1.9.0.37、2026-12-23)
			m_iBlindSides++;
			m_vBlindFrom = m_aWatchedFrom[m_iPlace];
			return true;
		}

		if (m_aLabels[m_iPlace] == OPEN)
		{
			if (seenShare > 0.5)
				return true;

			Fail("not seen in the open");
			return false;
		}

		// 物のすぐ陰で伏せると、置いた直後に 1 m ほど動き、陰から出ることがある (1.9.0.37、2026-12-23)。
		// 体が物に当たって、押し出されると見ている。
		// 調べた場所にいない兵士では、その場所の良し悪しが分からない
		bool seen = seenShare > 0.2;
		if (m_fShiftM > SHIFT_MAX_M || m_fWatcherShiftM > WATCHER_SHIFT_MAX_M)
		{
			if (m_aShouldSee[m_iPlace])
				m_iFireDisplaced++;
			else
				m_iHideDisplaced++;

			if (seen)
				m_iDisplacedSeen++;

			return true;
		}

		if (m_aShouldSee[m_iPlace])
		{
			m_iFireTried++;
			if (seen)
				m_iFireSeen++;

			if (seen && m_aLabels[m_iPlace].StartsWith("BUILDING"))
				m_iBuildingFireSeen++;
		}
		else
		{
			m_iHideTried++;
			if (seen)
				m_iHideSeen++;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	// すべての場所では、求めない。隠れる場所は、葉のすき間から見えることがある。撃つ位置は、間の草で見えないことがある
	protected void Judge()
	{
		SKMT_Log.Line(string.Format("HIDE,case=%1,spots=%2,hideSeen=%3/%4,fireSeen=%5/%6,buildingFireSeen=%7,blindSides=%8,displacedSeen=%9", m_sName, m_aSpots.Count(), m_iHideSeen, m_iHideTried, m_iFireSeen, m_iFireTried, m_iBuildingFireSeen, m_iBlindSides, string.Format("%1/%2", m_iDisplacedSeen, m_iHideDisplaced + m_iFireDisplaced)));
		if (m_iHideTried < TRIED_MIN || m_ePurpose == SKM_EHidePurpose.HIDE_AND_FIRE && m_iFireTried < TRIED_MIN)
			Fail("too few places tried");
		else if (m_iHideDisplaced > m_iHideTried || m_iFireDisplaced > m_iFireTried)
			Fail("too many places displaced");
		else if (m_iHideTried * HIDE_SEEN_MAX < m_iHideSeen)
			Fail("hiding spots are visible");
		else if (m_iFireTried * FIRE_SEEN_MIN > m_iFireSeen)
			Fail("firing positions are blocked");
		else if (m_sName == "HIDE_FIRE_TOWN" && m_iBuildingFireSeen == 0)
			Fail("no firing position at a building corner");
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected void Put(notnull IEntity body, vector pos, vector lookAt)
	{
		vector dir = lookAt - pos;
		dir[1] = 0;
		vector transform[4];
		Math3D.DirectionAndUpMatrix(dir.Normalized(), vector.Up, transform);
		transform[3] = pos;
		BaseGameEntity.Cast(body).Teleport(transform);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetStance(notnull IEntity body, ECharacterStance stance)
	{
		CharacterControllerComponent controller = ChimeraCharacter.Cast(body).GetCharacterController();
		if (controller.GetStance() == stance)
			return;

		if (stance == ECharacterStance.STAND)
			controller.SetStanceChange(ECharacterStanceChange.STANCECHANGE_TOERECTED);
		else if (stance == ECharacterStance.CROUCH)
			controller.SetStanceChange(ECharacterStanceChange.STANCECHANGE_TOCROUCH);
		else
			controller.SetStanceChange(ECharacterStanceChange.STANCECHANGE_TOPRONE);
	}
}
