//! 個別の移動の途中で止まった兵士に気づき、回り道を渡して、目的地に着かせるか。曲がり角のすぐ手前で止まった回り道も、やめるかを見る。
//! 塀に突き当たる兵士は、いつも出るとは限らないので (SKMT_DetourFenceCase)、元の位置に戻し続けて、必ず止まる兵士を作る。
//! 移動の機能が無効なら、何もしないのを見る
class SKMT_DetourNoticeCase : SKMT_DetourSiteCase
{
	protected static const int STEP_MS = 100;
	protected static const int NOTICE_WATCH_MS = 24000;
	// 曲がり角に着いたとみなす半径 (0.7 m) の、少し外
	protected static const vector NEAR_CORNER = "0 0 -1.5";
	// 止まったとみなす時間 (4秒) と、見直しの間隔 (1秒) に、行動が始まるまでの分を足した範囲
	protected static const int NOTICE_EARLIEST_MS = 3500;
	protected static const int NOTICE_LATEST_MS = 8000;
	// 移動を中断して待たせる。止まっていた時間を捨てたら、待つのを終える。見直しから外れたとみなす時間 (2.5秒) より前に、
	// 捨てなければ、待っていたことで数え直したのではない
	protected static const int WAIT_FROM_MS = 2500;
	protected static const int WAIT_LIMIT_MS = 2400;
	// 塀に突き当たった兵士と同じく、4秒に 1 m ほど滑らせる。西ではなく北へ滑らせるのは、西では、曲がり角が1つで足りる所に出るため
	protected static const vector SLIDE = "0 0 0.025";
	protected static const int ARRIVE_LIMIT_MS = 60000;
	protected static const float ARRIVED_M = 2;

	protected ref SKM_MoveToSpotBehavior m_Move;
	protected ref SKM_HoldSpotBehavior m_Wait;
	protected ref SKM_DetourBehavior m_Near;
	protected vector m_vPinned;
	protected int m_iElapsedMs;
	protected int m_iBlockedAtMs = -1;
	protected int m_iDetourAtMs = -1;
	protected int m_iGaveUpAtMs = -1;
	protected int m_iWaitEndMs = -1;
	protected int m_iCorners;
	protected bool m_bAllCorners;

	//------------------------------------------------------------------------------------------------
	override protected void Start()
	{
		m_vPinned = SoldierPos();
		// 止まる指定 (IDLE) でも、秒速 0.6 m ほどで歩く (1.9.0.42、2026-12-27)。戻す間に進む分を、小さくするために使う
		GiveMove(ECharacterStance.CROUCH, EMovementType.IDLE);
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
	protected void GiveMove(ECharacterStance stance, EMovementType speed)
	{
		m_Move = new SKM_MoveToSpotBehavior(m_Soldier.m_UtilityComponent, null, m_vGoal);
		m_Move.SetPace(stance, speed);
		m_Soldier.m_UtilityComponent.AddAction(m_Move);
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchNear()
	{
		if (!IsSoldierHere())
			return;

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
		if (soldier == m_Soldier && m_iBlockedAtMs < 0)
			m_iBlockedAtMs = m_iElapsedMs;
	}

	//------------------------------------------------------------------------------------------------
	override void OnSoldierDetoured(notnull SCR_ChimeraAIAgent soldier)
	{
		if (soldier != m_Soldier)
			return;

		array<ref AIActionBase> detours = {};
		soldier.m_UtilityComponent.FindActionsOfInheritedType(SKM_DetourBehavior, detours);
		m_iCorners = SKM_DetourBehavior.Cast(detours[0]).SKMT_CountCorners();
		array<vector> corners = {};
		SKM_DetourSearch search = new SKM_DetourSearch(m_Pathfinding);
		m_bAllCorners = search.Find(SoldierPos(), m_vGoal, corners) && corners.Count() == m_iCorners;
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchNotice()
	{
		if (!IsSoldierHere())
			return;

		m_iElapsedMs += STEP_MS;
		if (m_iElapsedMs == WAIT_FROM_MS)
		{
			m_Wait = new SKM_HoldSpotBehavior(m_Soldier.m_UtilityComponent, null);
			m_Wait.SetHold(ECharacterStance.CROUCH, m_vGoal);
			m_Wait.SetPriority(SCR_AIActionBase.PRIORITY_BEHAVIOR_ATTACK_SELECTED);
			m_Soldier.m_UtilityComponent.AddAction(m_Wait);
		}
		else if (m_Wait && m_iWaitEndMs < 0)
		{
			bool forgotten = !m_Soldier.m_SKM_StillWatch || !m_Soldier.m_SKM_StillWatch.m_Action;
			if (!forgotten && m_iElapsedMs - WAIT_FROM_MS >= WAIT_LIMIT_MS)
			{
				Fail("the time the soldier had stood was kept while he was told to wait");
				return;
			}

			if (forgotten)
			{
				m_iWaitEndMs = m_iElapsedMs;
				m_Wait.Complete();
			}
		}
		else if (m_iWaitEndMs >= 0 && m_iBlockedAtMs < 0)
		{
			m_vPinned = OnGround(m_vPinned + SLIDE);
		}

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
		SKMT_Log.Line(string.Format("DETOURNOTICE,movementOn=%1,blockedAtMs=%2,detourAtMs=%3,gaveUpAtMs=%4,moveEnded=%5,corners=%6,waitEndMs=%7,action=%8", on, m_iBlockedAtMs, m_iDetourAtMs, m_iGaveUpAtMs, m_Move.HasEnded(), m_iCorners, m_iWaitEndMs, m_Soldier.m_UtilityComponent.GetCurrentAction()));
		if (!on)
		{
			if (m_iBlockedAtMs >= 0 || m_iDetourAtMs >= 0)
				Fail("a soldier was sent around although the movement feature is disabled");
			else
				Finish();

			return;
		}

		int noticedMs = m_iBlockedAtMs - m_iWaitEndMs;
		if (noticedMs < NOTICE_EARLIEST_MS || noticedMs > NOTICE_LATEST_MS || m_iDetourAtMs < m_iBlockedAtMs)
			Fail("the soldier who stood still was not noticed in time, or was not sent around");
		// 足りなくても、道筋を作れる兵士は着いてしまうので、ここで数を見る。1つで足りる所では、すべて渡したかを確かめられない
		else if (!m_bAllCorners || m_iCorners < 2)
			Fail("the soldier was not given all the corners");
		// 回り道の間も戻しているので、曲がり角へも進めない。その回り道はやめ、元の移動は残す
		else if (m_iGaveUpAtMs < 0 || m_iGaveUpAtMs - m_iDetourAtMs > NOTICE_LATEST_MS || m_Move.HasEnded())
			Fail("the detour that did not advance was kept, or the original move was lost");
		else
			StartArrival();
	}

	//------------------------------------------------------------------------------------------------
	// 回り道を渡されるまで止めておき、渡されたら放す。止まった兵士が、着くところまでを、通して見る
	protected void StartArrival()
	{
		m_Move.Fail();
		GiveMove(ECharacterStance.STAND, EMovementType.RUN);
		m_Soldier.m_SKM_StillWatch.m_fNextSearchMs = 0;
		m_iElapsedMs = 0;
		m_iCorners = 0;
		m_Queue.CallLater(WatchArrival, STEP_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchArrival()
	{
		if (!IsSoldierHere())
			return;

		m_iElapsedMs += STEP_MS;
		if (m_iCorners == 0)
			m_Soldier.GetControlledEntity().SetOrigin(m_vPinned);

		if (!m_Move.HasEnded() && m_iElapsedMs < ARRIVE_LIMIT_MS)
			return;

		m_Queue.Remove(WatchArrival);
		float left = vector.DistanceXZ(SoldierPos(), m_vGoal);
		SKMT_Log.Line(string.Format("DETOURARRIVAL,ms=%1,corners=%2,moveEnded=%3,left=%4", m_iElapsedMs, m_iCorners, m_Move.HasEnded(), left));
		if (m_iCorners == 0 || !m_Move.HasEnded() || left > ARRIVED_M)
			Fail("the soldier who had stopped did not reach the goal");
		else
			Finish();
	}
}
