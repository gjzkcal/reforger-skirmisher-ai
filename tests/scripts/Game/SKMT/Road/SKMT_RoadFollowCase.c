//! 警戒の分隊に、離れた所の兵士に付いて行くよう命じる。相手がプレイヤーなら本体のまま、AI なら道路を避けるのを見る。
//! 専用サーバーにはプレイヤーがいないので、相手がプレイヤーかどうかの答えだけを、テストの側で差し替える (Hooks/SKM_SquadMovement.c)。
//! 道筋そのものは見ない
class SKMT_RoadFollowCase : SKMT_Case
{
	static const ResourceName WP_FOLLOW = "{A0509D3C4DD4475E}Prefabs/AI/Waypoints/AIWaypoint_Follow.et";
	static const int SPAWN_WAIT_MS = 6000;
	// 分隊は、2秒おきに、道筋の選び方を見直す
	static const int UPDATE_WAIT_MS = 5000;
	// ケースが終わるまでに追い付くと、付いて歩く行動が終わる
	static const float TARGET_DISTANCE_M = 150;

	protected IEntity m_Followed;
	protected bool m_bFollowedIsPlayer;
	protected int m_iAskedAsPlayer;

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
		m_Queue.CallLater(FollowPlayer, UPDATE_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void FollowPlayer()
	{
		// 先に避けていたことを見ておかないと、命令の後に避けていなくても、やめたとは言えない
		if (!Check("BEFORE", false, SKM_Settings.Get().m_bMovement))
			return;

		SCR_EntityWaypoint waypoint = SCR_EntityWaypoint.Cast(SpawnAt(WP_FOLLOW, m_Followed.GetOrigin()));
		if (!waypoint)
		{
			Fail("no follow waypoint");
			return;
		}

		m_bFollowedIsPlayer = true;
		waypoint.SetEntity(m_Followed);
		m_Group.AddWaypoint(waypoint);
		m_Queue.CallLater(FollowSoldier, UPDATE_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void FollowSoldier()
	{
		if (!Check("PLAYER", true, false))
			return;

		if (SKM_Settings.Get().m_bMovement && m_iAskedAsPlayer == 0)
		{
			Fail("the followed player was never looked at");
			return;
		}

		m_bFollowedIsPlayer = false;
		m_Queue.CallLater(JudgeSoldier, UPDATE_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void JudgeSoldier()
	{
		if (Check("SOLDIER", true, SKM_Settings.Get().m_bMovement))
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

		SCR_AIFollowActivity follow = SCR_AIFollowActivity.Cast(utility.GetCurrentAction());
		bool following = follow && follow.m_Entity.m_Value == m_Followed;
		bool wary = utility.SKM_GetState().GetStage() >= SKM_EAlertStage.WARY;
		bool avoids = utility.SKM_GetMovement().AvoidsRoads();
		int soldiers = 0;
		int avoiding = 0;
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(agent);
			if (!soldier)
				continue;

			soldiers++;
			if (soldier.m_SKM_bAvoidsRoads)
				avoiding++;
		}

		SKMT_Log.Line(string.Format("ROADFOLLOW,step=%1,following=%2,wary=%3,avoids=%4,avoiding=%5,soldiers=%6,asked=%7,action=%8", step, following, wary, avoids, avoiding, soldiers, m_iAskedAsPlayer, utility.GetCurrentAction()));

		int expectAvoiding = 0;
		if (expectAvoid)
			expectAvoiding = soldiers;

		if (!wary)
			Fail("unexpected stage: " + step);
		else if (following != expectFollowing)
			Fail("unexpected activity: " + step);
		else if (soldiers == 0 || avoids != expectAvoid || avoiding != expectAvoiding)
			Fail("unexpected route choice: " + step);
		else
			return true;

		return false;
	}
}
