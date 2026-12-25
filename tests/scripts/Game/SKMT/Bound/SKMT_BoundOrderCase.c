//! 区切った移動の途中で、行き先や、分隊の状態を変える。
//! BOUND_MOVED: ウェイポイントを、出発点へ動かす。BOUND_STUCK: 進めないことにして、諦めさせ、その後で、ウェイポイントを動かす。
//! BOUND_SEAT: 1人を銃座に座らせる。BOUND_FLANK: 敵が、道の横のほうにいて、道筋から横にずれた所へ寄る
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

	protected IEntity m_Tripod;
	protected bool m_bRestarted;
	protected int m_iSeatedSamples;
	protected int m_iWaypointMovedS = -1;
	protected int m_iTurned;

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
		if (m_sName == "BOUND_MOVED")
			GetUtility(m_Group).SKM_GetHidingSpots().m_iSKMT_RefuseTakes = REFUSED_TAKES;

		if (m_sName == "BOUND_STUCK")
			GetUtility(m_Group).SKM_GetHidingSpots().m_iSKMT_RefuseTakes = REFUSED_TAKES_MAX;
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
