//! 交戦の始まりの動きの中を、ケースに見せる
modded class SKM_SquadEngage
{
	// 着いたとみなす距離 (1 m) に、姿勢を変えたときのずれを足す
	protected static const float SKMT_AT_HIDE_M = 1.5;
	//! だれも着かないことにする
	bool m_bSKMT_NeverArrive;
	//! 待つのを終えたときに、撃つ位置に着いていた兵士の数
	int m_iSKMT_AtPost;
	//! 撃つ前に、待たせるかを決めた回数。待たなかったケースで、決める所まで届いたことを確かめる
	int m_iSKMT_Asked;
	//! 初めて決めたときの、いちばん近い敵の兵士までの、実際の距離 (m)。決めていなければ、-1
	float m_fSKMT_FirstAskedM = -1;
	protected ref array<ref SKM_HidingSpot> m_aSKMT_Unfit = {};
	//! 待つ上限が近づいて、撃つ位置へ出させたときに、まだ移っていた兵士の体
	ref array<IEntity> m_aSKMT_CutBodies = {};
	//! 撃つ位置へ出る段階に入ったか
	bool m_bSKMT_SteppedOut;
	//! 待つのを終えたときに、着いていた兵士の、撃つ位置
	ref array<vector> m_aSKMT_FirePos = {};
	//! 待つのを終えたときに、留まらせるために残した行動
	protected ref array<ref SKM_HoldSpotBehavior> m_aSKMT_Holds = {};
	//! 検索を待っている間の更新の回数と、そのうち、次の更新を早めなかった回数
	int m_iSKMT_SearchingUpdates;
	int m_iSKMT_SlowUpdates;
	//! 待ち始めてから、撃つ位置を割り当て終えるまでの時間。割り当て終えていなければ、-1
	float m_fSKMT_AssignedAfterMs = -1;

	//------------------------------------------------------------------------------------------------
	override bool Update(notnull SCR_AIGroupUtilityComponent utility, SCR_AIActionBase activity, bool starting, float nowMs)
	{
		bool restart = super.Update(utility, activity, starting, nowMs);
		if (!IsActive() || !utility.SKM_GetHidingSpots().IsSearching())
			return restart;

		m_iSKMT_SearchingUpdates++;
		// 時刻の丸めの分
		if (m_fNextUpdateMs > nowMs + SKM_SquadBounds.SEARCHING_INTERVAL_MS + 1)
			m_iSKMT_SlowUpdates++;

		return restart;
	}

	//------------------------------------------------------------------------------------------------
	override protected void AssignFirePosts(notnull SCR_AIGroupUtilityComponent utility, float nowMs)
	{
		super.AssignFirePosts(utility, nowMs);
		if (m_bAssigned && m_fSKMT_AssignedAfterMs < 0)
			m_fSKMT_AssignedAfterMs = nowMs - m_fModeMs;
	}

	//------------------------------------------------------------------------------------------------
	//! 割り当てた場所を持つ兵士
	void SKMT_GetPlaced(notnull array<SCR_ChimeraAIAgent> soldiers)
	{
		foreach (SKM_EngagePost post : m_aPosts)
		{
			if (post.m_Spot && post.m_Soldier)
				soldiers.Insert(post.m_Soldier);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 場所がなく、その場で伏せることにした兵士の数
	int SKMT_CountLying()
	{
		int lying;
		foreach (SKM_EngagePost post : m_aPosts)
		{
			if (post.m_Soldier && !post.m_Spot && post.IsPlaced())
				lying++;
		}

		return lying;
	}

	//------------------------------------------------------------------------------------------------
	//! 続けて割り当て直すのをやめ、間を空けて探しているか
	bool SKMT_TakesSlowly()
	{
		return m_iTakeTries >= TAKE_TRIES;
	}

	//------------------------------------------------------------------------------------------------
	bool SKMT_WasShotAt()
	{
		return m_fShotAtMs >= 0;
	}

	//------------------------------------------------------------------------------------------------
	override void OnAboutToFire(notnull SCR_AIGroupUtilityComponent utility, AIActionBase action, float nowMs)
	{
		m_iSKMT_Asked++;
		super.OnAboutToFire(utility, action, nowMs);
		if (m_iSKMT_Asked > 1)
			return;

		SKMT_Case current = SKMT_Runner.GetCurrentCase();
		if (!current)
			return;

		// Mod の測り方 (GetNearestEnemyM) は使わない。それが壊れたときに、失敗を「近すぎた回」と取り違える
		array<SCR_ChimeraAIAgent> soldiers = {};
		GetSoldiers(utility, soldiers);
		m_fSKMT_FirstAskedM = float.MAX;
		foreach (SCR_ChimeraAIAgent soldier : soldiers)
		{
			m_fSKMT_FirstAskedM = Math.Min(m_fSKMT_FirstAskedM, current.NearestEnemySoldierM(soldier.GetControlledEntity().GetOrigin()));
		}
	}

	//------------------------------------------------------------------------------------------------
	override protected void UpdatePrepare(notnull SCR_AIGroupUtilityComponent utility, float nowMs)
	{
		bool steppingOut = m_bSteppingOut;
		array<IEntity> moving = {};
		foreach (SKM_EngagePost post : m_aPosts)
		{
			if (post.m_Soldier && post.IsMoving())
				moving.Insert(post.m_Soldier.GetControlledEntity());
		}

		super.UpdatePrepare(utility, nowMs);
		if (steppingOut || !m_bSteppingOut)
			return;

		m_bSKMT_SteppedOut = true;
		m_aSKMT_CutBodies.Copy(moving);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool IsAnyMoving(notnull SCR_AIGroupUtilityComponent utility)
	{
		return m_bSKMT_NeverArrive || super.IsAnyMoving(utility);
	}

	//------------------------------------------------------------------------------------------------
	override protected void End(notnull SCR_AIGroupUtilityComponent utility, SKM_EEngageEnd why, float nowMs)
	{
		m_iSKMT_AtPost = 0;
		m_aSKMT_FirePos.Clear();
		m_aSKMT_Holds.Clear();
		foreach (SKM_EngagePost post : m_aPosts)
		{
			if (!post.IsAtFirePost())
				continue;

			m_iSKMT_AtPost++;
			m_aSKMT_FirePos.Insert(post.m_Spot.m_vFirePos);
		}

		super.End(utility, why, nowMs);
		foreach (SKM_StandingShooter shooter : m_aStanding)
		{
			if (shooter.m_Hold)
				m_aSKMT_Holds.Insert(shooter.m_Hold);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 留まらせるために残した行動のうち、まだ終わっていないものの数
	int SKMT_CountHolds()
	{
		int left;
		foreach (SKM_HoldSpotBehavior hold : m_aSKMT_Holds)
		{
			if (!hold.HasEnded())
				left++;
		}

		return left;
	}

	//------------------------------------------------------------------------------------------------
	// 専用サーバーには、プレイヤーがいないので、兵士の1人を聞く。登録と、その解除を通す
	override protected void ListenToPlayers(notnull SCR_AIGroupUtilityComponent utility)
	{
		super.ListenToPlayers(utility);
		array<SCR_ChimeraAIAgent> soldiers = {};
		GetSoldiers(utility, soldiers);
		if (utility.SKM_IsPlayerSquad() && !soldiers.IsEmpty())
			ListenTo(soldiers[0].GetControlledEntity());
	}

	//------------------------------------------------------------------------------------------------
	int SKMT_CountListened()
	{
		return m_aListenedPlayers.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! 専用サーバーには、プレイヤーがいない
	void SKMT_FireAsPlayer()
	{
		OnPlayerFired(1, null, null);
	}

	//------------------------------------------------------------------------------------------------
	bool SKMT_KnowsEnemyPos(notnull SCR_AIGroupUtilityComponent utility)
	{
		return KnowsEnemyPos(utility);
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士のだれかに、今、敵が見えているか
	bool SKMT_SeesEnemyNow(notnull SCR_AIGroupUtilityComponent utility)
	{
		array<SCR_ChimeraAIAgent> soldiers = {};
		GetSoldiers(utility, soldiers);
		foreach (SCR_ChimeraAIAgent soldier : soldiers)
		{
			BaseTarget target = GetLiveTarget(soldier);
			if (target && target.GetTimeSinceSeen() <= 0.5)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	bool SKMT_IsPeeking()
	{
		return m_bPeeking;
	}

	//------------------------------------------------------------------------------------------------
	//! 今、身を出して見ている兵士
	SCR_ChimeraAIAgent SKMT_GetPeeker()
	{
		if (!m_bPeeking || !m_aPosts.IsIndexValid(m_iPeeker))
			return null;

		return m_aPosts[m_iPeeker].m_Soldier;
	}

	//------------------------------------------------------------------------------------------------
	//! 割り当てた場所のうち、敵が threatPos のほうにいると、割り当てた目的に合わなくなるものを、覚える。
	//! まだ合う場所なら、向きが変わっても、兵士は動かさない (SKM_SquadHidingSpots.KeepsSpot)
	//! \return 覚えた数
	int SKMT_RememberUnfitSpots(vector threatPos)
	{
		m_aSKMT_Unfit.Clear();
		SKM_Threat threat = SKM_Threat.FromDirection(m_vCenter, threatPos - m_vCenter);
		if (!threat)
			return 0;

		foreach (SKM_EngagePost post : m_aPosts)
		{
			if (!post.m_Spot || !post.m_Soldier || !post.m_Soldier.GetControlledEntity())
				continue;

			AIPathfindingComponent pathfinding = AIPathfindingComponent.Cast(post.m_Soldier.GetControlledEntity().FindComponent(AIPathfindingComponent));
			SKM_EHidePurpose purpose = SKM_EHidePurpose.HIDE;
			if (post.m_Spot.m_vFirePos != vector.Zero)
				purpose = SKM_EHidePurpose.HIDE_AND_FIRE;

			SKM_HidingSpotSearch search = new SKM_HidingSpotSearch(purpose, threat, m_vCenter, pathfinding);
			// 調べると、場所の姿勢が、調べた条件のものに変わる
			ECharacterStance stance = post.m_Spot.m_eHideStance;
			if (!search.StillFits(post.m_Spot))
				m_aSKMT_Unfit.Insert(post.m_Spot);

			post.m_Spot.m_eHideStance = stance;
		}

		return m_aSKMT_Unfit.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! 覚えた場所のうち、まだ兵士が使っているものの数
	int SKMT_CountUnfitKept()
	{
		int kept;
		foreach (SKM_EngagePost post : m_aPosts)
		{
			if (post.m_Soldier && post.m_Spot && m_aSKMT_Unfit.Contains(post.m_Spot))
				kept++;
		}

		return kept;
	}

	//------------------------------------------------------------------------------------------------
	//! 敵の方向の手がかりがなく、見込みで隠れているか
	bool SKMT_IsGuessing()
	{
		return m_bGuessedThreat;
	}

	//------------------------------------------------------------------------------------------------
	//! 撃ち始めた後、撃つ位置に着いた兵士として、立たせるか、移らせないようにしている兵士の体
	void SKMT_GetStanding(notnull array<IEntity> bodies)
	{
		foreach (SKM_StandingShooter shooter : m_aStanding)
		{
			if (!shooter.m_Soldier || !shooter.m_Soldier.GetControlledEntity())
				continue;

			if (shooter.m_Stance || shooter.m_Soldier.m_SKM_fStayUntilMs > 0)
				bodies.Insert(shooter.m_Soldier.GetControlledEntity());
		}
	}

	//------------------------------------------------------------------------------------------------
	vector SKMT_GetThreatPos()
	{
		if (!m_Threat)
			return vector.Zero;

		return m_Threat.GetPos();
	}

	//------------------------------------------------------------------------------------------------
	//! 動ける兵士の数 (持ち場のない兵士も含む) と、そのうち、隠れている数。割り当てた場所に着いて、そこで隠れられる姿勢でいるか、
	//! 場所がなければ、伏せているか。伏せるのを本体が断る所では、しゃがんでいればよい。順番で、身を出して見ている1人は、隠れている数に入れる
	//! \param[out] placed 場所を割り当てられている数
	void SKMT_CountHidden(notnull SCR_AIGroupUtilityComponent utility, out int alive, out int hidden, out int placed)
	{
		hidden = 0;
		placed = 0;
		array<SCR_ChimeraAIAgent> soldiers = {};
		GetSoldiers(utility, soldiers);
		alive = soldiers.Count();
		foreach (SCR_ChimeraAIAgent soldier : soldiers)
		{
			SKM_EngagePost post = FindPost(soldier);
			ChimeraCharacter body = ChimeraCharacter.Cast(soldier.GetControlledEntity());
			if (!post || !body)
				continue;

			if (post.m_Spot)
				placed++;

			if (soldier == SKMT_GetPeeker())
				hidden++;
			else if (post.m_Spot && post.HasArrived() && vector.DistanceXZ(body.GetOrigin(), post.GetHidePos()) <= SKMT_AT_HIDE_M && SKMT_IsPosed(body.GetCharacterController(), SKM_SquadBounds.HoldStance(post.m_Spot)))
				hidden++;
			else if (!post.m_Spot && SKMT_IsPosed(body.GetCharacterController(), ECharacterStance.PRONE))
				hidden++;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool SKMT_IsPosed(notnull CharacterControllerComponent controller, ECharacterStance wanted)
	{
		ECharacterStance stance = controller.GetStance();
		if (stance == wanted)
			return true;

		return wanted == ECharacterStance.PRONE && stance == ECharacterStance.CROUCH && !controller.CanChangeStance(ECharacterStanceChange.STANCECHANGE_TOPRONE);
	}
}
