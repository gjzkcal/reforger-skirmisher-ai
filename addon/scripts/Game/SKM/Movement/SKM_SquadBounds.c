//! 区切って移動する分隊の、兵士1人の、今の区切り
class SKM_BoundLeg : Managed
{
	protected static const float ARRIVED_M = 5;

	SCR_ChimeraAIAgent m_Soldier;
	ref SKM_MoveToSpotBehavior m_Move;
	ref SKM_HoldSpotBehavior m_Hold;
	vector m_vPos;

	//------------------------------------------------------------------------------------------------
	bool IsMoving()
	{
		return m_Soldier && m_Move && !m_Move.HasEnded();
	}

	//------------------------------------------------------------------------------------------------
	//! 移り終えたか。着けずに終わったときは偽
	bool HasArrived()
	{
		if (!m_Soldier || IsMoving() || !m_Soldier.GetControlledEntity())
			return false;

		return vector.DistanceXZ(m_Soldier.GetControlledEntity().GetOrigin(), m_vPos) <= GetArrivedM();
	}

	//------------------------------------------------------------------------------------------------
	protected float GetArrivedM()
	{
		return ARRIVED_M;
	}

	//------------------------------------------------------------------------------------------------
	void Clear()
	{
		// 死んだ兵士の AI は、エンティティごと消える。その後で、足した行動を終わらせると、エンジンが、消えたメモリに触れて落ちる
		// (1.9.0.37、2026-12-25 に、専用サーバーで、ヒープの破損で落ちた)
		if (m_Soldier && m_Move && !m_Move.HasEnded())
			m_Move.Fail();

		if (m_Soldier && m_Hold && !m_Hold.HasEnded())
			m_Hold.Complete();
	}
}

enum SKM_EBoundPhase
{
	NONE = 0,	//!< 区切って移動していない
	MOVE,		//!< 次の場所へ移っている
	WATCH		//!< 着いた場所で隠れて、周りを見ている
}

//! 次の区切りで、何をするか
enum SKM_EBoundPlan
{
	NONE = 0,	//!< まだ決まっていない
	SPOTS,		//!< 身を隠せる場所へ移る
	DASH,		//!< 開けた場所を渡る
	FINISH		//!< 残りが短いので、本体の隊形の移動に戻す
}

//! 接敵間近の分隊に、身を隠せる場所の間を、区切って移動させる。分隊ごとに1つ持つ。
//! ウェイポイントには触れない。分隊の移動の行動は動かしたまま、兵士に、それより優先される行動を足して、途中の場所へ寄らせる。
//! ウェイポイントを割り込ませる方法にしないのは、シナリオの側からも見える一覧が変わることと、守る行動などが、割り込みで
//! 取り消されることのため (本体は、今のウェイポイントが変わると、そのウェイポイントの行動を取り消す。1.9.0.37、2026-12-24 に読んで確かめた)。
//! 移動の行動がなくなれば、足した行動も終わるので、「停止」の命令で、そのまま止まる
class SKM_SquadBounds
{
	protected static const float UPDATE_INTERVAL_MS = 500;
	// 検索が終わるのを待つ間は、早めに見に来る。検索は、ふつう数フレームで終わる
	static const float SEARCHING_INTERVAL_MS = 100;
	// 隠れる場所に着いた後、周りを見る時間
	protected static const float WATCH_MS = 4000;
	// 進めなくなった兵士を、待つ上限
	protected static const float MOVE_MAX_MS = 30000;
	// 目的地が、これより近ければ、隊形の移動に戻し、本体にウェイポイントを終わらせる
	protected static const float FINAL_M = 35;
	protected static const float LATERAL_M = 25;
	protected static const float DASH_M = 50;
	protected static const float DASH_SPACING_M = 4;
	// 道のうち、これより多くが敵から見えるなら、立って全力で走る。少なければ、しゃがんで動く
	protected static const float EXPOSED_SHARE = 0.5;
	// 歩ける場所のデータの読み込みを待って、探し直す回数。候補ごとではなく、計画ごとに数える。読み込みは、周りの候補の分も進む
	protected static const int INCOMPLETE_RETRIES = 2;
	// 読み込みを待っている間の検索の結果は、この間、使い回される
	protected static const float INCOMPLETE_WAIT_MS = 2000;
	// 横にずらした所の高さが、これより違えば、橋の下や、崖の下とみなす
	protected static const float LEVEL_MAX_M = 3;
	// ウェイポイントが、これより動かされたら、道筋を写し直す
	protected static const float DESTINATION_MOVED_M = 10;
	// 分隊の位置を、道筋の上で探す範囲。進み具合から、前後にこれだけ
	protected static const float PROGRESS_WINDOW_M = 30;
	// 場所を人数分押さえられないときに、次の更新で呼び直す回数。検索は、2秒に1回までなので、それより長く待つ
	protected static const int TAKE_RETRIES = 5;
	// 区切り1回で、道筋の上を、これだけも進まないことが続いたら、その移動では、区切るのをやめて、本体に任せる
	protected static const float PROGRESS_MIN_M = 10;
	protected static const int STUCK_MAX = 2;

	protected SKM_EBoundPhase m_ePhase;
	protected float m_fNextUpdateMs;
	protected float m_fPhaseMs;
	protected SCR_AIMoveActivity m_Activity;
	protected SCR_AIMoveActivity m_GaveUp;
	protected vector m_vGaveUpDestination;
	protected ref array<ref SKM_BoundLeg> m_aLegs = {};
	protected ref SKM_BoundRoute m_Route;
	protected vector m_vDestination;
	protected vector m_vCenter;
	protected bool m_bDashing;
	protected int m_iBounds;
	protected int m_iDashes;
	// 分隊と、今の区切りの行き先の、道筋の始まりからの長さ。行き先は、道筋から横にずらすことがあるので、位置から逆算しない
	protected float m_fProgressM;
	protected float m_fCenterM;
	// 前の区切りが終わったときの、分隊の進み具合
	protected float m_fStuckFromM;
	protected int m_iStuck;
	// 時間切れまでに着けなかった兵士。塀の向こうで動けないことなどがあり、毎回待つと、分隊の全員が、区切りのたびに足を止める
	protected ref array<SCR_ChimeraAIAgent> m_aLate = {};

	// 次の区切りの計画。検索は、分隊ごとに2秒に1回までなので、着いてから探し始めると、開けた場所で待つことになる。移っている間に、先に探す
	protected int m_iCandidate;
	protected int m_iRetries;
	protected float m_fPlanAfterMs;
	protected SKM_EBoundPlan m_ePlan;
	protected vector m_vPlannedCenter;
	protected float m_fPlannedM;
	protected int m_iTakeTries;

	//------------------------------------------------------------------------------------------------
	SKM_EBoundPhase GetPhase()
	{
		return m_ePhase;
	}

	//------------------------------------------------------------------------------------------------
	//! 本体が、分隊の行動を選び直すたびに呼ぶ (1秒に数回)
	//! \return 今の移動を、最初から組み立て直す必要があるか
	bool Update(notnull SCR_AIGroupUtilityComponent utility, SCR_AIActionBase activity, bool starting, float nowMs)
	{
		// 行動が始まるときは、間引かない。前の移動の道筋と区切りを、次の移動に持ち越さないため
		if ((nowMs < m_fNextUpdateMs && !starting) || !Replication.IsServer() || !utility.m_Owner)
			return false;

		m_fNextUpdateMs = nowMs + UPDATE_INTERVAL_MS;
		SCR_AIMoveActivity move = SCR_AIMoveActivity.Cast(activity);
		vector destination;
		if (starting || !MayBound(utility, move) || !GetDestination(move, destination))
			return Stop(utility, move, "not allowed");

		if (vector.DistanceXZ(destination, m_vGaveUpDestination) > DESTINATION_MOVED_M)
			m_GaveUp = null;

		if (move == m_GaveUp)
			return Stop(utility, move, "gave up");

		array<SCR_ChimeraAIAgent> soldiers = {};
		GetSoldiers(utility, soldiers);
		if (soldiers.IsEmpty())
			return Stop(utility, move, "nobody awake");

		// 前の移動の行動は、消えて null になっていることがある
		if (m_Route && (m_Activity != move || vector.DistanceXZ(destination, m_vDestination) > DESTINATION_MOVED_M))
			return Stop(utility, move, "order changed");

		ForgetArrived();
		vector squadPos = FindMiddle(soldiers);
		if (m_Route)
			m_fProgressM = m_Route.FindAlong(squadPos, m_fProgressM - PROGRESS_WINDOW_M, Math.Max(m_fProgressM, m_fCenterM) + PROGRESS_WINDOW_M);

		if (m_ePhase == SKM_EBoundPhase.MOVE && (!IsAnyMoving(utility) || nowMs - m_fPhaseMs >= MOVE_MAX_MS))
		{
			// 着けなかった兵士も、その場で隠れて、周りを見てから、次へ移す
			if (EndMoves(utility, IsAnyMoving(utility)))
				m_bDashing = false;

			SetPhase(SKM_EBoundPhase.WATCH, nowMs);
			if (IsStuck())
				return GiveUp(utility, move, destination, "no progress");
		}

		// 途中の兵士を、呼び戻さない。今の区切りは、終わらせる
		if (m_ePhase != SKM_EBoundPhase.MOVE && vector.DistanceXZ(squadPos, destination) <= FINAL_M)
			return Stop(utility, move, "near destination");

		m_Activity = move;
		if (!FindRoute(utility, soldiers, destination))
			return false;

		if (HurryWhileSearching(utility, nowMs))
			return false;

		bool mayStart = m_ePhase != SKM_EBoundPhase.MOVE;
		if (m_ePhase == SKM_EBoundPhase.WATCH && !m_bDashing && nowMs - m_fPhaseMs < WATCH_MS)
			mayStart = false;

		if (!mayStart && m_ePlan != SKM_EBoundPlan.NONE)
			return false;

		if (m_ePlan == SKM_EBoundPlan.NONE)
			Plan(utility, soldiers, squadPos, nowMs);

		HurryWhileSearching(utility, nowMs);
		if (!mayStart || m_ePlan == SKM_EBoundPlan.NONE)
			return false;

		if (m_ePlan == SKM_EBoundPlan.FINISH)
			return GiveUp(utility, move, destination, "near destination");

		SKM_Threat threat = FindThreat(utility, squadPos, m_vPlannedCenter);
		if (!threat)
			return false;

		if (m_ePlan == SKM_EBoundPlan.DASH)
			Dash(utility, soldiers, threat, squadPos, nowMs);
		else
			MoveToSpots(utility, soldiers, threat, squadPos, nowMs);

		// 計画のときの結果が古くなっていると、動き出すときに、探し直す
		HurryWhileSearching(utility, nowMs);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 検索の途中なら、終わったらすぐ進めるように、次の更新を早める
	//! \return 検索の途中か
	protected bool HurryWhileSearching(notnull SCR_AIGroupUtilityComponent utility, float nowMs)
	{
		if (!utility.SKM_GetHidingSpots().IsSearching())
			return false;

		m_fNextUpdateMs = nowMs + SEARCHING_INTERVAL_MS;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool MayBound(notnull SCR_AIGroupUtilityComponent utility, SCR_AIMoveActivity move)
	{
		if (!move || move.GetActionState() != EAIActionState.RUNNING || !SKM_Settings.Get().m_bMovement)
			return false;

		// 撃ち始めた後、敵が見えないまま、撃つ位置で待っている兵士を、歩かせない。待つ行動は、区切った移動の行動に負ける
		if (utility.SKM_GetState().GetStage() != SKM_EAlertStage.CONTACT_NEAR || utility.SKM_GetEngage().IsActive() || utility.SKM_GetEngage().KeepsPosts())
			return false;

		// プレイヤーの、強制の命令など。撃たれても足を止めずに進ませるものなので、本体のまま、まっすぐ行かせる
		if (move.EvaluatePriorityLevel() > SCR_AIActionBase.PRIORITY_LEVEL_NORMAL)
			return false;

		// 本体が、車両に乗って行くことを選ぶ移動
		if (!utility.SKM_GetMovement().CanRestartMove(utility, move))
			return false;

		return !HasPassenger(utility);
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasPassenger(notnull SCR_AIGroupUtilityComponent utility)
	{
		foreach (SCR_AIInfoComponent info : utility.m_aInfoComponents)
		{
			if (info && info.HasUnitState(EUnitState.IN_VEHICLE))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool GetDestination(notnull SCR_AIMoveActivity move, out vector destination)
	{
		IEntity entity = move.m_Entity.m_Value;
		if (entity)
		{
			destination = entity.GetOrigin();
			// 人や車両を追う移動では、目的地が動く
			return AIWaypoint.Cast(entity) != null;
		}

		destination = move.m_vPosition.m_Value;
		return destination != vector.Zero;
	}

	//------------------------------------------------------------------------------------------------
	protected void GetSoldiers(notnull SCR_AIGroupUtilityComponent utility, notnull array<SCR_ChimeraAIAgent> soldiers)
	{
		foreach (SCR_AIInfoComponent info : utility.m_aInfoComponents)
		{
			SCR_ChimeraAIAgent soldier = SKM_SquadAlertSensors.GetActiveAgent(info);
			if (soldier && CanBound(utility, soldier))
				soldiers.Insert(soldier);
		}
	}

	//------------------------------------------------------------------------------------------------
	// 休止している兵士と、意識のない兵士は、行動を選び直さないので、足しても動かず、足した行動も終わらない
	bool CanBound(notnull SCR_AIGroupUtilityComponent utility, SCR_ChimeraAIAgent soldier)
	{
		if (!soldier || !SKM_SquadAlertSensors.GetActiveAgent(soldier.m_InfoComponent))
			return false;

		IEntity body = soldier.GetControlledEntity();
		return body && !utility.SKM_GetMovement().IsPlayer(body);
	}

	//------------------------------------------------------------------------------------------------
	// 分隊長の位置は使わない。プレイヤーの分隊では、分隊長は、命令を出した場所に残っている
	protected vector FindMiddle(notnull array<SCR_ChimeraAIAgent> soldiers)
	{
		vector sum;
		int count;
		bool allLate = IsAllLate(soldiers);
		foreach (SCR_ChimeraAIAgent soldier : soldiers)
		{
			if (!allLate && m_aLate.Contains(soldier))
				continue;

			sum = sum + soldier.GetControlledEntity().GetOrigin();
			count++;
		}

		return sum * (1.0 / count);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsAllLate(notnull array<SCR_ChimeraAIAgent> soldiers)
	{
		foreach (SCR_ChimeraAIAgent soldier : soldiers)
		{
			if (!m_aLate.Contains(soldier))
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 遅れていても、自分の場所に着いた兵士は、また待つ
	protected void ForgetArrived()
	{
		foreach (SKM_BoundLeg leg : m_aLegs)
		{
			if (m_aLate.Contains(leg.m_Soldier) && leg.HasArrived())
				m_aLate.RemoveItem(leg.m_Soldier);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 道筋が決まっているか。決まっていなければ、本体が計算したものを写す。写せない間は、本体の隊形の移動に任せる。
	//! 目的地へまっすぐ向かわせると、川や海に突き当たる
	protected bool FindRoute(notnull SCR_AIGroupUtilityComponent utility, notnull array<SCR_ChimeraAIAgent> soldiers, vector destination)
	{
		if (m_Route)
			return true;

		SKM_BoundRoute route = new SKM_BoundRoute();
		// 分隊 (AIGroup) の道筋は、いつも空だった (1.9.0.37、2026-12-24)。目的地までの道筋を持つのは、隊形の先頭の兵士だけ
		foreach (SCR_ChimeraAIAgent soldier : soldiers)
		{
			if (!route.Capture(soldier, destination))
				continue;

			m_Route = route;
			m_vDestination = destination;
			// 道筋を持つ兵士は、その道筋の上にいる。分隊の真ん中で測ると、折り返す道筋で、先の区間を選びうる
			m_fProgressM = route.FindAlong(soldier.GetControlledEntity().GetOrigin());
			m_fCenterM = m_fProgressM;
			// 区切りの後の進み具合は、分隊の真ん中で測る。先頭の兵士の位置と比べると、最初の区切りで、進んでいないとみなしうる
			m_fStuckFromM = route.FindAlong(FindMiddle(soldiers), m_fProgressM - PROGRESS_WINDOW_M, m_fProgressM);
			SKM_Log.Line(string.Format("BOUND,ROUTE,points=%1,squad=%2", route.GetCount(), utility.m_Owner));
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsStuck()
	{
		if (m_fProgressM - m_fStuckFromM < PROGRESS_MIN_M)
			m_iStuck++;
		else
			m_iStuck = 0;

		m_fStuckFromM = m_fProgressM;
		return m_iStuck >= STUCK_MAX;
	}

	//------------------------------------------------------------------------------------------------
	//! 次に寄る所 (center) で、どこからの敵から隠れるか。
	//! 方向だけの敵を、分隊の今の位置から置くと、開けた所で遠くに寄るときに、寄る所のほうが、敵より先になりうる
	protected SKM_Threat FindThreat(notnull SCR_AIGroupUtilityComponent utility, vector squadPos, vector center)
	{
		SKM_Threat threat = SKM_Threat.FromKnownEnemies(utility, center);
		if (threat)
			return threat;

		vector dangerPos;
		if (utility.SKM_GetState().GetDangerPos(dangerPos))
			threat = SKM_Threat.FromDirection(center, Towards(squadPos, center, dangerPos));

		if (!threat)
			threat = SKM_Threat.FromDirection(center, Towards(squadPos, center, m_vDestination));

		return threat;
	}

	//------------------------------------------------------------------------------------------------
	//! center から target への向き。center が target を通り過ぎていれば、分隊から見た向き。敵は、覚えた所より先にいることが多い
	protected static vector Towards(vector squadPos, vector center, vector target)
	{
		vector fromSquad = target - squadPos;
		vector fromCenter = target - center;
		fromSquad[1] = 0;
		fromCenter[1] = 0;
		if (vector.Dot(fromSquad, fromCenter) <= 0)
			return fromSquad;

		return fromCenter;
	}

	//------------------------------------------------------------------------------------------------
	//! 次に寄る場所を、近いほうから1つずつ探す。1回の呼び出しで、検索は1回まで。どこにもなければ、開けた場所を渡る計画にする
	protected void Plan(notnull SCR_AIGroupUtilityComponent utility, notnull array<SCR_ChimeraAIAgent> soldiers, vector squadPos, float nowMs)
	{
		if (nowMs < m_fPlanAfterMs)
			return;

		// 横にずらした所を、遠い所より先に見るのは、開けた区間が短くなる道筋を選ぶため
		array<float> aheads = {35, 35, 35, 60, 60, 60};
		array<float> sides = {0, 1, -1, 0, 1, -1};
		float fromM = m_fCenterM;
		if (m_ePhase == SKM_EBoundPhase.NONE)
			fromM = m_fProgressM;

		float lengthM = m_Route.GetLengthM();
		if (lengthM - fromM < aheads[0])
		{
			m_ePlan = SKM_EBoundPlan.FINISH;
			return;
		}

		SKM_Threat threat;
		vector center;
		while (m_iCandidate < aheads.Count())
		{
			m_fPlannedM = fromM + aheads[m_iCandidate];
			center = CenterAt(m_fPlannedM, sides[m_iCandidate] * LATERAL_M);
			threat = FindThreat(utility, squadPos, center);
			if (!threat)
				return;

			if (m_fPlannedM <= lengthM && (sides[m_iCandidate] == 0 || IsReachable(soldiers[0], threat, m_fPlannedM, center)))
				break;

			m_iCandidate++;
		}

		if (m_iCandidate >= aheads.Count())
		{
			m_fPlannedM = Math.Min(fromM + DASH_M, lengthM);
			m_vPlannedCenter = CenterAt(m_fPlannedM, 0);
			m_ePlan = SKM_EBoundPlan.DASH;
			return;
		}

		bool incomplete;
		int found = utility.SKM_GetHidingSpots().Count(soldiers[0], SKM_EHidePurpose.HIDE, threat, center, incomplete);
		if (found < 0)
			return;

		if (found >= SpotsNeeded(soldiers.Count()))
		{
			m_vPlannedCenter = center;
			m_ePlan = SKM_EBoundPlan.SPOTS;
			return;
		}

		if (incomplete && m_iRetries < INCOMPLETE_RETRIES)
		{
			m_iRetries++;
			m_fPlanAfterMs = nowMs + INCOMPLETE_WAIT_MS;
			return;
		}

		m_iCandidate++;
	}

	//------------------------------------------------------------------------------------------------
	//! 道筋の始まりから alongM の点を、道筋の横に sideM だけずらした所
	protected vector CenterAt(float alongM, float sideM)
	{
		vector direction;
		vector center = m_Route.PointAt(alongM, direction);
		if (sideM == 0)
			return center;

		center = center + Vector(-direction[2], 0, direction[0]) * sideM;
		center[1] = GetGame().GetWorld().GetSurfaceY(center[0], center[2]);
		return center;
	}

	//------------------------------------------------------------------------------------------------
	//! 道筋の始まりから alongM の点と、そこから横にずらした pos の間を、塀や水が隔てていないか
	protected bool IsReachable(notnull SCR_ChimeraAIAgent soldier, notnull SKM_Threat threat, float alongM, vector pos)
	{
		AIPathfindingComponent pathfinding = AIPathfindingComponent.Cast(soldier.GetControlledEntity().FindComponent(AIPathfindingComponent));
		if (!pathfinding)
			return false;

		SKM_HidingSpotSearch search = new SKM_HidingSpotSearch(SKM_EHidePurpose.HIDE, threat, pos, pathfinding);
		return search.IsSameSide(CenterAt(alongM, 0), pos);
	}

	//------------------------------------------------------------------------------------------------
	//! 半分が隠れられれば、残りは、そのそばに伏せる。1回の検索で返る数には上限があるので、大きな分隊でも、それより多くは求めない
	static int SpotsNeeded(int soldiers)
	{
		return Math.Min((soldiers + 1) / 2, SKM_SquadHidingSpots.MAX_SPOTS);
	}

	//------------------------------------------------------------------------------------------------
	protected void ClearPlan()
	{
		m_iCandidate = 0;
		m_iRetries = 0;
		m_iTakeTries = 0;
		m_fPlanAfterMs = 0;
		m_ePlan = SKM_EBoundPlan.NONE;
	}

	//------------------------------------------------------------------------------------------------
	protected void MoveToSpots(notnull SCR_AIGroupUtilityComponent utility, notnull array<SCR_ChimeraAIAgent> soldiers, notnull SKM_Threat threat, vector squadPos, float nowMs)
	{
		int needed = SpotsNeeded(soldiers.Count());
		// 計画してから時間がたつと、検索の結果は捨てられている。割り当てる前に、揃える。
		// 割り当て始めた後は、残りの数しか分からないので、数えない
		if (m_iTakeTries == 0)
		{
			bool incomplete;
			int found = utility.SKM_GetHidingSpots().Count(soldiers[0], SKM_EHidePurpose.HIDE, threat, m_vPlannedCenter, incomplete);
			if (found < 0)
				return;

			if (found < needed)
			{
				ClearPlan();
				return;
			}
		}

		// 数が足りていても、割り当てるときに調べ直して、見えるようになっていれば、配られない。動き出す前に、全員分を揃える
		array<ref SKM_HidingSpot> spots = {};
		int taken;
		foreach (SCR_ChimeraAIAgent taker : soldiers)
		{
			SKM_HidingSpot takenSpot = utility.SKM_GetHidingSpots().Take(taker, SKM_EHidePurpose.HIDE, threat, m_vPlannedCenter);
			spots.Insert(takenSpot);
			if (takenSpot)
				taken++;
		}

		if (taken < needed)
		{
			m_iTakeTries++;
			if (m_iTakeTries < TAKE_RETRIES)
				return;

			// 断られた兵士は、前の区切りの場所に、まだ隠れている。その場所は、手放さない
			foreach (int j, SCR_ChimeraAIAgent holder : soldiers)
			{
				if (spots[j])
					utility.SKM_GetHidingSpots().Release(holder);
			}

			// 同じ所を選び直して、待ち続けないように、次の候補へ進める
			int next = m_iCandidate + 1;
			ClearPlan();
			m_iCandidate = next;
			return;
		}

		StartBound(false, nowMs);
		bool exposed = IsExposed(soldiers[0], squadPos, m_vCenter, threat);
		vector sharedPos = m_vCenter;
		int without;
		foreach (int i, SCR_ChimeraAIAgent soldier : soldiers)
		{
			SKM_HidingSpot spot = spots[i];
			if (spot)
			{
				sharedPos = spot.m_vPos;
				AddLeg(soldier, spot.m_vPos, exposed, HoldStance(spot), threat);
				continue;
			}

			// 前の区切りの場所を持ったままだと、もういない所を、ほかの分隊に使わせない
			utility.SKM_GetHidingSpots().Release(soldier);
			without++;
			vector away = sharedPos - threat.GetPos();
			away[1] = 0;
			vector pos = sharedPos + away.Normalized() * (without * 2.0);
			AddLeg(soldier, StandablePos(soldier, threat, pos, without * 2.0), exposed, ECharacterStance.PRONE, threat);
		}

		SKM_Log.Line(string.Format("BOUND,MOVE,n=%1,soldiers=%2,withoutSpot=%3,center=%4,squad=%5", m_iBounds, soldiers.Count(), without, m_vCenter, utility.m_Owner));
	}

	//------------------------------------------------------------------------------------------------
	//! 動き出さないまま、割り当てた場所を手放す。持ったままだと、ほかの分隊が、そこを使えない
	protected void ReleaseTaken(notnull SCR_AIGroupUtilityComponent utility)
	{
		array<SCR_ChimeraAIAgent> soldiers = {};
		GetSoldiers(utility, soldiers);
		foreach (SCR_ChimeraAIAgent soldier : soldiers)
		{
			utility.SKM_GetHidingSpots().Release(soldier);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 隠れる所が近くにない開けた場所を、横に広がって、止まらずに渡る
	protected void Dash(notnull SCR_AIGroupUtilityComponent utility, notnull array<SCR_ChimeraAIAgent> soldiers, notnull SKM_Threat threat, vector squadPos, float nowMs)
	{
		StartBound(true, nowMs);
		m_iDashes++;
		vector direction = m_vCenter - squadPos;
		direction[1] = 0;
		direction.Normalize();
		vector side = Vector(-direction[2], 0, direction[0]);
		foreach (int i, SCR_ChimeraAIAgent soldier : soldiers)
		{
			utility.SKM_GetHidingSpots().Release(soldier);
			vector pos = m_vCenter + side * ((i - (soldiers.Count() - 1) * 0.5) * DASH_SPACING_M);
			// 続けて渡ることが多い。伏せると、起き上がる間が、余計にかかる
			// 立てない所があれば、道筋に沿って、縦に並べる
			AddLeg(soldier, StandablePos(soldier, threat, pos, i * DASH_SPACING_M), true, ECharacterStance.CROUCH, threat);
		}

		SKM_Log.Line(string.Format("BOUND,DASH,n=%1,center=%2,squad=%3", m_iBounds, m_vCenter, utility.m_Owner));
	}

	//------------------------------------------------------------------------------------------------
	//! 道筋から横にずらした所に立てれば、そこ。水の中や、塀の向こう、橋の外などで、立てなければ、行き先のそばの、道筋の上。
	//! 道筋は、本体が歩ける所だけを通したもの
	//! \param backM 道筋の上に寄せるときに、行き先より手前にずらす長さ。何人も寄せるときに、重ならないようにする
	protected vector StandablePos(notnull SCR_ChimeraAIAgent soldier, notnull SKM_Threat threat, vector pos, float backM)
	{
		vector direction;
		vector onRoute = m_Route.PointAt(m_fCenterM - backM, direction);
		pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
		if (Math.AbsFloat(pos[1] - onRoute[1]) > LEVEL_MAX_M)
			return onRoute;

		AIPathfindingComponent pathfinding = AIPathfindingComponent.Cast(soldier.GetControlledEntity().FindComponent(AIPathfindingComponent));
		if (!pathfinding)
			return onRoute;

		SKM_HidingSpotSearch search = new SKM_HidingSpotSearch(SKM_EHidePurpose.HIDE, threat, pos, pathfinding);
		if (!search.IsSameSide(onRoute, pos))
			return onRoute;

		// 歩ける場所のデータが読み込まれていなければ、立てるかは分からない
		NavmeshWorldComponent navmesh = pathfinding.GetNavmeshComponent();
		if (navmesh && !navmesh.IsTileLoaded(pos))
			return pos;

		vector standable;
		if (search.FindWalkable(pos, standable))
			return standable;

		return onRoute;
	}

	//------------------------------------------------------------------------------------------------
	protected void StartBound(bool dashing, float nowMs)
	{
		ClearLegs();
		m_vCenter = m_vPlannedCenter;
		m_fCenterM = m_fPlannedM;
		m_bDashing = dashing;
		m_iBounds++;
		SetPhase(SKM_EBoundPhase.MOVE, nowMs);
		ClearPlan();
	}

	//------------------------------------------------------------------------------------------------
	protected void AddLeg(notnull SCR_ChimeraAIAgent soldier, vector pos, bool exposed, ECharacterStance holdStance, notnull SKM_Threat threat)
	{
		SCR_AIUtilityComponent utility = soldier.m_UtilityComponent;
		pos[1] = Math.Max(pos[1], GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]));
		SKM_BoundLeg leg = new SKM_BoundLeg();
		leg.m_Soldier = soldier;
		leg.m_vPos = pos;
		leg.m_Move = new SKM_MoveToSpotBehavior(utility, m_Activity, pos, SCR_AIActionBase.PRIORITY_BEHAVIOR_MOVE_INDIVIDUALLY, SCR_AIActionBase.PRIORITY_LEVEL_NORMAL, null, 0.6);
		if (exposed)
			leg.m_Move.SetPace(ECharacterStance.STAND, EMovementType.SPRINT);

		// 待つ行動も、先に足しておく。着いてから足すと、その間に隊形の移動が選ばれ、隠れた所から、数 m 出てしまう
		leg.m_Hold = new SKM_HoldSpotBehavior(utility, m_Activity);
		leg.m_Hold.SetHold(holdStance, threat.GetEye());
		utility.AddAction(leg.m_Move);
		utility.AddAction(leg.m_Hold);
		m_aLegs.Insert(leg);
	}

	//------------------------------------------------------------------------------------------------
	// 立ったまま隠れられる所でも、敵を待つ間は、しゃがむ
	static ECharacterStance HoldStance(notnull SKM_HidingSpot spot)
	{
		if (spot.m_eHideStance == ECharacterStance.STAND)
			return ECharacterStance.CROUCH;

		return spot.m_eHideStance;
	}

	//------------------------------------------------------------------------------------------------
	// 線を何本も引くので、兵士ごとには調べず、分隊の全員を、同じ速さで動かす
	static bool IsExposed(notnull SCR_ChimeraAIAgent soldier, vector from, vector target, notnull SKM_Threat threat)
	{
		AIPathfindingComponent pathfinding = AIPathfindingComponent.Cast(soldier.GetControlledEntity().FindComponent(AIPathfindingComponent));
		if (!pathfinding)
			return true;

		SKM_HidingSpotSearch search = new SKM_HidingSpotSearch(SKM_EHidePurpose.HIDE, threat, target, pathfinding);
		return search.ExposedShare(from, target) > EXPOSED_SHARE;
	}

	//------------------------------------------------------------------------------------------------
	//! 待つ兵士のうち、まだ移っている兵士がいるか
	protected bool IsAnyMoving(notnull SCR_AIGroupUtilityComponent utility)
	{
		bool lateMoving;
		bool anyOnTime;
		foreach (SKM_BoundLeg leg : m_aLegs)
		{
			if (!CanBound(utility, leg.m_Soldier))
				continue;

			bool late = m_aLate.Contains(leg.m_Soldier);
			if (!late)
				anyOnTime = true;

			if (leg.IsMoving() && !late)
				return true;

			if (leg.IsMoving())
				lateMoving = true;
		}

		return lateMoving && !anyOnTime;
	}

	//------------------------------------------------------------------------------------------------
	//! まだ着いていない兵士の、移る行動を終わらせる。前から遅れている兵士は、時間切れでなければ、そのまま追いつかせる
	//! \return 動けるのに、着いていない兵士を、待っていたか。倒れた兵士のために、ほかの全員を、開けた場所で待たせない
	protected bool EndMoves(notnull SCR_AIGroupUtilityComponent utility, bool timedOut)
	{
		bool any;
		foreach (SKM_BoundLeg leg : m_aLegs)
		{
			if (!leg.IsMoving())
				continue;

			bool able = CanBound(utility, leg.m_Soldier);
			if (able && !timedOut)
				continue;

			leg.m_Move.Fail();
			if (!able)
				continue;

			any = true;
			if (!m_aLate.Contains(leg.m_Soldier))
				m_aLate.Insert(leg.m_Soldier);
		}

		return any;
	}

	//------------------------------------------------------------------------------------------------
	protected void SetPhase(SKM_EBoundPhase phase, float nowMs)
	{
		m_ePhase = phase;
		m_fPhaseMs = nowMs;
	}

	//------------------------------------------------------------------------------------------------
	protected void ClearLegs()
	{
		foreach (SKM_BoundLeg leg : m_aLegs)
		{
			leg.Clear();
		}

		m_aLegs.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! この移動では、目的地が動かされるまで、区切るのをやめる
	protected bool GiveUp(notnull SCR_AIGroupUtilityComponent utility, SCR_AIMoveActivity move, vector destination, string why)
	{
		m_GaveUp = move;
		m_vGaveUpDestination = destination;
		return Stop(utility, move, why);
	}

	//------------------------------------------------------------------------------------------------
	//! 区切った移動をやめて、本体の隊形の移動に戻す
	protected bool Stop(notnull SCR_AIGroupUtilityComponent utility, SCR_AIMoveActivity move, string why)
	{
		bool sameMove = move && move == m_Activity;
		m_Activity = null;
		m_Route = null;
		m_iStuck = 0;
		m_aLate.Clear();
		if (m_iTakeTries > 0)
			ReleaseTaken(utility);

		ClearPlan();
		if (m_ePhase == SKM_EBoundPhase.NONE)
			return false;

		foreach (SKM_BoundLeg leg : m_aLegs)
		{
			if (leg.m_Soldier)
				utility.SKM_GetHidingSpots().Release(leg.m_Soldier);
		}

		ClearLegs();
		SKM_Log.Line(string.Format("BOUND,STOP,why=%1,n=%2,dashes=%3,squad=%4", why, m_iBounds, m_iDashes, utility.m_Owner));
		m_ePhase = SKM_EBoundPhase.NONE;
		m_iBounds = 0;
		m_iDashes = 0;
		// 分隊の道筋は、区切って移動する前の位置から計算したもの。戻ると、来た道を引き返しうる。
		// 乗っている兵士がいれば、組み立て直さない。本体は、移動を組み立てるときに、乗り降りも決め直す
		return sameMove && !HasPassenger(utility) && utility.SKM_GetMovement().CanRestartMove(utility, move);
	}
}
