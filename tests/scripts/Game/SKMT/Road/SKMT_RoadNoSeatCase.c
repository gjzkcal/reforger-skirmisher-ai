//! 分隊の車両として登録されているが、運転席がふさがっていて乗れない車両を持つ分隊を、歩かせてから警戒に上げる。
//! 移動を組み立て直して、道筋を変えることを見る。守る行動で使った銃座のように、乗って移動できない車両は、登録に残り続けるため
class SKMT_RoadNoSeatCase : SKMT_Case
{
	static const int SPAWN_WAIT_MS = 6000;
	static const int MOVE_WAIT_MS = 8000;
	static const int UPDATE_WAIT_MS = 5000;
	static const float TARGET_DISTANCE_M = 200;

	protected IEntity m_Vehicle;
	protected IEntity m_Driver;
	protected int m_iRestarts;

	//------------------------------------------------------------------------------------------------
	override void OnMoveRestartedByMod(notnull SCR_AIGroup group)
	{
		if (group == m_Group)
			m_iRestarts++;
	}

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		vector site = GetSite();
		m_Vehicle = SpawnAt(SKMT_VehicleCase.VEHICLE_UNARMED, site);
		m_Group = SCR_AIGroup.Cast(SpawnAt(GROUP_US, site + Vector(8, 0, 0)));
		m_ThirdGroup = SCR_AIGroup.Cast(SpawnAt(GROUP_US, site - Vector(8, 0, 0)));
		if (!m_Vehicle || !m_Group || !m_ThirdGroup)
		{
			Fail("no vehicle or group");
			return;
		}

		m_Queue.CallLater(Go, SPAWN_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void Go()
	{
		KeepAwake(m_Group);
		KeepAwake(m_ThirdGroup);
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		SCR_AIVehicleUsageComponent usage = SCR_AIVehicleUsageComponent.FindOnNearestParent(m_Vehicle, m_Vehicle);
		m_Driver = m_ThirdGroup.GetLeaderEntity();
		vector target;
		AIWaypoint waypoint;
		if (FindLandPoint(m_Group.GetOrigin(), TARGET_DISTANCE_M, target))
			waypoint = AIWaypoint.Cast(SpawnAt(WP_MOVE, target));

		if (!utility || !usage || !waypoint || !SeatDriver(m_Vehicle, m_Driver))
		{
			Fail("no waypoint or nobody in the driver seat");
			return;
		}

		utility.AddUsableVehicle(usage);
		m_Group.AddWaypoint(waypoint);
		m_Queue.CallLater(MakeWary, MOVE_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void MakeWary()
	{
		if (!Check("CALM", false, 0))
			return;

		GetUtility(m_Group).SKM_Stimulate(SKM_EAlertStage.WARY, SKM_EAlertReason.GUNSHOT_FAR);
		m_Queue.CallLater(Judge, UPDATE_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void Judge()
	{
		bool enabled = SKM_Settings.Get().m_bMovement;
		int expectRestarts = 0;
		if (enabled)
			expectRestarts = 1;

		if (Check("WARY", enabled, expectRestarts))
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	//! 期待と違えば、ケースを失敗で終えて false を返す
	protected bool Check(string step, bool expectAvoid, int expectRestarts)
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility || !m_Vehicle || !m_Driver)
		{
			Fail("squad or vehicle gone");
			return false;
		}

		AIActionBase activity = utility.GetCurrentAction();
		int vehicles = utility.m_VehicleMgr.GetVehiclesCount();
		bool driverIn = CompartmentAccessComponent.GetVehicleIn(m_Driver) == m_Vehicle;
		bool avoids = utility.SKM_GetMovement().AvoidsRoads();
		SKMT_Log.Line(string.Format("ROADNOSEAT,step=%1,stage=%2,avoids=%3,restarts=%4,vehicles=%5,driverIn=%6,action=%7", step, utility.SKM_GetState().GetStage(), avoids, m_iRestarts, vehicles, driverIn, activity));
		// 登録が消えたか、運転席が空いた回は、見たかった場面になっていない
		if (vehicles != 1 || !driverIn)
			Fail("the vehicle is not registered or its driver seat is free: " + step);
		else if (!activity || !activity.IsInherited(SCR_AIMoveActivity))
			Fail("not moving: " + step);
		else if (avoids != expectAvoid)
			Fail("unexpected route choice: " + step);
		else if (m_iRestarts != expectRestarts)
			Fail("unexpected number of restarted moves: " + step);
		else
			return true;

		return false;
	}
}
