//! 回り道の部品を確かめる。塀の向こうへの曲がり角を探せるか、その順に歩いて元の行動に戻るか、元の行動が終わったらやめるか
class SKMT_DetourPartsCase : SKMT_DetourSiteCase
{
	// 塀の端を回るのに足りる長さ。これより長ければ、遠回りしすぎている
	protected static const float LENGTH_MAX_M = 110;
	protected static const float NEAR_CORNER_M = 2;
	protected static const int WALK_LIMIT_S = 60;
	protected static const float PROGRESS_MIN_M = 5;
	// 次の曲がり角へ移る間に、0.4 秒ほど、元の行動が選ばれる (1.9.0.42、2026-12-27)。0.2 秒おきに数えて、1 秒まで許す
	protected static const int OFF_DETOUR_MAX = 5;
	protected static const vector DRAG = "8 0 0";

	protected ref array<vector> m_aCorners = {};
	protected int m_iPassed;
	// 最後の曲がり角に着く前に、回り道でない行動をしていた回数。次の曲がり角を足し忘れても、本体の道筋で着くことがあるため
	protected int m_iOffDetour;
	protected ref SCR_AIMoveIndividuallyBehavior m_Move;
	protected ref SCR_AIMoveIndividuallyBehavior m_NewMove;
	protected ref SKM_HoldSpotBehavior m_Interrupt;
	protected bool m_bMoveArrived;
	protected bool m_bBackArrived;

	//------------------------------------------------------------------------------------------------
	override protected void Start()
	{
		vector from = SoldierPos();
		SKM_DetourSearch search = new SKM_DetourSearch(m_Pathfinding);
		int startTick = System.GetTickCount();
		bool found = search.Find(from, m_vGoal, m_aCorners);
		int ms = System.GetTickCount(startTick);

		float length = 0;
		bool clear = true;
		vector last = from;
		array<vector> way = {};
		way.Copy(m_aCorners);
		way.Insert(m_vGoal);
		foreach (vector point : way)
		{
			length += vector.DistanceXZ(last, point);
			clear = clear && IsClear(last, point);
			last = point;
		}

		SKMT_Log.Line(string.Format("DETOURSEARCH,found=%1,corners=%2,length=%3,clear=%4,rays=%5,ms=%6", found, m_aCorners.Count(), length, clear, search.GetRays(), ms));
		if (!found || !clear || length > LENGTH_MAX_M)
		{
			Fail("no usable way around the fence");
			return;
		}

		// 届かない所 (高い空) へは、近づける点まで行かせる
		array<vector> partial = {};
		vector unreachable = m_vGoal + "0 200 0";
		SKM_DetourSearch second = new SKM_DetourSearch(m_Pathfinding);
		float progress = 0;
		if (second.Find(from, unreachable, partial))
			progress = vector.DistanceXZ(from, m_vGoal) - vector.DistanceXZ(partial[partial.Count() - 1], m_vGoal);

		SKMT_Log.Line(string.Format("DETOURPARTIAL,corners=%1,progress=%2,rays=%3", partial.Count(), progress, second.GetRays()));
		if (progress < PROGRESS_MIN_M)
		{
			Fail("the way to an unreachable goal does not get closer to it");
			return;
		}

		m_Move = new SCR_AIMoveIndividuallyBehavior(m_Soldier.m_UtilityComponent, null, m_vGoal);
		m_Move.m_OnActionCompleted.Insert(OnMoveArrived);
		m_Soldier.m_UtilityComponent.AddAction(m_Move);
		SKM_DetourBehavior.Start(m_Soldier.m_UtilityComponent, m_Move, m_aCorners);
		m_Queue.CallLater(WatchWalk, 200, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnMoveArrived(SCR_AIActionBase action)
	{
		m_bMoveArrived = true;
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchWalk()
	{
		if (!m_Soldier || !m_Soldier.GetControlledEntity())
		{
			Fail("the soldier is gone");
			return;
		}

		m_iWatchedS += 200;
		vector pos = SoldierPos();
		if (m_iPassed < m_aCorners.Count() && vector.DistanceXZ(pos, m_aCorners[m_iPassed]) < NEAR_CORNER_M)
			m_iPassed++;

		if (m_iPassed < m_aCorners.Count() && m_iWatchedS > 1000 && !SKM_DetourBehavior.Cast(m_Soldier.m_UtilityComponent.GetCurrentAction()))
			m_iOffDetour++;

		if (!m_bMoveArrived && m_iWatchedS < WALK_LIMIT_S * 1000)
			return;

		m_Queue.Remove(WatchWalk);
		SKMT_Log.Line(string.Format("DETOURWALK,ms=%1,passed=%2,corners=%3,arrived=%4,left=%5,offDetour=%6", m_iWatchedS, m_iPassed, m_aCorners.Count(), m_bMoveArrived, vector.DistanceXZ(pos, m_vGoal), m_iOffDetour));
		if (!m_bMoveArrived || m_iPassed < m_aCorners.Count() || m_aCorners.Count() < 2 || m_iOffDetour > OFF_DETOUR_MAX)
		{
			Fail("the soldier did not go through the corners to the goal");
			return;
		}

		StartBack();
		m_Queue.CallLater(CancelMove, 3000);
	}

	//------------------------------------------------------------------------------------------------
	// 来た道を戻る向きの曲がり角を渡し、すぐには着かないようにする
	protected void StartBack()
	{
		array<vector> back = {m_aCorners[0]};
		m_Move = new SCR_AIMoveIndividuallyBehavior(m_Soldier.m_UtilityComponent, null, OnGround(GetSite()));
		m_Soldier.m_UtilityComponent.AddAction(m_Move);
		m_bBackArrived = false;
		SKM_DetourBehavior.Start(m_Soldier.m_UtilityComponent, m_Move, back).m_OnActionCompleted.Insert(OnBackArrived);
	}

	//------------------------------------------------------------------------------------------------
	protected void OnBackArrived(SCR_AIActionBase action)
	{
		m_bBackArrived = true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsDetouring()
	{
		if (!m_Soldier || !m_Soldier.GetControlledEntity())
			Fail("the soldier is gone");
		else if (!SKM_DetourBehavior.Cast(m_Soldier.m_UtilityComponent.GetCurrentAction()))
			Fail("the detour is not running, so ending it cannot be tested");
		else
			return true;

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void CancelMove()
	{
		if (!IsDetouring())
			return;

		m_Move.Fail();
		m_Queue.CallLater(CheckCanceled, 3000);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckCanceled()
	{
		if (!CheckEnded("CANCEL"))
			return;

		StartBack();
		m_Queue.CallLater(Interrupt, 3000);
	}

	//------------------------------------------------------------------------------------------------
	// 撃ち合いのように、優先度の高い行動に割り込まれている間に、離れた所へ動いたことにする
	protected void Interrupt()
	{
		if (!IsDetouring())
			return;

		m_Interrupt = new SKM_HoldSpotBehavior(m_Soldier.m_UtilityComponent, null);
		m_Interrupt.SetHold(ECharacterStance.CROUCH, m_vGoal);
		m_Interrupt.SetPriority(SCR_AIActionBase.PRIORITY_BEHAVIOR_ATTACK_SELECTED);
		m_Soldier.m_UtilityComponent.AddAction(m_Interrupt);
		m_Queue.CallLater(DragAway, 1500);
	}

	//------------------------------------------------------------------------------------------------
	protected void DragAway()
	{
		if (!m_Soldier || !m_Soldier.GetControlledEntity())
		{
			Fail("the soldier is gone");
			return;
		}

		// 割り込まれただけなら、続きに戻れるように、残っている
		if (m_Soldier.m_UtilityComponent.GetCurrentAction() != m_Interrupt || !m_Soldier.m_UtilityComponent.HasActionOfType(SKM_DetourBehavior))
		{
			Fail("the detour was not interrupted, or was dropped by the interruption alone");
			return;
		}

		m_Soldier.GetControlledEntity().SetOrigin(OnGround(SoldierPos() + DRAG));
		m_Queue.CallLater(CheckDraggedAway, 2000);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckDraggedAway()
	{
		if (!CheckEnded("DRAGGED"))
			return;

		array<ref AIActionBase> actions = {};
		m_Soldier.m_UtilityComponent.GetActions(actions);
		if (!actions.Contains(m_Move))
		{
			Fail("the move was lost together with its detour");
			return;
		}

		m_Interrupt.Fail();
		StartBack();
		m_Queue.CallLater(GiveNewMove, 3000);
	}

	//------------------------------------------------------------------------------------------------
	protected void GiveNewMove()
	{
		if (!IsDetouring())
			return;

		// 元の移動と型を変える。同じ型では、本体が元の移動を失敗させるので、取り消したときと同じになる
		m_NewMove = new SKM_MoveToSpotBehavior(m_Soldier.m_UtilityComponent, null, m_vGoal);
		m_Soldier.m_UtilityComponent.AddAction(m_NewMove);
		m_Queue.CallLater(CheckNewMove, 2000);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckNewMove()
	{
		if (CheckEnded("NEWMOVE"))
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected bool CheckEnded(string why)
	{
		if (!m_Soldier || !m_Soldier.GetControlledEntity())
		{
			Fail("the soldier is gone");
			return false;
		}

		bool left = m_Soldier.m_UtilityComponent.HasActionOfType(SKM_DetourBehavior);
		SKMT_Log.Line(string.Format("DETOURENDED,why=%1,left=%2,arrived=%3,action=%4", why, left, m_bBackArrived, m_Soldier.m_UtilityComponent.GetCurrentAction()));
		// 着いて終わったのなら、やめたかどうかは分からない
		if (m_bBackArrived)
		{
			Fail("the soldier reached the corner, so ending the detour was not tested");
			return false;
		}

		if (left)
		{
			Fail("the detour went on although the move it was for ended, or a new move was ordered");
			return false;
		}

		return true;
	}
}
