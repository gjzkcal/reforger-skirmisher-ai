//! 個別の移動の途中で止まった兵士に気づき、回り道を渡すか。曲がり角のすぐ手前で止まった回り道も、やめるかを見る。
//! 塀に突き当たる兵士は、いつも出るとは限らないので (SKMT_DetourFenceCase)、元の位置に戻し続けて、必ず止まる兵士を作る。
//! 移動の機能が無効なら、何もしないのを見る
class SKMT_DetourNoticeCase : SKMT_DetourSiteCase
{
	protected static const int STEP_MS = 100;
	protected static const int NOTICE_WATCH_MS = 20000;
	// 前の確認で探してから、次に探すまでの10秒を待ち、そこから1回か2回探す分
	protected static const int CLEAR_WATCH_MS = 22000;
	protected static const int CLEAR_SEARCHES_MAX = 3;
	protected static const float CLEAR_GOAL_M = 12;
	// 曲がり角に着いたとみなす半径 (0.7 m) の、少し外
	protected static const vector NEAR_CORNER = "0 0 -1.5";
	// 止まったとみなす時間 (4秒) と、見直しの間隔 (1秒) に、行動が始まるまでの分を足した範囲
	protected static const int NOTICE_EARLIEST_MS = 3500;
	protected static const int NOTICE_LATEST_MS = 8000;

	protected ref SKM_MoveToSpotBehavior m_Move;
	protected vector m_vPinned;
	protected int m_iElapsedMs;
	protected int m_iBlockedAtMs = -1;
	protected int m_iDetourAtMs = -1;
	protected int m_iGaveUpAtMs = -1;
	protected ref SKM_DetourBehavior m_Near;
	protected int m_iBlockedCount;
	protected bool m_bDetoured;

	//------------------------------------------------------------------------------------------------
	override protected void Start()
	{
		m_Move = new SKM_MoveToSpotBehavior(m_Soldier.m_UtilityComponent, null, m_vGoal);
		// 止まる指定 (IDLE) でも、秒速 0.6 m ほどで歩く (1.9.0.42、2026-12-27)。戻す間に進む分を、小さくするために使う
		m_Move.SetPace(ECharacterStance.CROUCH, EMovementType.IDLE);
		m_vPinned = SoldierPos();
		m_Soldier.m_UtilityComponent.AddAction(m_Move);

		if (!SKM_Settings.Get().m_bMovement)
		{
			m_Queue.CallLater(WatchNotice, STEP_MS, true);
			return;
		}

		// 先に、曲がり角のすぐ手前で進めない回り道を、やめるかを見る
		array<vector> near = {m_vPinned + NEAR_CORNER};
		m_Near = SKM_DetourBehavior.Start(m_Soldier.m_UtilityComponent, m_Move, near);
		if (!m_Near.SKMT_HasSamePace(m_Move))
		{
			Fail("the detour does not keep the stance and the speed of the move");
			return;
		}

		m_Queue.CallLater(WatchNear, STEP_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchNear()
	{
		if (!m_Soldier || !m_Soldier.GetControlledEntity())
		{
			Fail("the soldier is gone");
			return;
		}

		m_iElapsedMs += STEP_MS;
		m_Soldier.GetControlledEntity().SetOrigin(m_vPinned);
		// 終わった行動は、本体が選び直すまで、一覧に残る。消えるのを待たないと、次の確認で、新しい回り道と数えてしまう
		bool listed = m_Soldier.m_UtilityComponent.HasActionOfType(SKM_DetourBehavior);
		if ((!m_Near.HasEnded() || listed) && m_iElapsedMs <= NOTICE_LATEST_MS)
			return;

		m_Queue.Remove(WatchNear);
		SKMT_Log.Line(string.Format("DETOURNEAR,ended=%1,ms=%2", m_Near.HasEnded(), m_iElapsedMs));
		// 着いて終わったのなら、止まったことに気づいたのではない
		if (!m_Near.HasEnded() || m_iElapsedMs < NOTICE_EARLIEST_MS)
		{
			Fail("the detour that stopped short of its corner was kept, or ended for another reason");
			return;
		}

		m_iElapsedMs = 0;
		m_iBlockedAtMs = -1;
		m_Queue.CallLater(WatchNotice, STEP_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	override void OnSoldierBlocked(notnull SCR_ChimeraAIAgent soldier)
	{
		if (soldier != m_Soldier)
			return;

		m_iBlockedCount++;
		if (m_iBlockedAtMs < 0)
			m_iBlockedAtMs = m_iElapsedMs;
	}

	//------------------------------------------------------------------------------------------------
	override void OnSoldierDetoured(notnull SCR_ChimeraAIAgent soldier)
	{
		if (soldier == m_Soldier)
			m_bDetoured = true;
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchNotice()
	{
		if (!m_Soldier || !m_Soldier.GetControlledEntity())
		{
			Fail("the soldier is gone");
			return;
		}

		m_iElapsedMs += STEP_MS;
		m_Soldier.GetControlledEntity().SetOrigin(m_vPinned);
		bool detouring = m_Soldier.m_UtilityComponent.HasActionOfType(SKM_DetourBehavior);
		if (detouring && m_iDetourAtMs < 0)
			m_iDetourAtMs = m_iElapsedMs;
		else if (!detouring && m_iDetourAtMs >= 0 && m_iGaveUpAtMs < 0)
			m_iGaveUpAtMs = m_iElapsedMs;

		if (m_iElapsedMs < NOTICE_WATCH_MS)
			return;

		m_Queue.Remove(WatchNotice);
		bool on = SKM_Settings.Get().m_bMovement;
		SKMT_Log.Line(string.Format("DETOURNOTICE,movementOn=%1,blockedAtMs=%2,detourAtMs=%3,gaveUpAtMs=%4,moveEnded=%5,action=%6", on, m_iBlockedAtMs, m_iDetourAtMs, m_iGaveUpAtMs, m_Move.HasEnded(), m_Soldier.m_UtilityComponent.GetCurrentAction()));
		if (!on)
		{
			if (m_iBlockedAtMs >= 0 || m_iDetourAtMs >= 0)
				Fail("a soldier was sent around although the movement feature is disabled");
			else
				Finish();

			return;
		}

		if (m_iBlockedAtMs < NOTICE_EARLIEST_MS || m_iBlockedAtMs > NOTICE_LATEST_MS || m_iDetourAtMs < m_iBlockedAtMs)
			Fail("the soldier who stood still was not noticed in time, or was not sent around");
		// 回り道の間も戻しているので、曲がり角へも進めない。その回り道はやめ、元の移動は残す
		else if (m_iGaveUpAtMs < 0 || m_iGaveUpAtMs - m_iDetourAtMs > NOTICE_LATEST_MS || m_Move.HasEnded())
			Fail("the detour that did not advance was kept, or the original move was lost");
		else
			StartClear();
	}

	//------------------------------------------------------------------------------------------------
	// 目的地までまっすぐ行ける兵士は、止まっていても、回り込ませない。探すのを繰り返しもしない
	protected void StartClear()
	{
		vector goal;
		for (int i = 0; i < 8; i++)
		{
			vector candidate;
			vector around = OnGround(m_vPinned + Vector(Math.Sin(i * Math.PI2 / 8) * CLEAR_GOAL_M, 0, Math.Cos(i * Math.PI2 / 8) * CLEAR_GOAL_M));
			if (m_Pathfinding.GetClosestPositionOnNavmesh(around, "1 3 1", candidate) && IsClear(m_vPinned, candidate))
			{
				goal = candidate;
				break;
			}
		}

		if (goal == vector.Zero)
		{
			Fail("no clear way in any direction");
			return;
		}

		m_Move.Fail();
		m_Move = new SKM_MoveToSpotBehavior(m_Soldier.m_UtilityComponent, null, goal);
		m_Move.SetPace(ECharacterStance.CROUCH, EMovementType.IDLE);
		m_Soldier.m_UtilityComponent.AddAction(m_Move);
		m_iElapsedMs = 0;
		m_iBlockedCount = 0;
		m_bDetoured = false;
		m_Queue.CallLater(WatchClear, STEP_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchClear()
	{
		if (!m_Soldier || !m_Soldier.GetControlledEntity())
		{
			Fail("the soldier is gone");
			return;
		}

		m_iElapsedMs += STEP_MS;
		m_Soldier.GetControlledEntity().SetOrigin(m_vPinned);
		if (m_iElapsedMs < CLEAR_WATCH_MS)
			return;

		m_Queue.Remove(WatchClear);
		SKMT_Log.Line(string.Format("DETOURCLEAR,searches=%1,detoured=%2,moveEnded=%3", m_iBlockedCount, m_bDetoured, m_Move.HasEnded()));
		if (m_iBlockedCount < 1 || m_iBlockedCount > CLEAR_SEARCHES_MAX || m_bDetoured || m_Move.HasEnded())
			Fail("a soldier with a clear way was sent around, was not looked at, or was looked at again and again");
		else
			Finish();
	}
}
