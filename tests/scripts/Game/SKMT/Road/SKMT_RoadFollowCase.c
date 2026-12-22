//! 警戒の分隊を歩かせてから、離れた所の兵士に付いて行くよう命じる。相手がプレイヤーなら、道筋、隊形、武器の構えが本体のままに戻り、
//! AI なら道路を避けるのを見る。最後に命令を消して、付いて歩くのをやめると、また避けるのを見る。
//! 専用サーバーにはプレイヤーがいないので、相手がプレイヤーかどうかの答えだけを、テストの側で差し替える (Hooks/SKM_SquadMovement.c)。
//! 道筋は、兵士に付けた印で見る。歩いた跡は見ない
class SKMT_RoadFollowCase : SKMT_Case
{
	static const ResourceName WP_FOLLOW = "{A0509D3C4DD4475E}Prefabs/AI/Waypoints/AIWaypoint_Follow.et";
	static const int SPAWN_WAIT_MS = 6000;
	// 分隊は、2秒おきに、道筋の選び方を見直す
	static const int UPDATE_WAIT_MS = 5000;
	static const int MOVE_WAIT_MS = 10000;
	// 武器は、下ろした次の見直しで、下りたのを見てから、印が消える
	static const int LOWER_WAIT_MS = 8000;
	// ケースが終わるまでに追い付くと、付いて歩く行動が終わる
	static const float TARGET_DISTANCE_M = 200;
	static const string AVOID_FORMATION = "StaggeredColumn";

	protected IEntity m_Followed;
	protected AIWaypoint m_MoveWaypoint;
	protected SCR_EntityWaypoint m_FollowWaypoint;
	protected bool m_bFollowedIsPlayer;
	protected int m_iAskedAsPlayer;
	protected int m_iSoldiers;
	protected int m_iAvoiding;
	protected int m_iMarkedRaised;
	protected int m_iRaised;

	//------------------------------------------------------------------------------------------------
	//! フックが、付いて行く相手がプレイヤーかを、本体に尋ねる代わりに呼ぶ
	bool IsFollowedPlayer(IEntity entity)
	{
		if (!m_bFollowedIsPlayer || !entity || entity != m_Followed)
			return false;

		m_iAskedAsPlayer++;
		return true;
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

		m_Queue.CallLater(MakeWary, SPAWN_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void MakeWary()
	{
		KeepAwake(m_Group);
		KeepAwake(m_ThirdGroup);
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		m_Followed = m_ThirdGroup.GetLeaderEntity();
		if (!utility || !m_Followed)
		{
			Fail("no utility or nobody to follow");
			return;
		}

		utility.SKM_Stimulate(SKM_EAlertStage.WARY, SKM_EAlertReason.GUNSHOT_FAR);
		m_MoveWaypoint = AIWaypoint.Cast(SpawnAt(WP_MOVE, m_Followed.GetOrigin()));
		if (!m_MoveWaypoint)
		{
			Fail("no move waypoint");
			return;
		}

		m_Group.AddWaypoint(m_MoveWaypoint);
		m_Queue.CallLater(FollowPlayer, MOVE_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void FollowPlayer()
	{
		// 先に、隊形と構えまで変わっていたことを見ておかないと、命令の後に変わっていなくても、戻ったとは言えない
		bool enabled = SKM_Settings.Get().m_bMovement;
		if (!Check("MOVE", false, enabled))
			return;

		if (enabled != (FormationName() == AVOID_FORMATION) || enabled != (m_iMarkedRaised == m_iSoldiers))
		{
			Fail("unexpected formation or weapons: MOVE");
			return;
		}

		m_FollowWaypoint = SCR_EntityWaypoint.Cast(SpawnAt(WP_FOLLOW, m_Followed.GetOrigin()));
		if (!m_FollowWaypoint)
		{
			Fail("no follow waypoint");
			return;
		}

		m_bFollowedIsPlayer = true;
		m_FollowWaypoint.SetEntity(m_Followed);
		m_Group.AddWaypoint(m_FollowWaypoint);
		m_Group.RemoveWaypoint(m_MoveWaypoint);
		m_Queue.CallLater(FollowSoldier, LOWER_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void FollowSoldier()
	{
		if (!Check("PLAYER", true, false))
			return;

		bool enabled = SKM_Settings.Get().m_bMovement;
		if (enabled && m_iAskedAsPlayer == 0)
		{
			Fail("the followed player was never looked at");
			return;
		}

		// 無効の回は、武器を見ない。待機の間に本体が構えさせた兵士は、構えたまま歩く
		if (FormationName() == AVOID_FORMATION || m_iMarkedRaised > 0 || (enabled && m_iRaised > 0))
		{
			Fail("the formation or the weapons were not restored: PLAYER");
			return;
		}

		m_bFollowedIsPlayer = false;
		m_Queue.CallLater(FollowPlayerAgain, UPDATE_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void FollowPlayerAgain()
	{
		if (!Check("SOLDIER", true, SKM_Settings.Get().m_bMovement))
			return;

		m_bFollowedIsPlayer = true;
		m_Queue.CallLater(StopFollowing, UPDATE_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void StopFollowing()
	{
		if (!Check("PLAYER_AGAIN", true, false))
			return;

		// 相手をプレイヤーとしたまま、命令だけを消す。答えも変えると、付いて歩くのをやめたから避けたのかが、分からない
		m_Group.RemoveWaypoint(m_FollowWaypoint);
		m_Queue.CallLater(JudgeStopped, UPDATE_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void JudgeStopped()
	{
		if (Check("STOPPED", false, SKM_Settings.Get().m_bMovement))
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	//! 期待と違えば、ケースを失敗で終えて false を返す
	protected bool Check(string step, bool expectFollowing, bool expectAvoid)
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility || !m_Followed)
		{
			Fail("squad or followed soldier gone");
			return false;
		}

		CountSoldiers(step);
		SCR_AIFollowActivity follow = SCR_AIFollowActivity.Cast(utility.GetCurrentAction());
		bool following = follow && follow.m_Entity.m_Value == m_Followed;
		bool wary = utility.SKM_GetState().GetStage() >= SKM_EAlertStage.WARY;
		bool avoids = utility.SKM_GetMovement().AvoidsRoads();
		SKMT_Log.Line(string.Format("ROADFOLLOW,step=%1,following=%2,wary=%3,avoids=%4,avoiding=%5,soldiers=%6,asked=%7", step, following, wary, avoids, m_iAvoiding, m_iSoldiers, m_iAskedAsPlayer) + string.Format(",raisedByMod=%1,raised=%2,formation=%3,action=%4", m_iMarkedRaised, m_iRaised, FormationName(), utility.GetCurrentAction()));

		int expectAvoiding = 0;
		if (expectAvoid)
			expectAvoiding = m_iSoldiers;

		if (!wary)
			Fail("unexpected stage: " + step);
		else if (following != expectFollowing)
			Fail("unexpected activity: " + step);
		else if (m_iSoldiers == 0 || avoids != expectAvoid || m_iAvoiding != expectAvoiding)
			Fail("unexpected route choice: " + step);
		else
			return true;

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void CountSoldiers(string step)
	{
		m_iSoldiers = 0;
		m_iAvoiding = 0;
		m_iMarkedRaised = 0;
		m_iRaised = 0;
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(agent);
			ChimeraCharacter body = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (!soldier || !soldier.m_UtilityComponent || !body)
				continue;

			m_iSoldiers++;
			if (soldier.m_SKM_bAvoidsRoads)
				m_iAvoiding++;

			if (soldier.m_SKM_bRaisedWeapon)
				m_iMarkedRaised++;

			bool raised = body.GetCharacterController().IsWeaponRaised();
			if (raised)
				m_iRaised++;

			SKMT_Log.Line(string.Format("ROADFOLLOWER,step=%1,raised=%2,byMod=%3,action=%4", step, raised, soldier.m_SKM_bRaisedWeapon, soldier.m_UtilityComponent.GetCurrentAction()));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected string FormationName()
	{
		AIGroupMovementComponent movement = AIGroupMovementComponent.Cast(m_Group.FindComponent(AIGroupMovementComponent));
		if (!movement || !movement.GetFormationDefinition(0))
			return "-";

		return movement.GetFormationDefinition(0).GetName();
	}
}
