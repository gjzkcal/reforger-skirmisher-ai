//! 車両で移動している分隊の段階を上げ、移動を組み立て直さず、だれも降りないことを見る。その後、移動の途中で全員を降ろしてから平時に戻し、
//! 組み立て直さず、車両に乗り直さないことを見る。本体は、移動を組み立てるときに、車両の乗り降りも決め直すため。
//! 乗るまでの流れは、車両のケースと同じ。車両に付いて行く分隊のために、プレイヤーが乗っている車両かの判定も、乗っている間に見る
class SKMT_RoadVehicleCase : SKMT_VehicleCase
{
	static const float DRIVE_DISTANCE_M = 500;
	static const int DRIVE_WAIT_MS = 5000;
	static const int UPDATE_WAIT_MS = 5000;
	static const int REBOARD_WAIT_MS = 15000;

	protected IEntity m_Player;
	protected int m_iRestarts;

	//------------------------------------------------------------------------------------------------
	override bool ActsAsPlayer(notnull IEntity entity)
	{
		return entity == m_Player;
	}

	//------------------------------------------------------------------------------------------------
	override void OnMoveRestartedByMod(notnull SCR_AIGroup group)
	{
		if (group == m_Group)
			m_iRestarts++;
	}

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		CaseVehicle(VEHICLE_UNARMED);
	}

	//------------------------------------------------------------------------------------------------
	override protected void StartContact()
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		vector target;
		AIWaypoint waypoint;
		if (utility && m_Vehicle && FindLandPoint(m_Vehicle.GetOrigin(), DRIVE_DISTANCE_M, target))
			waypoint = AIWaypoint.Cast(SpawnAt(WP_MOVE, target));

		if (!waypoint || CountInVehicle() < m_Group.GetAgentsCount())
		{
			Fail("no waypoint or not everyone boarded");
			return;
		}

		if (!SeesPlayerInVehicle(utility))
		{
			Fail("wrong answer about a player in the vehicle");
			return;
		}

		m_Group.AddWaypoint(waypoint);
		m_Queue.CallLater(Alert, DRIVE_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected bool SeesPlayerInVehicle(notnull SCR_AIGroupUtilityComponent utility)
	{
		bool before = utility.SKM_GetMovement().SKMT_HasPlayer(m_Vehicle);
		m_Player = LastSoldier(m_Group).GetControlledEntity();
		bool after = utility.SKM_GetMovement().SKMT_HasPlayer(m_Vehicle);
		m_Player = null;
		return !before && after;
	}

	//------------------------------------------------------------------------------------------------
	protected void Alert()
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility)
		{
			Fail("squad gone");
			return;
		}

		utility.SKM_Stimulate(SKM_EAlertStage.CONTACT_NEAR, SKM_EAlertReason.GUNSHOT_NEAR);
		m_Queue.CallLater(Dismount, UPDATE_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void Dismount()
	{
		if (!Check("DRIVING", SKM_Settings.Get().m_bMovement, m_Group.GetAgentsCount()))
			return;

		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			ChimeraCharacter body = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (body)
				body.GetCompartmentAccessComponent().GetOutVehicle(EGetOutType.TELEPORT, -1, ECloseDoorAfterActions.INVALID, false);
		}

		m_Queue.CallLater(CalmDown, UPDATE_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void CalmDown()
	{
		if (!Check("ONFOOT", SKM_Settings.Get().m_bMovement, 0))
			return;

		SaveHoldTimes();
		SKM_AlertTuning.s_iContactNearHoldMs = 0;
		SKM_AlertTuning.s_iWaryHoldMs = 0;
		m_Queue.CallLater(JudgeCalm, REBOARD_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void JudgeCalm()
	{
		if (Check("CALM", false, 0))
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	//! 期待と違えば、ケースを失敗で終えて false を返す
	protected bool Check(string step, bool expectAvoid, int expectInVehicle)
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility || !m_Vehicle)
		{
			Fail("squad or vehicle gone");
			return false;
		}

		AIActionBase activity = utility.GetCurrentAction();
		int inVehicle = CountInVehicle();
		bool avoids = utility.SKM_GetMovement().AvoidsRoads();
		SKMT_Log.Line(string.Format("ROADVEHICLE,step=%1,stage=%2,avoids=%3,inVehicle=%4,restarts=%5,vehicles=%6,action=%7,pos=%8", step, utility.SKM_GetState().GetStage(), avoids, inVehicle, m_iRestarts, utility.m_VehicleMgr.GetVehiclesCount(), activity, m_Vehicle.GetOrigin()));
		if (!activity || !activity.IsInherited(SCR_AIMoveActivity))
			Fail("not moving: " + step);
		else if (avoids != expectAvoid)
			Fail("unexpected route choice: " + step);
		else if (m_iRestarts > 0)
			Fail("the mod restarted the move: " + step);
		else if (inVehicle != expectInVehicle)
			Fail("unexpected number of soldiers in the vehicle: " + step);
		else
			return true;

		return false;
	}
}
