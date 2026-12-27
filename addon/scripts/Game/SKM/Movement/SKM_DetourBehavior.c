//! 止まった兵士を、曲がり角まで歩かせる行動。元の移動の行動は残し、着いたら、元の行動の続きに戻す
class SKM_DetourBehavior : SKM_MoveToSpotBehavior
{
	// 元の行動のすぐ上に置く。撃つ行動や、危険から逃げる行動との順は、元の行動と同じにする
	protected static const float PRIORITY_ABOVE = 0.1;
	// 道筋を作れない兵士は、着いた所から次の点へ、まっすぐ進む。大きいと、曲がり角の手前から進んで、同じ物に突き当たる
	protected static const float CORNER_RADIUS_M = 0.7;
	// 見直しの間に走って進む分より、大きくする
	protected static const float DRAGGED_AWAY_M = 5;

	protected SCR_AIMoveIndividuallyBehavior m_Blocked;
	protected ref array<vector> m_aRest;
	// 回り道を始めたときにあった、個別の移動。これにないものは、後から命じられた移動
	protected ref array<ref AIActionBase> m_aKnownMoves = {};
	// 最後に、この行動をしていた位置
	protected vector m_vLastPos;

	//------------------------------------------------------------------------------------------------
	static SKM_DetourBehavior Start(notnull SCR_AIUtilityComponent utility, notnull SCR_AIMoveIndividuallyBehavior blocked, notnull array<vector> corners)
	{
		array<vector> rest = {};
		rest.Copy(corners);
		vector next = rest[0];
		rest.RemoveOrdered(0);

		SKM_DetourBehavior detour = new SKM_DetourBehavior(utility, null, next, blocked.GetPriority() + PRIORITY_ABOVE, blocked.EvaluatePriorityLevel(), null, CORNER_RADIUS_M);
		detour.m_Blocked = blocked;
		detour.m_aRest = rest;
		detour.m_vLastPos = utility.m_OwnerEntity.GetOrigin();
		CollectMoves(utility, detour.m_aKnownMoves);
		SKM_MoveToSpotBehavior toSpot = SKM_MoveToSpotBehavior.Cast(blocked);
		if (toSpot)
			detour.CopyPace(toSpot);
		else
			detour.SetPace(ECharacterStance.STAND, EMovementType.RUN);

		utility.AddAction(detour);
		return detour;
	}

	//------------------------------------------------------------------------------------------------
	// 元の行動が、取り消されたり、別の理由で終わったりしたら、回り込む理由もなくなる。終わり方によらず気づけるように、
	// 本体の行動の一覧に残っているかで見る。新しい移動を命じられたときも、同じ型なら、本体が古いほうを
	// 失敗させるので、これで気づく (1.9.0.42、2026-12-27、専用サーバー)。型が違うと、両方が残るので、別に見る。
	// 続けると、元の行動より優先度が高い分だけ、新しい移動が後回しになる
	override float CustomEvaluate()
	{
		if (!IsBlockedActionQueued() || HasNewMove() || IsDraggedAway())
		{
			Fail();
			return 0;
		}

		return super.CustomEvaluate();
	}

	//------------------------------------------------------------------------------------------------
	override void OnActionCompleted()
	{
		super.OnActionCompleted();
		// 間を空けると、元の行動に戻って、次の曲がり角と違うほうへ歩き出す
		if (!m_aRest.IsEmpty() && IsBlockedActionQueued() && !HasNewMove())
			Start(m_Utility, m_Blocked, m_aRest);
	}

	//------------------------------------------------------------------------------------------------
	// 撃ち合いなどに割り込まれて、離れた所へ動いた後は、前の曲がり角へ戻ると遠回りになり、途中で別の物に突き当たりうる
	protected bool IsDraggedAway()
	{
		vector pos = m_Utility.m_OwnerEntity.GetOrigin();
		if (m_Utility.GetCurrentAction() == this)
			m_vLastPos = pos;

		return vector.DistanceXZ(pos, m_vLastPos) > DRAGGED_AWAY_M;
	}

	//------------------------------------------------------------------------------------------------
	protected static void CollectMoves(notnull SCR_AIUtilityComponent utility, notnull array<ref AIActionBase> moves)
	{
		utility.FindActionsOfInheritedType(SCR_AIMoveIndividuallyBehavior, moves);
	}

	//------------------------------------------------------------------------------------------------
	// 元の移動より優先度の低い移動は、数えない。元の移動が残る間は始まらないので、回り道をやめても、早くならない
	protected bool HasNewMove()
	{
		float blockedPriority = TotalPriority(m_Blocked);
		array<ref AIActionBase> moves = {};
		CollectMoves(m_Utility, moves);
		foreach (AIActionBase move : moves)
		{
			if (move != this && !m_aKnownMoves.Contains(move) && TotalPriority(SCR_AIActionBase.Cast(move)) >= blockedPriority)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected float TotalPriority(notnull SCR_AIActionBase action)
	{
		return action.GetPriority() + action.EvaluatePriorityLevel();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsBlockedActionQueued()
	{
		if (!m_Blocked || !m_Utility)
			return false;

		array<ref AIActionBase> actions = {};
		m_Utility.GetActions(actions);
		return actions.Contains(m_Blocked);
	}
}
