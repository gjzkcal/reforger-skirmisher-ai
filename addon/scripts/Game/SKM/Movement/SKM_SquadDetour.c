//! 個別に移動している兵士が、どれだけの間、同じ所にいるか
class SKM_StillWatch
{
	AIActionBase m_Action;
	vector m_vPos;
	float m_fSinceMs;
	float m_fSeenMs;
	float m_fNextSearchMs;

	//------------------------------------------------------------------------------------------------
	void Restart(AIActionBase action, vector pos, float nowMs)
	{
		m_Action = action;
		m_vPos = pos;
		m_fSinceMs = nowMs;
	}
}

//! 個別の移動の途中で、塀などに突き当たって動けなくなった兵士に気づき、回り込ませる。分隊ごとに1つ持つ。
//!
//! 本体では、車両を降りた後の兵士などが、個別の移動でだけ、道筋を作れなくなることがある。その兵士は、目的地へまっすぐ進み、
//! 間に塀があると、突き当たったまま動かない。歩ける場所のデータは塀を正しく除いていて、ほかの兵士は同じ所から回り込める。
//! 行動のやり直し、AI の入れ直し、分隊への入れ直しなどでは、直らなかった (1.9.0.37 と 1.9.0.42、2026-12-27、専用サーバー)。
//! 平時の分隊でも起きるので、段階によらず見る。重いのは探すときだけで、止まった兵士がいなければ、探さない。
//! 起きる条件を確かめきれていないので、起きないようにするのではなく、止まったことに気づいて、曲がり角を経由させる
class SKM_SquadDetour
{
	protected static const float UPDATE_INTERVAL_MS = 1000;
	// 道筋の計算や、味方を避けるための、短い足踏みを数えない
	protected static const float STILL_MS = 4000;
	// 突き当たった兵士は、塀に沿って、少しずつ滑る (4秒に 1 m ほど。1.9.0.42、2026-12-27)。伏せて這う兵士は、平らな所で、4秒に 2 m ほど
	protected static const float STILL_M = 1.5;
	// 目的地のすぐそばでは、着いて止まっているのと見分けられない
	protected static const float ARRIVED_MARGIN_M = 1.5;
	// 休止していた兵士や、意識のなかった兵士は、見直しから外れていた。その間、同じ所にいたことを、止まったと数えない
	protected static const float UNSEEN_MS = 2500;
	// 見つからなかったときと、回り込んでもまた止まったときに、すぐに探し直さない
	protected static const float SEARCH_INTERVAL_MS = 10000;

	protected float m_fNextUpdateMs;
	// すべての分隊で合わせて、1フレームに1人だけ探す
	protected static float s_fSearchedAtMs = -1;

	//------------------------------------------------------------------------------------------------
	//! 本体が、分隊の行動を選び直すたびに呼ぶ (1秒に数回)
	void Update(notnull SCR_AIGroupUtilityComponent utility, float nowMs)
	{
		if (nowMs < m_fNextUpdateMs || !Replication.IsServer() || !SKM_Settings.Get().m_bMovement)
			return;

		m_fNextUpdateMs = nowMs + UPDATE_INTERVAL_MS;
		bool searched = false;
		foreach (SCR_AIInfoComponent info : utility.m_aInfoComponents)
		{
			SCR_ChimeraAIAgent soldier = SKM_SquadAlertSensors.GetActiveAgent(info);
			// 探すのは重いので、1回の見直しで1人だけにする。残りの兵士も、止まっている時間は数え続ける。
			// 見ない回があると、UNSEEN_MS を超えて、数え直しになる
			if (soldier && IsBlocked(soldier, info, nowMs) && !searched)
				searched = StartDetour(soldier, nowMs);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 隊形の移動、待機、命令で止まっている兵士は、個別の移動の行動をしていないので、入らない
	protected bool IsBlocked(notnull SCR_ChimeraAIAgent soldier, notnull SCR_AIInfoComponent info, float nowMs)
	{
		SCR_AIMoveIndividuallyBehavior move = SCR_AIMoveIndividuallyBehavior.Cast(soldier.m_UtilityComponent.GetCurrentAction());
		if (!move)
		{
			if (soldier.m_SKM_StillWatch)
				soldier.m_SKM_StillWatch.m_Action = null;

			return false;
		}

		ChimeraCharacter body = ChimeraCharacter.Cast(soldier.GetControlledEntity());
		if (!body)
			return false;

		if (!soldier.m_SKM_StillWatch)
			soldier.m_SKM_StillWatch = new SKM_StillWatch();

		SKM_StillWatch watch = soldier.m_SKM_StillWatch;
		vector pos = body.GetOrigin();
		bool unseen = nowMs - watch.m_fSeenMs > UNSEEN_MS;
		watch.m_fSeenMs = nowMs;
		if (unseen || watch.m_Action != move || vector.DistanceSq(pos, watch.m_vPos) > STILL_M * STILL_M || !CanWalk(body, info) || HasArrived(move, pos))
		{
			watch.Restart(move, pos, nowMs);
			return false;
		}

		if (nowMs - watch.m_fSinceMs < STILL_MS)
			return false;

		// 進めない回り道をやめるのは、探す処理を伴わないので、間隔を空けない
		return nowMs >= watch.m_fNextSearchMs || SKM_DetourBehavior.Cast(move);
	}

	//------------------------------------------------------------------------------------------------
	protected bool CanWalk(notnull ChimeraCharacter body, notnull SCR_AIInfoComponent info)
	{
		if (info.HasUnitState(EUnitState.IN_VEHICLE) || SCR_PossessingManagerComponent.GetPlayerIdFromControlledEntity(body) > 0)
			return false;

		CharacterControllerComponent controller = body.GetCharacterController();
		return controller && !controller.IsClimbing();
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasArrived(notnull SCR_AIMoveIndividuallyBehavior move, vector pos)
	{
		// 回り道は、着けば終わる。曲がり角のすぐ手前で突き当たったのを、着いたと見ると、いつまでもやめない
		if (SKM_DetourBehavior.Cast(move))
			return false;

		return vector.DistanceXZ(pos, GetDestination(move)) <= move.m_Radius.m_Value + ARRIVED_MARGIN_M;
	}

	//------------------------------------------------------------------------------------------------
	protected vector GetDestination(notnull SCR_AIMoveIndividuallyBehavior move)
	{
		if (move.m_Entity.m_Value)
			return move.m_Entity.m_Value.GetOrigin();

		return move.m_vPosition.m_Value;
	}

	//------------------------------------------------------------------------------------------------
	//! \return 曲がり角を探したか
	protected bool StartDetour(notnull SCR_ChimeraAIAgent soldier, float nowMs)
	{
		SKM_StillWatch watch = soldier.m_SKM_StillWatch;
		SCR_AIMoveIndividuallyBehavior move = SCR_AIMoveIndividuallyBehavior.Cast(watch.m_Action);
		// 曲がり角へ行く途中で止まったら、その回り道をやめる。元の行動に戻り、また止まれば、そこから探し直す
		if (SKM_DetourBehavior.Cast(move))
		{
			move.Fail();
			return false;
		}

		if (s_fSearchedAtMs == nowMs)
			return false;

		s_fSearchedAtMs = nowMs;
		watch.m_fNextSearchMs = nowMs + SEARCH_INTERVAL_MS;
		AIPathfindingComponent pathfinding = AIPathfindingComponent.Cast(soldier.GetControlledEntity().FindComponent(AIPathfindingComponent));
		if (!pathfinding)
			return false;

		int startTick = System.GetTickCount();
		// 塀に沿って滑っているので、止まったと見始めた位置からは、ずれている
		vector from = soldier.GetControlledEntity().GetOrigin();
		vector destination = GetDestination(move);
		SKM_DetourSearch search = new SKM_DetourSearch(pathfinding);
		// まっすぐ行けるのに止まっているなら、塀などに突き当たったのではない。曲がり角を経由させても変わらない
		if (search.IsWayClear(from, destination))
			return false;

		array<vector> corners = {};
		bool found = search.Find(from, destination, corners);
		if (found)
			SKM_DetourBehavior.Start(soldier.m_UtilityComponent, move, corners);

		SKM_Log.Line(string.Format("DETOUR,found=%1,corners=%2,rays=%3,ms=%4,from=%5,to=%6,soldier=%7", found, corners.Count(), search.GetRays(), System.GetTickCount(startTick), from, destination, soldier));
		return true;
	}
}
