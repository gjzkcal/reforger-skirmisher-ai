//! 交戦の始まりの動きの中を、ケースに見せる
modded class SKM_SquadEngage
{
	//! だれも着かないことにする
	bool m_bSKMT_NeverArrive;
	//! 待つのを終えたときに、撃つ位置に着いていた兵士の数
	int m_iSKMT_AtPost;
	//! 撃つ前に、待たせるかを決めた回数。待たなかったケースで、決める所まで届いたことを確かめる
	int m_iSKMT_Asked;
	//! 初めて決めたときの、知っている敵までの距離 (m)。決めていなければ、-1
	float m_fSKMT_FirstAskedM = -1;
	protected ref array<ref SKM_HidingSpot> m_aSKMT_Unfit = {};
	//! 待つ上限が近づいて、撃つ位置へ出させたときに、まだ移っていた兵士の体
	ref array<IEntity> m_aSKMT_CutBodies = {};

	//------------------------------------------------------------------------------------------------
	override void OnAboutToFire(notnull SCR_AIGroupUtilityComponent utility, float nowMs)
	{
		m_iSKMT_Asked++;
		super.OnAboutToFire(utility, nowMs);
		if (m_iSKMT_Asked > 1)
			return;

		array<SCR_ChimeraAIAgent> soldiers = {};
		GetSoldiers(utility, soldiers);
		m_fSKMT_FirstAskedM = GetNearestEnemyM(utility, soldiers);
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
		if (!steppingOut && m_bSteppingOut)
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
		foreach (SKM_EngagePost post : m_aPosts)
		{
			if (post.IsAtFirePost())
				m_iSKMT_AtPost++;
		}

		super.End(utility, why, nowMs);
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
	//! 動ける兵士の数 (持ち場のない兵士も含む) と、そのうち、隠れている数。割り当てた場所のそばにいるか (交替で見るために出入りしている間も含む)、
	//! 場所がなければ、伏せているか
	void SKMT_CountHidden(notnull SCR_AIGroupUtilityComponent utility, out int alive, out int hidden)
	{
		hidden = 0;
		array<SCR_ChimeraAIAgent> soldiers = {};
		GetSoldiers(utility, soldiers);
		alive = soldiers.Count();
		foreach (SCR_ChimeraAIAgent soldier : soldiers)
		{
			SKM_EngagePost post = FindPost(soldier);
			ChimeraCharacter body = ChimeraCharacter.Cast(soldier.GetControlledEntity());
			if (!post || !body)
				continue;

			if (post.m_Spot && vector.DistanceXZ(body.GetOrigin(), post.m_Spot.m_vPos) <= 5)
				hidden++;
			else if (!post.m_Spot && body.GetCharacterController().GetStance() == ECharacterStance.PRONE)
				hidden++;
		}
	}
}
