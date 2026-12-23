//! 歩いている平時の分隊の1人の意識を失わせてから、段階を警戒に上げる。意識のない兵士に、武器を構えさせないことを見る。
//! 意識のない兵士には、最後に選んだ行動 (隊形の移動) が残っているので、行動だけを見ると、構えさせてしまう
class SKMT_RoadWoundedCase : SKMT_Case
{
	static const int SPAWN_WAIT_MS = 6000;
	static const int MOVE_WAIT_MS = 8000;
	static const int FALL_WAIT_MS = 1500;
	static const int WARY_WAIT_MS = 6000;
	static const float TARGET_DISTANCE_M = 200;

	protected SCR_ChimeraAIAgent m_Wounded;
	protected bool m_bTouched;
	protected bool m_bOtherRaised;

	//------------------------------------------------------------------------------------------------
	override void OnWeaponSetByMod(notnull SCR_ChimeraAIAgent soldier, bool raised)
	{
		if (soldier == m_Wounded)
			m_bTouched = true;
		else if (raised)
			m_bOtherRaised = true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		m_Group = SCR_AIGroup.Cast(SpawnAt(GROUP_US, GetSite()));
		if (!m_Group)
		{
			Fail("no group");
			return;
		}

		m_Queue.CallLater(Go, SPAWN_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void Go()
	{
		KeepAwake(m_Group);
		vector target;
		AIWaypoint waypoint;
		if (FindLandPoint(m_Group.GetOrigin(), TARGET_DISTANCE_M, target))
			waypoint = AIWaypoint.Cast(SpawnAt(WP_MOVE, target));

		if (!waypoint)
		{
			Fail("no waypoint");
			return;
		}

		m_Group.AddWaypoint(waypoint);
		m_Queue.CallLater(KnockOut, MOVE_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void KnockOut()
	{
		m_Wounded = LastSoldier(m_Group);
		ChimeraCharacter body;
		if (m_Wounded)
			body = ChimeraCharacter.Cast(m_Wounded.GetControlledEntity());

		if (!body)
		{
			Fail("no soldier to knock out");
			return;
		}

		body.GetCharacterController().SetUnconscious(true);
		m_Queue.CallLater(MakeWary, FALL_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void MakeWary()
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility || !IsWoundedUnconscious())
		{
			Fail("squad gone or the soldier is not unconscious");
			return;
		}

		utility.SKM_Stimulate(SKM_EAlertStage.WARY, SKM_EAlertReason.GUNSHOT_FAR);
		m_Queue.CallLater(Judge, WARY_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void Judge()
	{
		if (!IsWoundedUnconscious())
		{
			Fail("the soldier woke up");
			return;
		}

		AIActionBase action = m_Wounded.m_UtilityComponent.GetCurrentAction();
		bool enabled = SKM_Settings.Get().m_bMovement;
		SKMT_Log.Line(string.Format("ROADWOUNDED,touched=%1,marked=%2,otherRaised=%3,action=%4", m_bTouched, m_Wounded.m_SKM_bRaisedWeapon, m_bOtherRaised, action));
		if (m_bTouched || m_Wounded.m_SKM_bRaisedWeapon)
		{
			Fail("the mod raised the weapon of an unconscious soldier");
			return;
		}

		// 隊形の移動の行動が残っていない回と、ほかの兵士が手当てに回って歩かなかった回は、見たかった経路を通っていない
		if (enabled && (!m_bOtherRaised || !action || !action.IsInherited(SCR_AIMoveInFormationBehavior)))
			SKMT_Log.Line("UNTESTED,ROAD_WOUNDED,nothing would have raised the weapon");

		Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsWoundedUnconscious()
	{
		return m_Wounded && m_Wounded.m_InfoComponent && m_Wounded.m_UtilityComponent && m_Wounded.m_InfoComponent.HasUnitState(EUnitState.UNCONSCIOUS);
	}
}
