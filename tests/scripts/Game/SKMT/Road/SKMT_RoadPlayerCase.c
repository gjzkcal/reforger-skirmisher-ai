//! 交戦の段階の、プレイヤーの分隊に移動を命じ、道路を避けて、武器を構えるのを見る。命令を消した後は、道路を避けるのをやめるが、
//! 武器は下ろさないこと、付いて歩くよう命じると、下ろすことを見る。
//! 専用サーバーにはプレイヤーがいないので、プレイヤーの分隊かどうかと、最後の1人をプレイヤーが操作しているかの答えを、
//! テストの側で差し替える。操作している兵士の構えには、触らないことも見る
class SKMT_RoadPlayerCase : SKMT_Case
{
	static const ResourceName WP_FOLLOW = "{A0509D3C4DD4475E}Prefabs/AI/Waypoints/AIWaypoint_Follow.et";
	static const int SPAWN_WAIT_MS = 6000;
	static const int MOVE_WAIT_MS = 10000;
	static const int STOP_WAIT_MS = 8000;
	static const float TARGET_DISTANCE_M = 200;

	protected SCR_ChimeraAIAgent m_Played;
	protected AIWaypoint m_MoveWaypoint;
	protected int m_iLowered;
	protected bool m_bPlayedTouched;

	//------------------------------------------------------------------------------------------------
	override bool ActsAsPlayer(notnull IEntity entity)
	{
		return m_Played && entity == m_Played.GetControlledEntity();
	}

	//------------------------------------------------------------------------------------------------
	override bool ActsAsPlayerSquad(notnull SCR_AIGroup group)
	{
		return group == m_Group;
	}

	//------------------------------------------------------------------------------------------------
	override void OnWeaponSetByMod(notnull SCR_ChimeraAIAgent soldier, bool raised)
	{
		if (soldier == m_Played)
			m_bPlayedTouched = true;

		if (soldier.GetParentGroup() == m_Group && !raised)
			m_iLowered++;
	}

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		vector site = GetSite();
		vector other;
		m_Group = SCR_AIGroup.Cast(SpawnAt(GROUP_US, site));
		if (FindLandPoint(site, TARGET_DISTANCE_M, other))
			m_ThirdGroup = SCR_AIGroup.Cast(SpawnAt(GROUP_US, other));

		if (!m_Group || !m_ThirdGroup)
		{
			Fail("no group");
			return;
		}

		m_Queue.CallLater(OrderMove, SPAWN_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void OrderMove()
	{
		KeepAwake(m_Group);
		KeepAwake(m_ThirdGroup);
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		IEntity target = m_ThirdGroup.GetLeaderEntity();
		m_Played = LastSoldier(m_Group);
		if (!utility || !target || !m_Played)
		{
			Fail("no utility or soldiers");
			return;
		}

		utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT);
		m_MoveWaypoint = AIWaypoint.Cast(SpawnAt(WP_MOVE, target.GetOrigin()));
		if (!m_MoveWaypoint)
		{
			Fail("no move waypoint");
			return;
		}

		m_Group.AddWaypoint(m_MoveWaypoint);
		m_Queue.CallLater(CancelOrder, MOVE_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void CancelOrder()
	{
		bool enabled = SKM_Settings.Get().m_bMovement;
		int expectMarked = 0;
		if (enabled)
			expectMarked = CountOthers();

		if (!Check("MOVE", SCR_AIMoveActivity, enabled, expectMarked))
			return;

		m_iLowered = 0;
		m_Group.RemoveWaypoint(m_MoveWaypoint);
		m_Queue.CallLater(OrderFollow, STOP_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void OrderFollow()
	{
		int expectMarked = 0;
		if (SKM_Settings.Get().m_bMovement)
			expectMarked = CountOthers();

		if (!Check("STOPPED", SCR_AIIdleActivity, false, expectMarked))
			return;

		if (m_iLowered > 0)
		{
			Fail("the mod lowered a weapon while engaged");
			return;
		}

		SCR_EntityWaypoint follow = SCR_EntityWaypoint.Cast(SpawnAt(WP_FOLLOW, m_ThirdGroup.GetOrigin()));
		if (!follow || !m_ThirdGroup.GetLeaderEntity())
		{
			Fail("no follow waypoint or nobody to follow");
			return;
		}

		follow.SetEntity(m_ThirdGroup.GetLeaderEntity());
		m_Group.AddWaypoint(follow);
		m_Queue.CallLater(JudgeFollowing, STOP_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void JudgeFollowing()
	{
		if (!Check("FOLLOW", SCR_AIFollowActivity, false, 0))
			return;

		if (m_bPlayedTouched)
			Fail("the mod changed the weapon of the soldier a player controls");
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected int CountOthers()
	{
		return m_Group.GetAgentsCount() - 1;
	}

	//------------------------------------------------------------------------------------------------
	//! 期待と違えば、ケースを失敗で終えて false を返す
	protected bool Check(string step, typename expectActivity, bool expectAvoid, int expectMarked)
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility || !m_Played)
		{
			Fail("squad gone");
			return false;
		}

		int marked = 0;
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(agent);
			if (soldier && soldier.m_SKM_bRaisedWeapon)
				marked++;
		}

		AIActionBase activity = utility.GetCurrentAction();
		SKM_EAlertStage stage = utility.SKM_GetState().GetStage();
		bool avoids = utility.SKM_GetMovement().AvoidsRoads();
		SKMT_Log.Line(string.Format("ROADPLAYER,step=%1,stage=%2,avoids=%3,marked=%4,playedMarked=%5,playedTouched=%6,lowered=%7,action=%8", step, stage, avoids, marked, m_Played.m_SKM_bRaisedWeapon, m_bPlayedTouched, m_iLowered, activity));
		if (stage != SKM_EAlertStage.ENGAGED)
			Fail("unexpected stage: " + step);
		else if (!activity || !activity.IsInherited(expectActivity))
			Fail("unexpected activity: " + step);
		else if (avoids != expectAvoid)
			Fail("unexpected route choice: " + step);
		else if (marked != expectMarked || m_Played.m_SKM_bRaisedWeapon)
			Fail("unexpected weapon marks: " + step);
		else
			return true;

		return false;
	}
}
