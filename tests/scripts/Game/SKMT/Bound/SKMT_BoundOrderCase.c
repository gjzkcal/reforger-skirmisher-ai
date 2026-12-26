//! 区切った移動の途中で、行き先や、分隊の状態を変える。
//! BOUND_MOVED: ウェイポイントを、出発点へ動かす。BOUND_STUCK: 進めないことにして、諦めさせ、その後で、ウェイポイントを動かす。
//! BOUND_SEAT: 1人を銃座に座らせる。BOUND_FLANK: 敵が、道の横のほうにいて、道筋から横にずれた所へ寄る。
//! BOUND_SLOW_SEARCH: 動き出すときに、場所を探し直すことになり、検索が順番を長く待っても、その所をやめずに待ち、終わったら、すぐ動き出す
class SKMT_BoundOrderCase : SKMT_BoundCase
{
	protected static const ResourceName TRIPOD = "{73530808E4B455BA}Prefabs/Weapons/Tripods/Tripod_M3_M2HB.et";
	protected static const float FLANK_M = 120;
	protected static const int TURN_MAX_S = 40;
	protected static const float TURN_MIN_M = 70;
	// 諦めた後に、再開しないことを見る時間
	protected static const int QUIET_S = 12;
	protected static const float SAME_DESTINATION_M = 10;
	// すぐにまた諦めても、1回は、移っているように見える
	protected static const int TURNED_SAMPLES = 3;
	// 4人の、1回半の割り当て
	protected static const int REFUSED_TAKES = 6;
	// 4人の、上限の5回分。その候補をやめて、次の候補へ進む
	protected static const int REFUSED_TAKES_MAX = 20;
	// 呼び直す上限 (0.5秒おきに5回) より、長くする
	protected static const int SLOW_SEARCH_S = 4;
	protected static const int SOON_S = 3;
	protected static const int RETAKE_MAX_S = 60;

	protected IEntity m_Tripod;
	protected bool m_bRestarted;
	protected int m_iSeatedSamples;
	protected int m_iWaypointMovedS = -1;
	protected int m_iTurned;
	protected int m_iPausedS = -1;
	protected int m_iResumedS = -1;
	protected int m_iBoundsBefore;
	protected vector m_vRetakeCenter;

	//------------------------------------------------------------------------------------------------
	override protected bool PickRoute()
	{
		if (!super.PickRoute())
			return false;

		// 諦めた後も、まだ区切れるだけの距離を残す
		if (m_sName == "BOUND_STUCK")
			return ExtendRoute();

		if (m_sName != "BOUND_FLANK")
			return true;

		vector way = vector.Direction(m_vFrom, m_vTo);
		way[1] = 0;
		way.Normalize();
		m_vDanger = OnGround((m_vFrom + m_vTo) * 0.5 + Vector(-way[2], 0, way[0]) * FLANK_M);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void Go()
	{
		super.Go();
		if (!GetUtility(m_Group))
			return;

		GetUtility(m_Group).SKM_GetBounds().m_bSKMT_NoProgress = m_sName == "BOUND_STUCK";
		GetUtility(m_Group).SKM_GetBounds().m_bSKMT_SkipFirst = m_sName == "BOUND_FLANK";
		GetUtility(m_Group).SKM_GetBounds().m_bSKMT_TakeAgain = m_sName == "BOUND_SLOW_SEARCH";
		if (m_sName == "BOUND_MOVED")
			GetUtility(m_Group).SKM_GetHidingSpots().m_iSKMT_RefuseTakes = REFUSED_TAKES;

		if (m_sName == "BOUND_STUCK")
			GetUtility(m_Group).SKM_GetHidingSpots().m_iSKMT_RefuseTakes = REFUSED_TAKES_MAX;
	}

	//------------------------------------------------------------------------------------------------
	override void OnTakingAgain(notnull SCR_AIGroup group)
	{
		if (group != m_Group || m_sName != "BOUND_SLOW_SEARCH")
			return;

		SKM_SquadBounds bounds = GetUtility(m_Group).SKM_GetBounds();
		m_iPausedS = m_iWatchedS;
		m_iBoundsBefore = bounds.SKMT_GetBounds();
		m_vRetakeCenter = bounds.SKMT_GetRetakeCenter();
		bounds.m_iSKMT_SlowUpdates = 0;
		GetUtility(m_Group).SKM_GetHidingSpots().SKMT_DropResults();
		PauseSearch();
	}

	//------------------------------------------------------------------------------------------------
	protected bool CheckSlowSearch(notnull SCR_AIGroupUtilityComponent utility)
	{
		SKM_SquadBounds bounds = utility.SKM_GetBounds();
		if (m_iPausedS < 0)
		{
			if (m_iWatchedS > RETAKE_MAX_S)
				return EndEvent("never took spots for a bound");

			return true;
		}

		if (m_iResumedS < 0)
		{
			if (m_iWatchedS - m_iPausedS < SLOW_SEARCH_S)
				return true;

			vector center = bounds.SKMT_GetRetakeCenter();
			SKMT_Log.Line(string.Format("BOUNDSLOW,t=%1,center=%2>%3,searching=%4,slowUpdates=%5", m_iWatchedS, m_vRetakeCenter, center, utility.SKM_GetHidingSpots().IsSearching(), bounds.m_iSKMT_SlowUpdates));
			if (!utility.SKM_GetHidingSpots().IsSearching())
				return EndEvent("the search did not wait for its turn");

			if (m_vRetakeCenter == vector.Zero || center != m_vRetakeCenter)
				return EndEvent("gave up the place while the search waited for its turn");

			if (bounds.m_iSKMT_SlowUpdates > 0)
				return EndEvent("did not come back early while searching");

			m_iResumedS = m_iWatchedS;
			ResumeSearch();
			return true;
		}

		if (bounds.SKMT_GetBounds() == m_iBoundsBefore)
		{
			if (m_iWatchedS - m_iResumedS > SOON_S)
				return EndEvent("did not move right after the search ended");

			return true;
		}

		if (vector.DistanceXZ(bounds.SKMT_GetCenter(), m_vRetakeCenter) > 1)
			return EndEvent("moved to another place");

		return EndEvent("");
	}

	//------------------------------------------------------------------------------------------------
	override void OnMoveRestartedByMod(notnull SCR_AIGroup group)
	{
		if (group == m_Group && m_Tripod)
			m_bRestarted = true;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool StartEvent(notnull SCR_AIGroupUtilityComponent utility)
	{
		if (m_sName == "BOUND_SEAT")
			return SeatSoldier();

		if (m_sName != "BOUND_MOVED")
			return true;

		// 動かした先が近いと、区切らずに、本体の移動のまま着く
		if (vector.DistanceXZ(m_Group.GetCenterOfMass(), m_vFrom) < TURN_MIN_M)
			return false;

		MoveWaypoint();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void MoveWaypoint()
	{
		m_Waypoint.SetOrigin(m_vFrom);
		m_iWaypointMovedS = m_iWatchedS;
		SKMT_Log.Line(string.Format("BOUNDMOVED,%1,t=%2", m_sName, m_iWatchedS));
	}

	//------------------------------------------------------------------------------------------------
	protected bool SeatSoldier()
	{
		SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(FindFollower());
		if (!soldier)
			return false;

		ChimeraCharacter body = ChimeraCharacter.Cast(soldier.GetControlledEntity());
		m_Tripod = SpawnAt(TRIPOD, OnGround(body.GetOrigin() + "2 0 0"));
		if (!m_Tripod)
		{
			Fail("no tripod");
			return false;
		}

		BaseCompartmentManagerComponent seats = BaseCompartmentManagerComponent.Cast(m_Tripod.FindComponent(BaseCompartmentManagerComponent));
		array<BaseCompartmentSlot> slots = {};
		if (seats)
			seats.GetCompartments(slots);

		foreach (BaseCompartmentSlot slot : slots)
		{
			if (TurretCompartmentSlot.Cast(slot) && body.GetCompartmentAccessComponent().GetInVehicle(m_Tripod, slot, true, -1, ECloseDoorAfterActions.INVALID, false))
				return true;
		}

		Fail("could not sit at the tripod");
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool CheckEvent(notnull SCR_AIGroupUtilityComponent utility, int waypointCount)
	{
		if (m_sName == "BOUND_STUCK")
			return CheckStuck(utility);

		if (m_sName == "BOUND_SLOW_SEARCH")
			return CheckSlowSearch(utility);

		if (m_iEventS < 0 || m_sName == "BOUND_FLANK")
			return super.CheckEvent(utility, waypointCount);

		if (m_sName == "BOUND_MOVED")
			return CheckTurned(utility);

		return CheckSeat(utility);
	}

	//------------------------------------------------------------------------------------------------
	//! 動かした先のほうへ、また区切って移り始めたか
	protected bool CheckTurned(notnull SCR_AIGroupUtilityComponent utility)
	{
		SKM_SquadBounds bounds = utility.SKM_GetBounds();
		vector squadPos = m_Group.GetCenterOfMass();
		vector goal = bounds.SKMT_GetDestination();
		if (bounds.GetPhase() == SKM_EBoundPhase.MOVE && vector.DistanceXZ(goal, m_vFrom) <= SAME_DESTINATION_M)
		{
			float centerM = vector.DistanceXZ(bounds.SKMT_GetCenter(), m_vFrom);
			float squadM = vector.DistanceXZ(squadPos, m_vFrom);
			SKMT_Log.Line(string.Format("BOUNDTURNED,%1,t=%2,centerM=%3,squadM=%4", m_sName, m_iWatchedS, centerM, squadM));
			if (centerM >= squadM)
				return EndEvent("moved away from the new destination");

			m_iTurned++;
			if (m_iTurned < TURNED_SAMPLES)
				return true;

			if (bounds.m_bSKMT_StartedShort || utility.SKM_GetHidingSpots().m_iSKMT_RefuseTakes > 0)
				return EndEvent("moved before enough spots were given");

			return EndEvent("");
		}

		m_iTurned = 0;

		if (m_iWatchedS - m_iWaypointMovedS > TURN_MAX_S)
			return EndEvent("no bounds to the new destination");

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 区切り2回で諦め、そのままでは再開せず、ウェイポイントを動かすと、再開するか
	protected bool CheckStuck(notnull SCR_AIGroupUtilityComponent utility)
	{
		SKM_SquadBounds bounds = utility.SKM_GetBounds();
		if (m_iWaypointMovedS >= 0)
			return CheckTurned(utility);

		if (m_iEventS < 0)
		{
			if (bounds.m_sSKMT_GaveUp.IsEmpty())
				return true;

			m_iEventS = m_iWatchedS;
			if (bounds.m_sSKMT_GaveUp != "no progress" || bounds.m_iSKMT_GaveUpBounds != 2)
				return EndEvent(string.Format("gave up because of %1 after %2 bounds", bounds.m_sSKMT_GaveUp, bounds.m_iSKMT_GaveUpBounds));

			return true;
		}

		if (bounds.GetPhase() != SKM_EBoundPhase.NONE)
			return EndEvent("started again without a new destination");

		if (m_iWatchedS - m_iEventS >= QUIET_S)
			MoveWaypoint();

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 座っている兵士がいる間、区切らず、移動を組み立て直しもしないか
	protected bool CheckSeat(notnull SCR_AIGroupUtilityComponent utility)
	{
		int sinceS = m_iWatchedS - m_iEventS;
		bool seated;
		foreach (SCR_AIInfoComponent info : utility.m_aInfoComponents)
		{
			if (info && info.HasUnitState(EUnitState.IN_VEHICLE))
				seated = true;
		}

		if (sinceS < REACT_S)
			return true;

		SKMT_Log.Line(string.Format("BOUNDSEAT,t=%1,seated=%2,phase=%3,restarted=%4", m_iWatchedS, seated, utility.SKM_GetBounds().GetPhase(), m_bRestarted));
		if (seated)
			m_iSeatedSamples++;

		if (m_bRestarted)
			return EndEvent("the move was restarted while a soldier was seated");

		if (seated && (utility.SKM_GetBounds().GetPhase() != SKM_EBoundPhase.NONE || CountBoundActions() > 0))
			return EndEvent("bounds while a soldier was seated");

		if (sinceS < REACT_S + QUIET_S)
			return true;

		if (m_iSeatedSamples == 0)
			return EndEvent("nobody stayed seated");

		return EndEvent("");
	}

	//------------------------------------------------------------------------------------------------
	override protected void EndWalk(bool completed, float leftM, bool nextKept)
	{
		if (m_sName != "BOUND_FLANK")
		{
			Fail("the walk ended before the event was checked");
			return;
		}

		int sideBounds;
		if (GetUtility(m_Group))
			sideBounds = GetUtility(m_Group).SKM_GetBounds().m_iSKMT_SideBounds;

		SKMT_Log.Line(string.Format("BOUNDFLANK,sideBounds=%1,holding=%2,facing=%3", sideBounds, m_iHolding, m_iFacing));
		if (sideBounds == 0)
		{
			Fail("never moved to the side of the route");
			return;
		}

		if (m_iHolding == 0 || m_iFacing < m_iHolding * FACING_MIN)
		{
			Fail("did not face the enemy on the flank");
			return;
		}

		super.EndWalk(completed, leftM, nextKept);
	}
}
