//! 警戒の分隊に、その場を守るよう命じ、守る行動の間に平時に戻す。この Mod が構えさせた武器を、守る行動の間に下ろすことを見る。
//! 守る行動の Behavior Tree は、構えを決めないので、この Mod が下ろさないと、構えたままになる
class SKMT_RoadDefendCase : SKMT_Case
{
	static const ResourceName WP_DEFEND = "{93291E72AC23930F}Prefabs/AI/Waypoints/AIWaypoint_Defend.et";
	static const int SPAWN_WAIT_MS = 6000;
	static const int DEFEND_WAIT_MS = 15000;
	static const int LOWER_WAIT_MS = 10000;
	static const int WATCH_MS = 200;

	protected ref array<SCR_ChimeraAIAgent> m_aRaised = {};
	protected int m_iLoweredWhileDefending;

	//------------------------------------------------------------------------------------------------
	override void OnWeaponSetByMod(notnull SCR_ChimeraAIAgent soldier, bool raised)
	{
		if (!raised && m_aRaised.Contains(soldier) && IsDefending(soldier))
			m_iLoweredWhileDefending++;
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

		m_Queue.CallLater(OrderDefend, SPAWN_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void OrderDefend()
	{
		KeepAwake(m_Group);
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		AIWaypoint waypoint = AIWaypoint.Cast(SpawnAt(WP_DEFEND, m_Group.GetOrigin()));
		if (!utility || !waypoint)
		{
			Fail("no utility or waypoint");
			return;
		}

		utility.SKM_Stimulate(SKM_EAlertStage.WARY, SKM_EAlertReason.GUNSHOT_FAR);
		m_Group.AddWaypoint(waypoint);
		m_Queue.CallLater(CalmDown, DEFEND_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void CalmDown()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(agent);
			if (!soldier || !IsDefending(soldier))
				continue;

			// 移動の間に、この Mod が構えさせた状態の代わり。無効の回は、この Mod の印が付くことがない
			soldier.m_SKM_bRaisedWeapon = SKM_Settings.Get().m_bMovement;
			m_aRaised.Insert(soldier);
		}

		if (m_aRaised.IsEmpty())
		{
			Fail("nobody is defending");
			return;
		}

		KeepRaised();
		m_Queue.CallLater(KeepRaised, WATCH_MS, true);
		SaveHoldTimes();
		SKM_AlertTuning.s_iWaryHoldMs = 0;
		m_Queue.CallLater(Judge, LOWER_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	// 本体が先に下ろすと、この Mod が下ろすのを見られない。この Mod が下ろすまでは、構えさせておく
	protected void KeepRaised()
	{
		if (m_iLoweredWhileDefending > 0)
			return;

		foreach (SCR_ChimeraAIAgent soldier : m_aRaised)
		{
			ChimeraCharacter body;
			if (soldier && soldier.m_SKM_bRaisedWeapon)
				body = ChimeraCharacter.Cast(soldier.GetControlledEntity());

			if (body && !body.GetCharacterController().IsWeaponRaised())
				body.GetCharacterController().SetWeaponRaised(true);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Judge()
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility)
		{
			Fail("squad gone");
			return;
		}

		int marked = 0;
		int defending = 0;
		foreach (SCR_ChimeraAIAgent soldier : m_aRaised)
		{
			if (soldier && soldier.m_SKM_bRaisedWeapon)
				marked++;

			if (soldier && IsDefending(soldier))
				defending++;
		}

		SKM_EAlertStage stage = utility.SKM_GetState().GetStage();
		SKMT_Log.Line(string.Format("ROADDEFEND,stage=%1,soldiers=%2,defending=%3,loweredWhileDefending=%4,stillMarked=%5", stage, m_aRaised.Count(), defending, m_iLoweredWhileDefending, marked));
		if (stage != SKM_EAlertStage.CALM)
			Fail("unexpected stage");
		else if (SKM_Settings.Get().m_bMovement != (m_iLoweredWhileDefending > 0) || marked > 0)
			Fail("the weapon raised by the mod was not lowered while defending");
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsDefending(notnull SCR_ChimeraAIAgent soldier)
	{
		AIActionBase action;
		if (soldier.m_UtilityComponent)
			action = soldier.m_UtilityComponent.GetCurrentAction();

		return action && action.IsInherited(SCR_AIDefendBehavior);
	}
}
