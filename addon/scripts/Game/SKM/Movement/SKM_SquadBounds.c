//! 区切って移動する分隊の、兵士1人の、今の区切り
class SKM_BoundLeg : Managed
{
	SCR_ChimeraAIAgent m_Soldier;
	ref SKM_MoveToSpotBehavior m_Move;
	ref SKM_HoldSpotBehavior m_Hold;

	//------------------------------------------------------------------------------------------------
	bool IsMoving()
	{
		return m_Soldier && m_Move && !m_Move.HasEnded();
	}

	//------------------------------------------------------------------------------------------------
	void Clear()
	{
		if (m_Move && !m_Move.HasEnded())
			m_Move.Fail();

		if (m_Hold && !m_Hold.HasEnded())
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
//! 取り消されることのため (本体は、今のウェイポイントが変わると、そのウェイポイントの行動を取り消す。1.9.0.37 に読んで確かめた)。
//! 移動の行動がなくなれば、足した行動も終わるので、「停止」の命令で、そのまま止まる
class SKM_SquadBounds
{
	protected static const float UPDATE_INTERVAL_MS = 500;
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
	// 区切り1回で、残りの道のりが、これだけも縮まらないことが続いたら、その移動では、区切るのをやめて、本体に任せる
	protected static const float PROGRESS_MIN_M = 10;
	protected static const int STUCK_MAX = 2;

	protected SKM_EBoundPhase m_ePhase;
	protected float m_fNextUpdateMs;
	protected float m_fPhaseMs;
	protected SCR_AIMoveActivity m_Activity;
	protected SCR_AIMoveActivity m_GaveUp;
	protected ref array<ref SKM_BoundLeg> m_aLegs = {};
	protected ref SKM_BoundRoute m_Route;
	protected vector m_vDestination;
	protected vector m_vCenter;
	protected bool m_bDashing;
	protected int m_iBounds;
	protected int m_iDashes;
	protected float m_fRemainingM;
	protected int m_iStuck;

	// 次の区切りの計画。検索は、分隊ごとに2秒に1回までなので、着いてから探し始めると、開けた場所で待つことになる。移っている間に、先に探す
	protected int m_iCandidate;
	protected int m_iRetries;
	protected float m_fPlanAfterMs;
	protected SKM_EBoundPlan m_ePlan;
	protected vector m_vPlannedCenter;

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
		// 行動が始まるときは、間引かない。前の移動の道筋と区切りを、次の移動に持ち越すため
		if ((nowMs < m_fNextUpdateMs && !starting) || !Replication.IsServer() || !utility.m_Owner)
			return false;

		m_fNextUpdateMs = nowMs + UPDATE_INTERVAL_MS;
		SCR_AIMoveActivity move = SCR_AIMoveActivity.Cast(activity);
		vector destination;
		if (starting || !MayBound(utility, move) || !GetDestination(move, destination))
			return Stop(utility, move, "not allowed");

		bool sameDestination = vector.DistanceXZ(destination, m_vDestination) <= DESTINATION_MOVED_M;
		if (move == m_GaveUp && sameDestination)
			return Stop(utility, move, "gave up");

		array<SCR_ChimeraAIAgent> soldiers = {};
		GetSoldiers(utility, soldiers);
		if (soldiers.IsEmpty())
			return Stop(utility, move, "nobody awake");

		// 前の移動の行動は、消えて null になっていることがある
		if (m_Route && (m_Activity != move || !sameDestination))
			return Stop(utility, move, "order changed");

		vector squadPos = FindMiddle(soldiers);
		if (m_ePhase == SKM_EBoundPhase.MOVE && (!IsAnyMoving(utility) || nowMs - m_fPhaseMs >= MOVE_MAX_MS))
		{
			// 着けなかった兵士も、その場で隠れて、周りを見てから、次へ移す
			if (EndMoves(utility))
				m_bDashing = false;

			SetPhase(SKM_EBoundPhase.WATCH, nowMs);
			if (IsStuck(squadPos))
			{
				m_GaveUp = move;
				return Stop(utility, move, "no progress");
			}
		}

		// 途中の兵士を、呼び戻さない。今の区切りは、終わらせる
		if (m_ePhase != SKM_EBoundPhase.MOVE && vector.DistanceXZ(squadPos, destination) <= FINAL_M)
			return Stop(utility, move, "near destination");

		m_Activity = move;
		if (!FindRoute(utility, soldiers, destination))
			return false;

		bool mayStart = m_ePhase != SKM_EBoundPhase.MOVE;
		if (m_ePhase == SKM_EBoundPhase.WATCH && !m_bDashing && nowMs - m_fPhaseMs < WATCH_MS)
			mayStart = false;

		if (!mayStart && m_ePlan != SKM_EBoundPlan.NONE)
			return false;

		SKM_Threat threat = FindThreat(utility, squadPos, destination);
		if (!threat)
			return false;

		if (m_ePlan == SKM_EBoundPlan.NONE)
		{
			vector from = m_vCenter;
			if (m_ePhase == SKM_EBoundPhase.NONE)
				from = squadPos;

			Plan(utility, soldiers, threat, from, nowMs);
		}

		if (!mayStart || m_ePlan == SKM_EBoundPlan.NONE)
			return false;

		if (m_ePlan == SKM_EBoundPlan.FINISH)
		{
			m_GaveUp = move;
			return Stop(utility, move, "near destination");
		}

		if (m_ePlan == SKM_EBoundPlan.DASH)
			Dash(utility, soldiers, threat, squadPos, nowMs);
		else
			MoveToSpots(utility, soldiers, threat, squadPos, nowMs);

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool MayBound(notnull SCR_AIGroupUtilityComponent utility, SCR_AIMoveActivity move)
	{
		if (!move || move.GetActionState() != EAIActionState.RUNNING || !SKM_Settings.Get().m_bMovement)
			return false;

		if (utility.SKM_GetState().GetStage() != SKM_EAlertStage.CONTACT_NEAR)
			return false;

		// プレイヤーの、強制の命令など。撃たれても足を止めずに進ませるものなので、本体のまま、まっすぐ行かせる
		if (move.EvaluatePriorityLevel() > SCR_AIActionBase.PRIORITY_LEVEL_NORMAL)
			return false;

		// 本体が、車両に乗って行くことを選ぶ移動
		if (!utility.SKM_GetMovement().CanRestartMove(utility, move))
			return false;

		foreach (SCR_AIInfoComponent info : utility.m_aInfoComponents)
		{
			if (info && info.HasUnitState(EUnitState.IN_VEHICLE))
				return false;
		}

		return true;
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
			if (!info)
				continue;

			SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(info.GetOwner());
			if (CanBound(utility, soldier))
				soldiers.Insert(soldier);
		}
	}

	//------------------------------------------------------------------------------------------------
	// 休止している兵士と、意識のない兵士は、行動を選び直さないので、足しても動かず、足した行動も終わらない
	protected bool CanBound(notnull SCR_AIGroupUtilityComponent utility, SCR_ChimeraAIAgent soldier)
	{
		if (!soldier || !soldier.m_UtilityComponent || !soldier.m_InfoComponent || soldier.GetLOD() >= AIAgent.GetMaxLOD())
			return false;

		if (soldier.m_InfoComponent.HasUnitState(EUnitState.UNCONSCIOUS))
			return false;

		IEntity body = soldier.GetControlledEntity();
		return body && !utility.SKM_GetMovement().IsPlayer(body);
	}

	//------------------------------------------------------------------------------------------------
	// 分隊長の位置は使わない。プレイヤーの分隊では、分隊長は、命令を出した場所に残っている
	protected vector FindMiddle(notnull array<SCR_ChimeraAIAgent> soldiers)
	{
		vector sum;
		foreach (SCR_ChimeraAIAgent soldier : soldiers)
		{
			sum = sum + soldier.GetControlledEntity().GetOrigin();
		}

		return sum * (1.0 / soldiers.Count());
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
			m_fRemainingM = float.MAX;
			SKM_Log.Line(string.Format("BOUND,ROUTE,points=%1,squad=%2", route.GetCount(), utility.m_Owner));
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsStuck(vector squadPos)
	{
		if (!m_Route)
			return false;

		vector point, direction;
		float remainingM = m_Route.Advance(squadPos, 0, point, direction);
		if (m_fRemainingM - remainingM < PROGRESS_MIN_M)
			m_iStuck++;
		else
			m_iStuck = 0;

		m_fRemainingM = remainingM;
		return m_iStuck >= STUCK_MAX;
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_Threat FindThreat(notnull SCR_AIGroupUtilityComponent utility, vector squadPos, vector destination)
	{
		SKM_Threat threat = SKM_Threat.FromKnownEnemies(utility);
		if (threat)
			return threat;

		vector dangerPos;
		if (utility.SKM_GetState().GetDangerPos(dangerPos))
			threat = SKM_Threat.FromDirection(squadPos, dangerPos - squadPos);

		if (!threat)
			threat = SKM_Threat.FromDirection(squadPos, destination - squadPos);

		return threat;
	}

	//------------------------------------------------------------------------------------------------
	//! 次に寄る場所を、近いほうから1つずつ探す。1回の呼び出しで、検索は1回まで。どこにもなければ、開けた場所を渡る計画にする
	protected void Plan(notnull SCR_AIGroupUtilityComponent utility, notnull array<SCR_ChimeraAIAgent> soldiers, notnull SKM_Threat threat, vector from, float nowMs)
	{
		if (nowMs < m_fPlanAfterMs)
			return;

		// 横にずらした所を、遠い所より先に見るのは、開けた区間が短くなる道筋を選ぶため
		array<float> aheads = {35, 35, 35, 60, 60, 60};
		array<float> sides = {0, 1, -1, 0, 1, -1};
		vector center, direction;
		if (m_Route.Advance(from, aheads[0], center, direction) < aheads[0])
		{
			m_ePlan = SKM_EBoundPlan.FINISH;
			return;
		}

		while (m_iCandidate < aheads.Count() && m_Route.Advance(from, aheads[m_iCandidate], center, direction) < aheads[m_iCandidate])
		{
			m_iCandidate++;
		}

		if (m_iCandidate >= aheads.Count())
		{
			m_Route.Advance(from, DASH_M, m_vPlannedCenter, direction);
			m_ePlan = SKM_EBoundPlan.DASH;
			return;
		}

		if (sides[m_iCandidate] != 0)
		{
			center = center + Vector(-direction[2], 0, direction[0]) * sides[m_iCandidate] * LATERAL_M;
			center[1] = GetGame().GetWorld().GetSurfaceY(center[0], center[2]);
		}

		bool incomplete;
		int found = utility.SKM_GetHidingSpots().Count(soldiers[0], SKM_EHidePurpose.HIDE, threat, center, incomplete);
		if (found < 0)
			return;

		if (IsEnough(found, soldiers))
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
	// 半分が隠れられれば、残りは、そのそばに伏せる
	protected bool IsEnough(int spots, notnull array<SCR_ChimeraAIAgent> soldiers)
	{
		return spots * 2 >= soldiers.Count();
	}

	//------------------------------------------------------------------------------------------------
	protected void ClearPlan()
	{
		m_iCandidate = 0;
		m_iRetries = 0;
		m_fPlanAfterMs = 0;
		m_ePlan = SKM_EBoundPlan.NONE;
	}

	//------------------------------------------------------------------------------------------------
	protected void MoveToSpots(notnull SCR_AIGroupUtilityComponent utility, notnull array<SCR_ChimeraAIAgent> soldiers, notnull SKM_Threat threat, vector squadPos, float nowMs)
	{
		// 計画してから時間がたつと、検索の結果は捨てられている。割り当てる前に、揃える
		bool incomplete;
		int found = utility.SKM_GetHidingSpots().Count(soldiers[0], SKM_EHidePurpose.HIDE, threat, m_vPlannedCenter, incomplete);
		if (found < 0)
			return;

		if (!IsEnough(found, soldiers))
		{
			ClearPlan();
			return;
		}

		StartBound(false, nowMs);
		bool exposed = IsExposed(soldiers[0], squadPos, m_vCenter, threat);
		vector sharedPos = m_vCenter;
		int without;
		foreach (SCR_ChimeraAIAgent soldier : soldiers)
		{
			SKM_HidingSpot spot = utility.SKM_GetHidingSpots().Take(soldier, SKM_EHidePurpose.HIDE, threat, m_vCenter);
			if (spot)
			{
				sharedPos = spot.m_vPos;
				AddLeg(soldier, spot.m_vPos, exposed, HoldStance(spot), threat);
				continue;
			}

			without++;
			vector away = sharedPos - threat.GetPos();
			away[1] = 0;
			vector pos = sharedPos + away.Normalized() * (without * 2.0);
			AddLeg(soldier, StandablePos(soldier, threat, pos, without * 2.0), exposed, ECharacterStance.PRONE, threat);
		}

		SKM_Log.Line(string.Format("BOUND,MOVE,n=%1,soldiers=%2,withoutSpot=%3,center=%4,squad=%5", m_iBounds, soldiers.Count(), without, m_vCenter, utility.m_Owner));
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
	//! 道筋から横にずらした所に立てれば、そこ。水の中や、橋の外などで、立てなければ、行き先のそばの、道筋の上。
	//! 道筋は、本体が歩ける所だけを通したもの
	//! \param backM 道筋の上に寄せるときに、行き先より手前にずらす長さ。何人も寄せるときに、重ならないようにする
	protected vector StandablePos(notnull SCR_ChimeraAIAgent soldier, notnull SKM_Threat threat, vector pos, float backM)
	{
		vector point, direction;
		vector onRoute = m_Route.PointBeforeEnd(m_Route.Advance(m_vCenter, 0, point, direction) + backM);
		pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
		if (Math.AbsFloat(pos[1] - onRoute[1]) > LEVEL_MAX_M)
			return onRoute;

		AIPathfindingComponent pathfinding = AIPathfindingComponent.Cast(soldier.GetControlledEntity().FindComponent(AIPathfindingComponent));
		if (!pathfinding)
			return onRoute;

		// 歩ける場所のデータが読み込まれていなければ、立てるかは分からない
		NavmeshWorldComponent navmesh = pathfinding.GetNavmeshComponent();
		if (navmesh && !navmesh.IsTileLoaded(pos))
			return pos;

		SKM_HidingSpotSearch search = new SKM_HidingSpotSearch(SKM_EHidePurpose.HIDE, threat, pos, pathfinding);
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
	protected ECharacterStance HoldStance(notnull SKM_HidingSpot spot)
	{
		if (spot.m_eHideStance == ECharacterStance.STAND)
			return ECharacterStance.CROUCH;

		return spot.m_eHideStance;
	}

	//------------------------------------------------------------------------------------------------
	// 線を何本も引くので、兵士ごとには調べず、分隊の全員を、同じ速さで動かす
	protected bool IsExposed(notnull SCR_ChimeraAIAgent soldier, vector from, vector target, notnull SKM_Threat threat)
	{
		AIPathfindingComponent pathfinding = AIPathfindingComponent.Cast(soldier.GetControlledEntity().FindComponent(AIPathfindingComponent));
		if (!pathfinding)
			return true;

		SKM_HidingSpotSearch search = new SKM_HidingSpotSearch(SKM_EHidePurpose.HIDE, threat, target, pathfinding);
		return search.ExposedShare(from, target) > EXPOSED_SHARE;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsAnyMoving(notnull SCR_AIGroupUtilityComponent utility)
	{
		foreach (SKM_BoundLeg leg : m_aLegs)
		{
			if (leg.IsMoving() && CanBound(utility, leg.m_Soldier))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! まだ着いていない兵士の、移る行動を終わらせる
	//! \return 動けるのに、着いていない兵士がいたか。倒れた兵士のために、ほかの全員を、開けた場所で待たせない
	protected bool EndMoves(notnull SCR_AIGroupUtilityComponent utility)
	{
		bool any;
		foreach (SKM_BoundLeg leg : m_aLegs)
		{
			if (!leg.IsMoving())
				continue;

			leg.m_Move.Fail();
			if (CanBound(utility, leg.m_Soldier))
				any = true;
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
	//! 区切った移動をやめて、本体の隊形の移動に戻す
	protected bool Stop(notnull SCR_AIGroupUtilityComponent utility, SCR_AIMoveActivity move, string why)
	{
		bool sameMove = move && move == m_Activity;
		m_Activity = null;
		m_Route = null;
		m_iStuck = 0;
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
		// 分隊の道筋は、区切って移動する前の位置から計算したもの。戻ると、来た道を引き返しうる
		return sameMove && utility.SKM_GetMovement().CanRestartMove(utility, move);
	}
}
