//! 交戦の始まりに、分隊がしていること
enum SKM_EEngageMode
{
	NONE = 0,
	PREPARE,	//!< まだ気付かれていない敵を見つけ、撃てる位置に着くまで、撃つのを待っている
	TAKE_COVER	//!< 見えない相手に味方を倒され、全員が隠れて、敵を探している
}

//! 交戦の始まりの動きを、終えた理由。ログと、テストの判定に使う
enum SKM_EEngageEnd
{
	NONE = 0,
	READY,		//!< 全員が、撃つ位置に着いた
	TIME_UP,	//!< 待つ上限が来た
	SHOT_AT,	//!< 撃たれた
	TOO_CLOSE,	//!< 敵が、ごく近くに来た
	NO_SPOT,	//!< 撃てる場所が、近くにない
	NO_ENEMY,	//!< 知っている敵がいなくなった
	ORDER,		//!< 命令があった
	PLAYER_FIRED,	//!< 分隊のプレイヤーが撃った
	ENEMY_FOUND,	//!< 隠れて探していた敵を、見つけた
	QUIET,		//!< 撃たれなくなって、交戦の段階が終わった
	NOT_ALLOWED	//!< 設定が切られた、だれも動けなくなった、など
}

//! 撃ち始めた後、少しの間、その場に留まらせている兵士
class SKM_StandingShooter : Managed
{
	SCR_ChimeraAIAgent m_Soldier;
	ref SKM_HidingSpot m_Spot;
	ref SCR_AICharacterStanceSetting m_Stance;
	ref SKM_HoldSpotBehavior m_Hold;

	//------------------------------------------------------------------------------------------------
	void Release()
	{
		// 消えた兵士の行動には、触れない (SKM_BoundLeg.Clear)
		if (!m_Soldier)
			return;

		if (m_Hold && !m_Hold.HasEnded())
			m_Hold.Complete();

		m_Soldier.m_SKM_fStayUntilMs = 0;
		SCR_AICharacterSettingsComponent settings = SCR_AICharacterSettingsComponent.Cast(m_Soldier.FindComponent(SCR_AICharacterSettingsComponent));
		if (settings && m_Stance)
			settings.RemoveSetting(m_Stance);

		m_Stance = null;
	}
}

//! 敵を見つけたら隠れてから撃ち、見えない相手に撃たれたら隠れて探させる。分隊ごとに1つ持つ。
//! 分隊の撃ち方の指定 (SetCombatMode) は、書き換えない。プレイヤーやシナリオの命令と、同じ所に入るもので、後で戻すときに、
//! 途中で出た命令を消しうるため。実際の撃ち方だけを、待っている間、「撃たない」にする (HoldsFire)
class SKM_SquadEngage
{
	protected static const float UPDATE_INTERVAL_MS = 500;
	// 撃つ位置へ出る動きの上限。待つ時間の上限の中に含める
	protected static const float STEP_OUT_MS = 3000;
	// 歩ける場所のデータの読み込みと、検索の順番を待つ上限
	protected static const float SEARCH_MAX_MS = 4000;
	// 一度待った分隊は、敵を見失って、また見つけても、すぐには待たない。茂みの向こうの敵が見え隠れするたびに待つと、いつまでも撃たない
	protected static const float PREPARE_AGAIN_MS = 60000;
	// 撃ち始めた後、撃つ位置に留まらせる時間。本体の攻撃は、撃つ前に、別の遮蔽物へ走ることから始まる (1.9.0.37、2026-12-25)
	protected static const float STAY_MS = 10000;
	// 倒れたことと、撃たれたことが、これより離れていなければ、撃たれて倒れたとみなす。2つの通知は、別々に届く
	protected static const float SHOT_DOWN_MS = 3000;
	// 分隊が、敵の居場所を知っているとみなす、最後に見てからの時間
	protected static const float SEEN_RECENT_S = 30;
	protected static const float SEES_NOW_S = 2;
	// 見つからない場所を探し直す回数。検索は、分隊ごとに2秒に1回まで
	protected static const int TAKE_TRIES = 8;
	// 隠れたままでは、敵を見つけられない。1人ずつ、順に、少しの間だけ見る。
	// 130 m 先の、歩く兵士を見分けるのに、見え始めてから 3秒ほどかかった (1.9.0.37、2026-12-25 に、専用サーバーで測った)
	protected static const float PEEK_EVERY_MS = 6000;
	protected static const float PEEK_MS = 4500;
	// 何かを見つけた兵士は、敵かどうかを見分けるまで、見続ける。130 m では、さらに 4秒ほどかかった (同じときに測った)
	protected static const float PEEK_MAX_MS = 12000;
	// 見込んだ方向と、後で分かった方向を、同じとみなす差 (約25度) の余弦
	protected static const float SAME_DIRECTION_COS = 0.9;
	// 隠れている間に撃たれた方向が、隠れている相手の方向と、これより違えば (45度)、隠れ直す。遮蔽物は、横からの弾までは防がない
	protected static const float FLANK_DIRECTION_COS = 0.7;
	// 2方向から撃たれているときに、行ったり来たりしないようにする
	protected static const float TURN_AGAIN_MS = 15000;

	protected SKM_EEngageMode m_eMode;
	protected SKM_EEngageEnd m_eLastEnd;
	protected float m_fModeMs;
	protected float m_fNextUpdateMs;
	protected float m_fPrepareAfterMs;
	protected ref array<ref SKM_EngagePost> m_aPosts = {};
	protected ref SKM_Threat m_Threat;
	// 敵の方向の手がかりがなく、進む向きで代えている
	protected bool m_bGuessedThreat;
	protected float m_fTurnAfterMs;
	protected vector m_vCenter;
	protected bool m_bAssigned;
	protected int m_iTakeTries;
	protected bool m_bSteppingOut;
	// 着いていない兵士がいるまま、待つ上限が来た
	protected bool m_bCutShort;
	protected float m_fStepOutMs;
	protected AIWaypoint m_Waypoint;
	// プレイヤーが「自由に撃て」と命じた。既定の値と同じなので、命令されたことを、別に覚える
	protected bool m_bFreeFireOrdered;
	protected float m_fShotAtMs = -SHOT_DOWN_MS * 2;
	protected float m_fDownMs = -SHOT_DOWN_MS * 2;
	protected int m_iPeeker = -1;
	protected bool m_bPeeking;
	protected float m_fPeekMs;
	protected bool m_bPlayerFired;
	protected ref array<ref SKM_StandingShooter> m_aStanding = {};
	protected float m_fStandUntilMs;
	protected ref array<IEntity> m_aListenedPlayers = {};

	//------------------------------------------------------------------------------------------------
	void ~SKM_SquadEngage()
	{
		StopListening();
	}

	//------------------------------------------------------------------------------------------------
	SKM_EEngageMode GetMode()
	{
		return m_eMode;
	}

	//------------------------------------------------------------------------------------------------
	SKM_EEngageEnd GetLastEnd()
	{
		return m_eLastEnd;
	}

	//------------------------------------------------------------------------------------------------
	bool IsActive()
	{
		return m_eMode != SKM_EEngageMode.NONE;
	}

	//------------------------------------------------------------------------------------------------
	//! 撃ってよいと指定された分隊を、今は待たせているか
	bool HoldsFire()
	{
		return m_eMode == SKM_EEngageMode.PREPARE;
	}

	//------------------------------------------------------------------------------------------------
	//! 見えない相手から、選んだ場所に隠れているか。身を出して見ている間は、数えない
	bool IsHiding(notnull SCR_ChimeraAIAgent soldier)
	{
		if (m_eMode != SKM_EEngageMode.TAKE_COVER)
			return false;

		SKM_EngagePost post = FindPost(soldier);
		if (!post || !post.m_Spot || !post.HasArrived())
			return false;

		return !m_bPeeking || m_aPosts[m_iPeeker] != post;
	}

	//------------------------------------------------------------------------------------------------
	//! 本体が、分隊の行動を選び直すたびに呼ぶ (1秒に数回)
	//! \return 今の移動を、最初から組み立て直す必要があるか
	bool Update(notnull SCR_AIGroupUtilityComponent utility, SCR_AIActionBase activity, bool starting, float nowMs)
	{
		if (nowMs < m_fNextUpdateMs || !Replication.IsServer())
			return false;

		m_fNextUpdateMs = nowMs + UPDATE_INTERVAL_MS;
		if (!m_aStanding.IsEmpty() && (nowMs >= m_fStandUntilMs || IsReordered(utility)))
			ReleaseStanding(utility);

		if (m_eMode == SKM_EEngageMode.PREPARE)
			UpdatePrepare(utility, nowMs);
		else if (m_eMode == SKM_EEngageMode.TAKE_COVER)
			return UpdateCover(utility, activity, starting, nowMs);

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士が、敵を撃つ行動 (制圧射撃を含む) を選んだ。撃つ前に、撃てる位置に着かせるかを決める。
	//! 分隊の知覚は、2秒おきにしか更新されない (1.9.0.37、2026-12-04 に読んで確かめた)。それを待つと、見つけた兵士が、先に撃ち始める
	void OnAboutToFire(notnull SCR_AIGroupUtilityComponent utility, float nowMs)
	{
		if (!MayPrepare(utility, nowMs))
			return;

		array<SCR_ChimeraAIAgent> soldiers = {};
		GetSoldiers(utility, soldiers);
		if (soldiers.IsEmpty() || HasMounted(utility) || !utility.m_Perception)
			return;

		utility.m_Perception.Update();
		vector center = FindMiddle(soldiers);
		SKM_Threat threat = SKM_Threat.FromKnownEnemies(utility, center);
		// 航空機と、車両の中の敵は、分隊の知っている敵に入らない。隠れて待つ相手ではない
		if (!threat || GetNearestEnemyM(utility, soldiers) <= SKM_AlertTuning.s_fFireAtOnceM)
			return;

		Begin(utility, SKM_EEngageMode.PREPARE, threat, center, nowMs);
		foreach (SCR_ChimeraAIAgent soldier : soldiers)
		{
			AddPost(soldier).HoldHere(ECharacterStance.CROUCH, threat.GetEye());
		}

		utility.EvaluateCombatMode();
		ListenToPlayers(utility);
		AssignFirePosts(utility, nowMs);
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊が、敵から撃たれた
	void OnShotAt(notnull SCR_AIGroupUtilityComponent utility, float nowMs)
	{
		m_fShotAtMs = nowMs;
		ReleaseStanding(utility);
		if (m_eMode == SKM_EEngageMode.PREPARE)
			End(utility, SKM_EEngageEnd.SHOT_AT, nowMs);
		else if (m_eMode == SKM_EEngageMode.TAKE_COVER)
			TurnToShooter(utility, nowMs);

		TryTakeCover(utility, nowMs);
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊の兵士が倒れた (意識を失ったか、死んだ)
	void OnSoldierDown(notnull SCR_AIGroupUtilityComponent utility, SCR_ChimeraAIAgent soldier, float nowMs)
	{
		// 意識を失った兵士が、後で死んでも、新しく撃たれて倒れたとは限らない。数えると、命令に従って動き出した分隊が、また隠れる
		if (soldier && soldier.m_SKM_bDown)
			return;

		if (soldier)
			soldier.m_SKM_bDown = true;

		m_fDownMs = nowMs;
		TryTakeCover(utility, nowMs);
	}

	//------------------------------------------------------------------------------------------------
	//! 生きている兵士が、分隊を抜けた。移った先の分隊の命令を、足した行動で妨げない
	void OnSoldierLeft(notnull SCR_AIGroupUtilityComponent utility, SCR_ChimeraAIAgent soldier)
	{
		if (!soldier)
			return;

		foreach (SKM_EngagePost post : m_aPosts)
		{
			if (post.m_Soldier != soldier)
				continue;

			post.Clear();
			post.LeaveSpot();
			// 並びは、交替で見る順番に使っているので、詰めない
			post.m_Soldier = null;
			utility.SKM_GetHidingSpots().Release(soldier);
		}

		foreach (SKM_StandingShooter shooter : m_aStanding)
		{
			if (shooter.m_Soldier != soldier)
				continue;

			shooter.Release();
			shooter.m_Soldier = null;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 撃ち方の命令が出た。待たせている途中なら、命令に従わせる
	void OnCombatModeOrdered(notnull SCR_AIGroupUtilityComponent utility, EAIGroupCombatMode mode, float nowMs)
	{
		m_bFreeFireOrdered = mode == EAIGroupCombatMode.FIRE_AT_WILL && utility.SKM_IsPlayerSquad();
		ReleaseStanding(utility);
		if (m_eMode == SKM_EEngageMode.PREPARE)
			End(utility, SKM_EEngageEnd.ORDER, nowMs);
	}

	//------------------------------------------------------------------------------------------------
	protected bool MayPrepare(notnull SCR_AIGroupUtilityComponent utility, float nowMs)
	{
		if (m_eMode != SKM_EEngageMode.NONE || nowMs < m_fPrepareAfterMs || HasForcedOrder(utility))
			return false;

		if (m_bFreeFireOrdered && utility.SKM_IsPlayerSquad())
			return false;

		if (!IsAllowed(utility) || utility.GetCombatModeExternal() != EAIGroupCombatMode.FIRE_AT_WILL)
			return false;

		SKM_SquadState state = utility.SKM_GetState();
		return state.GetStage() < SKM_EAlertStage.ENGAGED && !state.IsExposed();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsAllowed(notnull SCR_AIGroupUtilityComponent utility)
	{
		return Replication.IsServer() && SKM_Settings.Get().m_bEngagement && utility.m_Owner && utility.IsMilitary();
	}

	//------------------------------------------------------------------------------------------------
	protected void TryTakeCover(notnull SCR_AIGroupUtilityComponent utility, float nowMs)
	{
		if (m_eMode != SKM_EEngageMode.NONE || !IsAllowed(utility) || Math.AbsFloat(m_fShotAtMs - m_fDownMs) > SHOT_DOWN_MS)
			return;

		if (HasMounted(utility) || HasForcedOrder(utility))
			return;

		if (nowMs - Math.Max(m_fShotAtMs, m_fDownMs) > SHOT_DOWN_MS || KnowsEnemyPos(utility))
			return;

		array<SCR_ChimeraAIAgent> soldiers = {};
		GetSoldiers(utility, soldiers);
		if (soldiers.IsEmpty())
			return;

		vector center = FindMiddle(soldiers);
		bool guessed;
		SKM_Threat threat = FindThreat(utility, soldiers, center, guessed);
		if (!threat)
			return;

		Begin(utility, SKM_EEngageMode.TAKE_COVER, threat, center, nowMs);
		m_bGuessedThreat = guessed;
		TakeHidingSpots(utility, soldiers);
	}

	//------------------------------------------------------------------------------------------------
	protected void Begin(notnull SCR_AIGroupUtilityComponent utility, SKM_EEngageMode mode, notnull SKM_Threat threat, vector center, float nowMs)
	{
		m_eMode = mode;
		m_fModeMs = nowMs;
		m_Threat = threat;
		m_vCenter = center;
		m_bAssigned = false;
		m_iTakeTries = 0;
		m_bSteppingOut = false;
		m_bCutShort = false;
		m_bGuessedThreat = false;
		m_fTurnAfterMs = 0;
		m_iPeeker = -1;
		m_bPeeking = false;
		m_fPeekMs = nowMs;
		m_bPlayerFired = false;
		m_Waypoint = utility.m_Owner.GetCurrentWaypoint();
		SKM_Log.Line(string.Format("ENGAGE,%1,squad=%2", typename.EnumToString(SKM_EEngageMode, mode), utility.m_Owner));
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdatePrepare(notnull SCR_AIGroupUtilityComponent utility, float nowMs)
	{
		SKM_EEngageEnd interruption = FindInterruption(utility);
		if (interruption != SKM_EEngageEnd.NONE)
		{
			End(utility, interruption, nowMs);
			return;
		}

		if (!m_bAssigned)
		{
			AssignFirePosts(utility, nowMs);
			if (m_eMode != SKM_EEngageMode.PREPARE)
				return;
		}

		bool moving = !m_bAssigned || IsAnyMoving(utility);
		if (m_bSteppingOut)
		{
			if (!moving && !m_bCutShort)
				End(utility, SKM_EEngageEnd.READY, nowMs);
			else if (!moving || nowMs - m_fStepOutMs >= STEP_OUT_MS)
				End(utility, SKM_EEngageEnd.TIME_UP, nowMs);

			return;
		}

		if (moving && nowMs - m_fModeMs < SKM_AlertTuning.s_iPrepareMaxMs - STEP_OUT_MS)
			return;

		m_bSteppingOut = true;
		m_bCutShort = moving;
		m_fStepOutMs = nowMs;
		foreach (SKM_EngagePost post : m_aPosts)
		{
			if (CanUse(utility, post.m_Soldier))
				post.StepOut(m_Threat.GetEye());
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 待つのをやめる理由。なければ NONE。
	//! 敵が銃を向けているか (BaseTarget.IsEndangering) は、見ない。こちらに気付いていない敵が、歩いてくるだけでも、
	//! 真になった (1.9.0.37、2026-12-25 に、専用サーバーで確かめた)
	protected SKM_EEngageEnd FindInterruption(notnull SCR_AIGroupUtilityComponent utility)
	{
		array<SCR_ChimeraAIAgent> soldiers = {};
		GetSoldiers(utility, soldiers);
		if (!IsAllowed(utility) || soldiers.IsEmpty() || HasMounted(utility))
			return SKM_EEngageEnd.NOT_ALLOWED;

		if (IsReordered(utility))
			return SKM_EEngageEnd.ORDER;

		if (m_bPlayerFired)
			return SKM_EEngageEnd.PLAYER_FIRED;

		float enemyM = GetNearestEnemyM(utility, soldiers);
		if (enemyM == float.MAX)
			return SKM_EEngageEnd.NO_ENEMY;

		if (enemyM <= SKM_AlertTuning.s_fFireAtOnceM)
			return SKM_EEngageEnd.TOO_CLOSE;

		return SKM_EEngageEnd.NONE;
	}

	//------------------------------------------------------------------------------------------------
	//! 撃てる位置を割り当てて、移らせる。足りない兵士は、その場でしゃがんだまま待つ
	protected void AssignFirePosts(notnull SCR_AIGroupUtilityComponent utility, float nowMs)
	{
		SCR_ChimeraAIAgent searcher;
		foreach (SKM_EngagePost candidate : m_aPosts)
		{
			if (CanUse(utility, candidate.m_Soldier))
				searcher = candidate.m_Soldier;
		}

		if (!searcher)
			return;

		bool incomplete;
		int found = utility.SKM_GetHidingSpots().Count(searcher, SKM_EHidePurpose.HIDE_AND_FIRE, m_Threat, m_vCenter, incomplete);
		bool mayWait = nowMs - m_fModeMs < SEARCH_MAX_MS;
		if (mayWait && (found < 0 || (incomplete && found < SKM_SquadBounds.SpotsNeeded(m_aPosts.Count()))))
			return;

		if (found <= 0)
		{
			End(utility, SKM_EEngageEnd.NO_SPOT, nowMs);
			return;
		}

		m_bAssigned = true;
		int taken;
		bool exposed;
		foreach (SKM_EngagePost post : m_aPosts)
		{
			if (!CanUse(utility, post.m_Soldier))
				continue;

			SKM_HidingSpot spot = utility.SKM_GetHidingSpots().Take(post.m_Soldier, SKM_EHidePurpose.HIDE_AND_FIRE, m_Threat, m_vCenter);
			if (!spot)
				continue;

			// 線を何本も引くので、兵士ごとには調べない
			if (taken == 0)
				exposed = SKM_SquadBounds.IsExposed(post.m_Soldier, m_vCenter, spot.m_vPos, m_Threat);

			post.GoHide(spot, m_Threat.GetEye(), exposed);
			taken++;
		}

		if (taken == 0)
		{
			End(utility, SKM_EEngageEnd.NO_SPOT, nowMs);
			return;
		}

		SKM_Log.Line(string.Format("ENGAGE,POSTS,soldiers=%1,spots=%2,squad=%3", m_aPosts.Count(), taken, utility.m_Owner));
	}

	//------------------------------------------------------------------------------------------------
	protected bool UpdateCover(notnull SCR_AIGroupUtilityComponent utility, SCR_AIActionBase activity, bool starting, float nowMs)
	{
		array<SCR_ChimeraAIAgent> soldiers = {};
		GetSoldiers(utility, soldiers);
		if (!IsAllowed(utility) || soldiers.IsEmpty() || HasMounted(utility))
		{
			End(utility, SKM_EEngageEnd.NOT_ALLOWED, nowMs);
			return false;
		}

		// 「撃つな」の分隊は、敵が見えても撃たない。隠れるのをやめると、撃たれながら、元の移動に戻ることになる
		if (SeesEnemy(soldiers) && utility.GetCombatModeActual() != EAIGroupCombatMode.HOLD_FIRE)
		{
			End(utility, SKM_EEngageEnd.ENEMY_FOUND, nowMs);
			return false;
		}

		if (IsReordered(utility))
		{
			End(utility, SKM_EEngageEnd.ORDER, nowMs);
			return false;
		}

		if (utility.SKM_GetState().GetStage() < SKM_EAlertStage.ENGAGED)
		{
			End(utility, SKM_EEngageEnd.QUIET, nowMs);
			// 分隊の道筋は、隠れる前の位置から計算したもの
			return !starting && utility.SKM_GetMovement().CanRestartMove(utility, activity);
		}

		if (m_bGuessedThreat)
			TurnToKnownDirection(utility, soldiers, nowMs);

		// 途中で加わった兵士や、意識を取り戻した兵士は、探す回数を使い切った後でも、立たせておかない
		if (m_iTakeTries < TAKE_TRIES || IsAnyoneUnplaced(soldiers))
			TakeHidingSpots(utility, soldiers);

		foreach (SKM_EngagePost post : m_aPosts)
		{
			if (CanUse(utility, post.m_Soldier))
				post.LetSelfAid();
		}

		UpdatePeek(utility, nowMs);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 隠れた後で、銃声などから敵の方向が分かったら、その方向から隠れ直す
	protected void TurnToKnownDirection(notnull SCR_AIGroupUtilityComponent utility, notnull array<SCR_ChimeraAIAgent> soldiers, float nowMs)
	{
		bool guessed;
		SKM_Threat threat = FindThreat(utility, soldiers, m_vCenter, guessed);
		if (!threat || guessed)
			return;

		m_bGuessedThreat = false;
		bool same = IsToward(m_Threat.GetPos(), threat.GetPos(), SAME_DIRECTION_COS);
		m_Threat = threat;
		// 見込みが合っていれば、動かない。動くと、立って見ている兵士が、敵を見分ける前に隠れてしまう
		if (same)
			return;

		m_fTurnAfterMs = nowMs + TURN_AGAIN_MS;
		LeaveSpots();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsAnyoneUnplaced(notnull array<SCR_ChimeraAIAgent> soldiers)
	{
		foreach (SCR_ChimeraAIAgent soldier : soldiers)
		{
			SKM_EngagePost post = FindPost(soldier);
			if (!post || !post.IsPlaced())
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 隠れている間に、別の方向から撃たれたら、その方向から隠れ直す
	protected void TurnToShooter(notnull SCR_AIGroupUtilityComponent utility, float nowMs)
	{
		vector firePos;
		if (m_bGuessedThreat || nowMs < m_fTurnAfterMs || !utility.SKM_GetState().GetEnemyFirePos(firePos))
			return;

		if (IsToward(m_Threat.GetPos(), firePos, FLANK_DIRECTION_COS))
			return;

		SKM_Threat threat = SKM_Threat.FromDirection(m_vCenter, firePos - m_vCenter);
		if (!threat)
			return;

		m_Threat = threat;
		m_fTurnAfterMs = nowMs + TURN_AGAIN_MS;
		LeaveSpots();
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊から見て、2つの位置が、同じほうにあるか
	protected bool IsToward(vector a, vector b, float minCos)
	{
		vector toA = a - m_vCenter;
		vector toB = b - m_vCenter;
		toA[1] = 0;
		toB[1] = 0;
		return vector.Dot(toA.Normalized(), toB.Normalized()) >= minCos;
	}

	//------------------------------------------------------------------------------------------------
	//! 次の更新で、場所を選び直させる
	protected void LeaveSpots()
	{
		m_iTakeTries = 0;
		m_bPeeking = false;
		foreach (SKM_EngagePost post : m_aPosts)
		{
			post.LeaveSpot();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! まだ場所のない兵士に、隠れる場所を割り当てる。見つかるまでは、その場で伏せる
	protected void TakeHidingSpots(notnull SCR_AIGroupUtilityComponent utility, notnull array<SCR_ChimeraAIAgent> soldiers)
	{
		bool missing;
		foreach (SCR_ChimeraAIAgent soldier : soldiers)
		{
			SKM_EngagePost post = FindPost(soldier);
			if (post && post.m_Spot)
				continue;

			// 立って見られる場所を、先に配る。HIDE の場所は、立っても隠れたままのことがあり、だれも敵を見つけられない
			SKM_HidingSpot spot = utility.SKM_GetHidingSpots().Take(soldier, SKM_EHidePurpose.HIDE_AND_FIRE, m_Threat, m_vCenter);
			if (!spot)
				spot = utility.SKM_GetHidingSpots().Take(soldier, SKM_EHidePurpose.HIDE, m_Threat, m_vCenter);

			if (!post)
				post = AddPost(soldier);

			if (spot)
			{
				post.GoHide(spot, m_Threat.GetEye(), true);
				continue;
			}

			missing = true;
			post.LieDown(m_Threat.GetEye());
		}

		if (missing)
			m_iTakeTries++;
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdatePeek(notnull SCR_AIGroupUtilityComponent utility, float nowMs)
	{
		float peekedMs = nowMs - m_fPeekMs;
		if (m_bPeeking && peekedMs >= PEEK_MS && peekedMs < PEEK_MAX_MS && NoticesSomething(m_aPosts[m_iPeeker].m_Soldier))
			return;

		if (m_bPeeking && peekedMs >= PEEK_MS)
		{
			// 身を出している間は、いちばん撃たれやすい
			if (CanUse(utility, m_aPosts[m_iPeeker].m_Soldier))
				m_aPosts[m_iPeeker].Peek(false);
			else
				// 意識を取り戻したときに、撃つ位置に立ったままにならないよう、場所を選び直させる
				m_aPosts[m_iPeeker].LeaveSpot();

			m_bPeeking = false;
		}

		if (peekedMs < PEEK_EVERY_MS || m_aPosts.IsEmpty())
			return;

		m_fPeekMs = nowMs;
		for (int i = 1; i <= m_aPosts.Count(); i++)
		{
			int index = (m_iPeeker + i) % m_aPosts.Count();
			SKM_EngagePost post = m_aPosts[index];
			if (!post.IsAtFirePost() || !CanUse(utility, post.m_Soldier) || post.IsTreatingSelf())
				continue;

			post.Peek(true);
			m_iPeeker = index;
			m_bPeeking = true;
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士が、敵か味方かをまだ見分けていないものを、今、見ているか
	protected static bool NoticesSomething(SCR_ChimeraAIAgent soldier)
	{
		if (!soldier || !soldier.GetControlledEntity())
			return false;

		PerceptionComponent perception = PerceptionComponent.Cast(soldier.GetControlledEntity().FindComponent(PerceptionComponent));
		if (!perception)
			return false;

		array<BaseTarget> targets = {};
		perception.GetTargetsList(targets, ETargetCategory.DETECTED);
		foreach (BaseTarget target : targets)
		{
			if (target && target.GetTimeSinceSeen() <= SEES_NOW_S)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void End(notnull SCR_AIGroupUtilityComponent utility, SKM_EEngageEnd why, float nowMs)
	{
		SKM_EEngageMode mode = m_eMode;
		m_eMode = SKM_EEngageMode.NONE;
		m_eLastEnd = why;
		StopListening();
		if (mode == SKM_EEngageMode.PREPARE)
			m_fPrepareAfterMs = nowMs + PREPARE_AGAIN_MS;

		// 命令で出た直後に、また撃たれただけで隠れ直すと、その命令に従わなくなる。新しく倒れたときだけにする
		if (mode == SKM_EEngageMode.TAKE_COVER && why == SKM_EEngageEnd.ORDER)
			m_fDownMs = -SHOT_DOWN_MS * 2;

		bool stay = why == SKM_EEngageEnd.READY || why == SKM_EEngageEnd.TIME_UP;
		int posted;
		foreach (SKM_EngagePost post : m_aPosts)
		{
			bool atPost = post.IsAtFirePost();
			if (atPost)
				posted++;

			if (stay && CanUse(utility, post.m_Soldier))
				KeepInPlace(post, atPost, nowMs);
			else
				post.Clear();

			if (post.m_Soldier)
				utility.SKM_GetHidingSpots().Release(post.m_Soldier);
		}

		SKM_Log.Line(string.Format("ENGAGE,END,%1:%2,ms=%3,soldiers=%4,atPost=%5,squad=%6", typename.EnumToString(SKM_EEngageMode, mode), typename.EnumToString(SKM_EEngageEnd, why), nowMs - m_fModeMs, m_aPosts.Count(), posted, utility.m_Owner));
		m_aPosts.Clear();
		m_bPeeking = false;
		m_Threat = null;
		// 待たせるのをやめたことを、次に本体が選び直すまで待たずに、反映する
		if (mode == SKM_EEngageMode.PREPARE)
			utility.EvaluateCombatMode();
	}

	//------------------------------------------------------------------------------------------------
	//! 撃ち始めた後、少しの間、敵が見えていない兵士を、その場で待たせる。撃つ位置に着いた兵士は、撃つ間も、そこに立たせておく。
	//! 射線は、立った高さで選んでいて、本体の攻撃は、しゃがませるので、陰に入って撃てなくなる。
	//! 着いていない兵士は、開けた所にいるかもしれないので、本体の攻撃が遮蔽物へ走るのを、止めない
	protected void KeepInPlace(notnull SKM_EngagePost post, bool atPost, float nowMs)
	{
		m_fStandUntilMs = nowMs + STAY_MS;
		SKM_StandingShooter shooter = new SKM_StandingShooter();
		shooter.m_Soldier = post.m_Soldier;
		shooter.m_Spot = post.m_Spot;
		shooter.m_Hold = post.Linger();
		if (atPost)
			post.m_Soldier.m_SKM_fStayUntilMs = m_fStandUntilMs;

		SCR_AICharacterSettingsComponent settings = SCR_AICharacterSettingsComponent.Cast(post.m_Soldier.FindComponent(SCR_AICharacterSettingsComponent));
		if (atPost && settings)
		{
			shooter.m_Stance = SCR_AICharacterStanceSetting.Create(SCR_EAISettingOrigin.BEHAVIOR, SCR_EAIBehaviorCause.COMBAT, ECharacterStance.STAND);
			settings.AddCharacterSetting(shooter.m_Stance, false);
		}

		m_aStanding.Insert(shooter);
	}

	//------------------------------------------------------------------------------------------------
	protected void ReleaseStanding(notnull SCR_AIGroupUtilityComponent utility)
	{
		foreach (SKM_StandingShooter shooter : m_aStanding)
		{
			shooter.Release();
		}

		m_aStanding.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! 待たせも、隠れさせもしない命令で動いているか。プレイヤーの、強制の命令など、撃たれても足を止めずに進ませるものと、
	//! ウェイポイントで、場所を指定された制圧射撃。制圧射撃の活動を作るのは、本体では、このウェイポイントだけ (1.9.0.37、2026-12-25)
	protected static bool HasForcedOrder(notnull SCR_AIGroupUtilityComponent utility)
	{
		if (utility.HasActionOfType(SCR_AISuppressActivity))
			return true;

		SCR_AIActionBase activity = SCR_AIActionBase.Cast(utility.GetCurrentAction());
		return activity && activity.EvaluatePriorityLevel() > SCR_AIActionBase.PRIORITY_LEVEL_NORMAL;
	}

	//------------------------------------------------------------------------------------------------
	//! プレイヤーの分隊に、新しい移動などの命令が出たか。ほかの分隊では、シナリオがウェイポイントを足しても、続ける。
	//! 「停止」は、数えない。ウェイポイントを外すだけの命令で、進むのをやめることは、隠れたままでも守られる
	protected bool IsReordered(notnull SCR_AIGroupUtilityComponent utility)
	{
		if (HasForcedOrder(utility))
			return true;


		AIWaypoint current = utility.m_Owner.GetCurrentWaypoint();
		return current && current != m_Waypoint && utility.SKM_IsPlayerSquad();
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_EngagePost AddPost(notnull SCR_ChimeraAIAgent soldier)
	{
		SKM_EngagePost post = new SKM_EngagePost(soldier);
		m_aPosts.Insert(post);
		return post;
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_EngagePost FindPost(notnull SCR_ChimeraAIAgent soldier)
	{
		foreach (SKM_EngagePost post : m_aPosts)
		{
			if (post.m_Soldier == soldier)
				return post;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsAnyMoving(notnull SCR_AIGroupUtilityComponent utility)
	{
		foreach (SKM_EngagePost post : m_aPosts)
		{
			if (post.IsMoving() && CanUse(utility, post.m_Soldier))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void GetSoldiers(notnull SCR_AIGroupUtilityComponent utility, notnull array<SCR_ChimeraAIAgent> soldiers)
	{
		foreach (SCR_AIInfoComponent info : utility.m_aInfoComponents)
		{
			SCR_ChimeraAIAgent soldier = SKM_SquadAlertSensors.GetActiveAgent(info);
			if (soldier && CanUse(utility, soldier))
				soldiers.Insert(soldier);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool CanUse(notnull SCR_AIGroupUtilityComponent utility, SCR_ChimeraAIAgent soldier)
	{
		if (!soldier || !SKM_SquadAlertSensors.GetActiveAgent(soldier.m_InfoComponent) || IsMounted(soldier.m_InfoComponent))
			return false;

		if (soldier.GetParentGroup() != utility.m_Owner)
			return false;

		IEntity body = soldier.GetControlledEntity();
		// 死んだことの通知の中では、兵士は、まだ分隊に残っている。もうすぐ消える AI に、行動を足さない
		return body && SCR_AIDamageHandling.IsConscious(body) && !utility.SKM_GetMovement().IsPlayer(body);
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsMounted(notnull SCR_AIInfoComponent info)
	{
		return info.HasUnitState(EUnitState.IN_VEHICLE) || info.HasUnitState(EUnitState.IN_TURRET);
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasMounted(notnull SCR_AIGroupUtilityComponent utility)
	{
		foreach (SCR_AIInfoComponent info : utility.m_aInfoComponents)
		{
			if (info && IsMounted(info))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected static vector FindMiddle(notnull array<SCR_ChimeraAIAgent> soldiers)
	{
		vector sum;
		foreach (SCR_ChimeraAIAgent soldier : soldiers)
		{
			sum = sum + soldier.GetControlledEntity().GetOrigin();
		}

		return sum * (1.0 / soldiers.Count());
	}

	//------------------------------------------------------------------------------------------------
	protected static BaseTarget GetLiveTarget(notnull SCR_ChimeraAIAgent soldier)
	{
		SCR_AICombatComponent combat = soldier.m_UtilityComponent.m_CombatComponent;
		if (!combat || !SKM_Exposure.IsLiveTarget(combat.GetCurrentTarget()))
			return null;

		return combat.GetCurrentTarget();
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士のだれかから、知っている敵までの、いちばん短い距離。知っている敵がいなければ、とても大きい値
	protected float GetNearestEnemyM(notnull SCR_AIGroupUtilityComponent utility, notnull array<SCR_ChimeraAIAgent> soldiers)
	{
		float nearestM = float.MAX;
		foreach (SCR_ChimeraAIAgent soldier : soldiers)
		{
			vector pos = soldier.GetControlledEntity().GetOrigin();
			nearestM = Math.Min(nearestM, SKM_Exposure.GetNearestKnownEnemyM(utility, pos));
			BaseTarget target = GetLiveTarget(soldier);
			if (target)
				nearestM = Math.Min(nearestM, vector.Distance(pos, target.GetLastSeenPosition()));
		}

		return nearestM;
	}

	//------------------------------------------------------------------------------------------------
	protected bool SeesEnemy(notnull array<SCR_ChimeraAIAgent> soldiers)
	{
		foreach (SCR_ChimeraAIAgent soldier : soldiers)
		{
			BaseTarget target = GetLiveTarget(soldier);
			if (target && target.GetTimeSinceSeen() <= SEES_NOW_S)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊が、姿を見た敵の居場所を、まだ知っているか。銃声で知っただけの敵は、数えない。分かるのは、おおよその方向まで
	protected bool KnowsEnemyPos(notnull SCR_AIGroupUtilityComponent utility)
	{
		array<SCR_ChimeraAIAgent> soldiers = {};
		GetSoldiers(utility, soldiers);
		foreach (SCR_ChimeraAIAgent soldier : soldiers)
		{
			BaseTarget target = GetLiveTarget(soldier);
			if (target && target.GetTimeSinceSeen() <= SEEN_RECENT_S)
				return true;
		}

		PerceptionManager manager = GetGame().GetPerceptionManager();
		if (!utility.m_Perception || !manager)
			return false;

		foreach (SCR_AIGroupTargetCluster cluster : utility.m_Perception.m_aTargetClusters)
		{
			if (!cluster)
				continue;

			foreach (SCR_AITargetInfo info : cluster.m_aTargets)
			{
				if (!SKM_Exposure.IsLiveEnemy(info))
					continue;

				if (info.m_SKM_fSeenS >= 0 && manager.GetTime() - info.m_SKM_fSeenS <= SEEN_RECENT_S)
					return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! \param guessed 敵の方向の手がかりがなく、進む向きか、分隊の向いているほうで代えた
	protected SKM_Threat FindThreat(notnull SCR_AIGroupUtilityComponent utility, notnull array<SCR_ChimeraAIAgent> soldiers, vector center, out bool guessed)
	{
		guessed = false;
		SKM_Threat threat = SKM_Threat.FromKnownEnemies(utility, center);
		if (threat)
			return threat;

		vector dangerPos;
		if (utility.SKM_GetState().GetDangerPos(dangerPos))
			threat = SKM_Threat.FromDirection(center, dangerPos - center);

		// 味方が戦っている位置も、手がかりに使う。ただし、この分隊を撃った敵のいるほうとは限らない
		vector firePos;
		guessed = !threat || !utility.SKM_GetState().GetEnemyFirePos(firePos);
		if (threat)
			return threat;

		AIWaypoint waypoint = utility.m_Owner.GetCurrentWaypoint();
		if (waypoint)
			threat = SKM_Threat.FromDirection(center, waypoint.GetOrigin() - center);

		if (!threat)
			threat = SKM_Threat.FromDirection(center, soldiers[0].GetControlledEntity().GetWorldTransformAxis(2));

		return threat;
	}

	//------------------------------------------------------------------------------------------------
	//! 待つ間だけ、分隊のプレイヤーが撃つのを聞く。プレイヤーが撃ち始めたら、AI も撃つ
	protected void ListenToPlayers(notnull SCR_AIGroupUtilityComponent utility)
	{
		if (!utility.SKM_IsPlayerSquad())
			return;

		SCR_AIGroup players = utility.m_Owner;
		if (players.GetMaster())
			players = players.GetMaster();

		foreach (int playerId : players.GetPlayerIDs())
		{
			IEntity body = GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId);
			if (body)
				ListenTo(body);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void ListenTo(notnull IEntity body)
	{
		EventHandlerManagerComponent events = EventHandlerManagerComponent.Cast(body.FindComponent(EventHandlerManagerComponent));
		if (!events)
			return;

		events.RegisterScriptHandler("OnProjectileShot", this, OnPlayerFired);
		m_aListenedPlayers.Insert(body);
	}

	//------------------------------------------------------------------------------------------------
	protected void StopListening()
	{
		foreach (IEntity body : m_aListenedPlayers)
		{
			if (!body)
				continue;

			EventHandlerManagerComponent events = EventHandlerManagerComponent.Cast(body.FindComponent(EventHandlerManagerComponent));
			if (events)
				events.RemoveScriptHandler("OnProjectileShot", this, OnPlayerFired);
		}

		m_aListenedPlayers.Clear();
	}

	//------------------------------------------------------------------------------------------------
	// 次の更新で終える。撃った出来事の処理の中で、その出来事の登録を外さない
	protected void OnPlayerFired(int playerID, BaseWeaponComponent weapon, IEntity entity)
	{
		m_bPlayerFired = true;
		m_fNextUpdateMs = 0;
	}
}
