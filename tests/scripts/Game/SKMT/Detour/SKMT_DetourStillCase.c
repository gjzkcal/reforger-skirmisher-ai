//! 動けている兵士や、わけがあって同じ所にいる兵士を、回り込ませないか。次の4人を、同時に見る。
//! 伏せて這う兵士、走る兵士、目的地のすぐそばで、それ以上進めない兵士、休止から起きたばかりの兵士。
//! 目的地のすぐそばの兵士だけは、止まったとは見るが、間に物がないので、回り道を渡さない
class SKMT_DetourStillCase : SKMT_Case
{
	protected static const int STEP_MS = 100;
	protected static const int WATCH_MS = 30000;
	protected static const float CRAWL_M = 30;
	protected static const float RUN_M = 80;
	// 進んでいなければ、見分けられたことにならない
	protected static const float CRAWLED_MIN_M = 8;
	protected static const float RAN_MIN_M = 30;
	// 行動が完了する半径 (1 m) の、少し外
	protected static const vector CLOSE_GOAL = "1.8 0 0.9";
	// 眠る直前に、移動を始めさせる。先に進んでしまうと、眠る前と後の位置が離れて、止まったとみなす条件に、もともと合わない
	protected static const int SLEEPER_MOVE_MS = 2500;
	protected static const int SLEEP_FROM_MS = 4000;
	// 止まったとみなす時間 (4秒) より長く眠らせる
	protected static const int SLEEP_TO_MS = 14000;

	protected SCR_ChimeraAIAgent m_Crawler;
	protected SCR_ChimeraAIAgent m_Runner;
	protected SCR_ChimeraAIAgent m_Close;
	protected SCR_ChimeraAIAgent m_Sleeper;
	protected vector m_vCrawlStart;
	protected vector m_vRunStart;
	protected vector m_vClose;
	protected vector m_vSleep;
	protected vector m_vCrawlTo;
	protected ref SCR_AIMoveIndividuallyBehavior m_CloseMove;
	protected ref SKM_MoveToSpotBehavior m_SleeperMove;
	protected bool m_bSlept;
	protected bool m_bCloseCurrent = true;
	protected int m_iElapsedMs;
	protected int m_iBlocked;
	protected int m_iDetoured;

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		m_Group = SCR_AIGroup.Cast(SpawnAt(GROUP_US, GetSite()));
		if (!m_Group)
		{
			Fail("no group");
			return;
		}

		m_Queue.CallLater(GiveMoves, 8000);
	}

	//------------------------------------------------------------------------------------------------
	protected void GiveMoves()
	{
		KeepAwake(m_Group);
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		vector crawlTo, runTo;
		if (agents.Count() < 4 || !FindLandPoint(PosOf(agents[3]), CRAWL_M, crawlTo, true) || !FindLandPoint(PosOf(agents[2]), RUN_M, runTo, true))
		{
			Fail("too few soldiers, or nowhere to go");
			return;
		}

		m_Crawler = SCR_ChimeraAIAgent.Cast(agents[3]);
		m_vCrawlStart = PosOf(m_Crawler);
		Crawl(m_Crawler, crawlTo);

		m_Runner = SCR_ChimeraAIAgent.Cast(agents[2]);
		m_vRunStart = PosOf(m_Runner);
		m_Runner.m_UtilityComponent.AddAction(new SCR_AIMoveIndividuallyBehavior(m_Runner.m_UtilityComponent, null, runTo));

		m_Close = SCR_ChimeraAIAgent.Cast(agents[1]);
		m_vClose = PosOf(m_Close);
		m_CloseMove = new SCR_AIMoveIndividuallyBehavior(m_Close.m_UtilityComponent, null, m_vClose + CLOSE_GOAL);
		m_Close.m_UtilityComponent.AddAction(m_CloseMove);

		m_Sleeper = SCR_ChimeraAIAgent.Cast(agents[0]);
		m_vCrawlTo = crawlTo;

		m_Queue.CallLater(Watch, STEP_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	protected vector PosOf(notnull AIAgent agent)
	{
		return agent.GetControlledEntity().GetOrigin();
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_MoveToSpotBehavior Crawl(notnull SCR_ChimeraAIAgent soldier, vector target)
	{
		SKM_MoveToSpotBehavior crawl = new SKM_MoveToSpotBehavior(soldier.m_UtilityComponent, null, target);
		crawl.SetPace(ECharacterStance.PRONE, EMovementType.WALK);
		soldier.m_UtilityComponent.AddAction(crawl);
		return crawl;
	}

	//------------------------------------------------------------------------------------------------
	override void OnSoldierBlocked(notnull SCR_ChimeraAIAgent soldier)
	{
		if (soldier == m_Close)
			return;

		m_iBlocked++;
		string who = "sleeper";
		if (soldier == m_Crawler)
			who = "crawler";
		else if (soldier == m_Runner)
			who = "runner";

		SKMT_Log.Line(string.Format("DETOURBLOCKED,t=%1,who=%2,action=%3", m_iElapsedMs, who, soldier.m_UtilityComponent.GetCurrentAction()));
	}

	//------------------------------------------------------------------------------------------------
	override void OnSoldierDetoured(notnull SCR_ChimeraAIAgent soldier)
	{
		m_iDetoured++;
	}

	//------------------------------------------------------------------------------------------------
	protected void Watch()
	{
		if (!IsHere(m_Crawler) || !IsHere(m_Runner) || !IsHere(m_Close) || !IsHere(m_Sleeper))
		{
			Fail("a soldier is gone");
			return;
		}

		m_iElapsedMs += STEP_MS;
		m_Close.GetControlledEntity().SetOrigin(m_vClose);
		// 行動が始まるまでの1秒は、数えない
		if (m_iElapsedMs > 1000 && m_Close.m_UtilityComponent.GetCurrentAction() != m_CloseMove)
			m_bCloseCurrent = false;

		if (m_iElapsedMs == SLEEPER_MOVE_MS)
			m_SleeperMove = Crawl(m_Sleeper, m_vCrawlTo);

		if (m_iElapsedMs == SLEEP_FROM_MS)
		{
			m_vSleep = PosOf(m_Sleeper);
			m_Sleeper.AllowMaxLOD();
			m_Sleeper.SetPermanentLOD(AIAgent.GetMaxLOD());
		}
		else if (m_iElapsedMs == SLEEP_TO_MS)
		{
			// 眠っていた兵士が、同じ移動を続けるのでなければ、見分けられたことにならない
			m_bSlept = m_Sleeper.GetLOD() >= AIAgent.GetMaxLOD() && m_Sleeper.m_UtilityComponent.GetCurrentAction() == m_SleeperMove;
			m_Sleeper.PreventMaxLOD();
			m_Sleeper.SetPermanentLOD(0);
		}

		if (m_iElapsedMs > SLEEP_FROM_MS && m_iElapsedMs <= SLEEP_TO_MS)
			m_Sleeper.GetControlledEntity().SetOrigin(m_vSleep);

		if (m_iElapsedMs >= WATCH_MS)
			Judge();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsHere(SCR_ChimeraAIAgent soldier)
	{
		return soldier && soldier.GetControlledEntity();
	}

	//------------------------------------------------------------------------------------------------
	protected void Judge()
	{
		m_Queue.Remove(Watch);
		float crawled = vector.DistanceXZ(PosOf(m_Crawler), m_vCrawlStart);
		float ran = vector.DistanceXZ(PosOf(m_Runner), m_vRunStart);
		SKMT_Log.Line(string.Format("DETOURSTILL,movementOn=%1,blocked=%2,crawled=%3,ran=%4,closeCurrent=%5,slept=%6,sleeperMoved=%7,detoured=%8", SKM_Settings.Get().m_bMovement, m_iBlocked, crawled, ran, m_bCloseCurrent, m_bSlept, vector.DistanceXZ(PosOf(m_Sleeper), m_vSleep), m_iDetoured));
		// 無効なら、だれも見ないので、見分けられたことにならない
		if (!SKM_Settings.Get().m_bMovement)
			SKMT_Log.Line("UNTESTED,DETOUR_STILL,the movement feature is disabled, so nobody was watched");

		if (m_iBlocked > 0 || m_iDetoured > 0)
			Fail("a soldier who was moving, or had a reason to stay, was taken for a blocked one");
		else if (crawled < CRAWLED_MIN_M || ran < RAN_MIN_M)
			Fail("the crawling or the running soldier did not advance, so the case did not test what it is about");
		else if (!m_bCloseCurrent || !m_bSlept)
			Fail("the soldier close to the goal, or the sleeping one, did not keep the move, so the case did not test what it is about");
		else
			Finish();
	}
}
