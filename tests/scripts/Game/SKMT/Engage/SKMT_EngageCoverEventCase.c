//! 見えない相手から隠れている間の、ほかの出来事。
//! ENGAGE_SNIPED_PLAYER: 率いるプレイヤーが倒されたら、隠れる。ENGAGE_SNIPED_PLAYER_FAR: 離れた所で倒されたら、隠れない。ENGAGE_SNIPED_STUCK: 場所に着けない兵士は、その場で伏せ、そこからも交替で見る。
//! ENGAGE_SNIPED_LATE_SPOT: 場所が見つからない兵士は伏せて待ち、後で空いたら、移る。ENGAGE_SNIPED_NEXT: 前からの命令の、次のウェイポイントに進んでも、隠れ続ける。
//! ENGAGE_SNIPED_SLOW_SEARCH: 検索が、ほかの分隊の順番を長く待つ間は、しゃがみ続けずに伏せ、見つかったら、すぐ移る。
//! ENGAGE_SNIPED_LATE_SEARCH: 間を空けて探している分隊も、検索を待ち始めたら、見つかりしだい移る。
//! ENGAGE_SNIPED_HIDE_ONLY: 撃つ位置がない所で、隠れるだけの場所の検索を長く待つ間に、撃つ位置を探し直さない。
//! ENGAGE_SNIPED_BUSY: 撃つ位置が残っていて、配る前の確かめが後回しになっただけなら、隠れるだけの場所に落とさずに待つ。
//! ENGAGE_SNIPED_PEEK_FLANK: 身を出して見ている間に、別のほうから撃たれたら、次の場所の検索を待たずに、しゃがむ。
//! ENGAGE_SNIPED_HEAL: 傷を負った兵士は、隠れたまま、自分の手当てをする。ENGAGE_SNIPED_SEATED: だれかが車両に乗ったら、隠れるのをやめる
class SKMT_EngageCoverEventCase : SKMT_EngageCoverCase
{
	protected static const ResourceName VEHICLE = "{259EE7B78C51B624}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469.et";
	protected static const float PLAYER_BEHIND_M = 20;
	// 倒れたことが分かる距離 (100 m) より、遠くする
	protected static const float PLAYER_FAR_M = 150;
	// 場所のない兵士が探し直す間隔 (5秒) より長くする
	protected static const int LATE_SPOT_MS = 7000;
	// 検索が終わってから、場所を受け取るまで。間を空けて探し直す間隔 (5秒) より、短くする
	protected static const int SOON_MS = 3000;
	protected static const float HEAL_PLACE_M = 2;
	// 検索を待つ間、しゃがんでいる時間 (1秒) の、前と後
	protected static const int CROUCHING_MS = 250;
	protected static const int LYING_MS = 2000;
	protected static const int STOOD_UP_MS = 1500;
	// 立っている兵士が、しゃがみ終えるまで。検索を待つのをやめて伏せるより、前にする
	protected static const int DUCK_MS = 1000;

	protected SCR_ChimeraAIAgent m_Patient;
	protected vector m_vPatientPos;
	protected ChimeraCharacter m_Peeker;
	protected bool m_bSearchPaused;

	//------------------------------------------------------------------------------------------------
	override bool ActsAsPlayerSquad(notnull SCR_AIGroup group)
	{
		return group == m_Group && m_sName == "ENGAGE_SNIPED_NEXT";
	}

	//------------------------------------------------------------------------------------------------
	override void Cleanup()
	{
		SKM_EngagePost.s_bSKMT_NeverArrive = false;
		SKM_HidingSpotSearch.s_bSKMT_NoFirePos = false;
		super.Cleanup();
	}

	//------------------------------------------------------------------------------------------------
	override protected void Meet()
	{
		super.Meet();
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (m_bEnded || !utility)
			return;

		if (m_sName == "ENGAGE_SNIPED_STUCK")
			SKM_EngagePost.s_bSKMT_NeverArrive = true;
		else if (m_sName == "ENGAGE_SNIPED_SLOW_SEARCH")
			PauseSearch();
		else if (m_sName == "ENGAGE_SNIPED_LATE_SPOT" || m_sName == "ENGAGE_SNIPED_LATE_SEARCH")
			utility.SKM_GetHidingSpots().m_bSKMT_NoSpots = true;
		else if (m_sName == "ENGAGE_SNIPED_BUSY")
			utility.SKM_GetHidingSpots().m_iSKMT_RefuseTakes = int.MAX;
		else if (m_sName == "ENGAGE_SNIPED_HIDE_ONLY")
			RefuseFirePosts(utility);
		else if (m_sName == "ENGAGE_SNIPED_HEAL")
			SKM_AlertTuning.s_iEngagedHoldMs = SEARCH_HOLD_MS;
		else if (m_sName == "ENGAGE_SNIPED_NEXT")
			m_Group.AddWaypoint(AIWaypoint.Cast(SpawnAt(WP_MOVE, OnGround(m_vSite + m_vDir * (GOAL_M + 10)))));
		else if (m_sName == "ENGAGE_SNIPED_PLAYER")
			SpawnPlayerSquad(PLAYER_BEHIND_M);
		else if (m_sName == "ENGAGE_SNIPED_PLAYER_FAR")
			SpawnPlayerSquad(PLAYER_FAR_M);
	}

	//------------------------------------------------------------------------------------------------
	protected void RefuseFirePosts(notnull SCR_AIGroupUtilityComponent utility)
	{
		SKM_HidingSpotSearch.s_bSKMT_NoFirePos = true;
		utility.SKM_GetHidingSpots().m_bSKMT_PauseAtHide = true;
	}

	//------------------------------------------------------------------------------------------------
	//! 検索を待つ間は、初めはしゃがみ、長引いたら伏せるか
	override protected void Sample()
	{
		super.Sample();
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (m_bEnded || !utility || m_sName != "ENGAGE_SNIPED_SLOW_SEARCH" || m_iBeginMs < 0)
			return;

		int sinceMs = m_iClock - m_iBeginMs;
		if (sinceMs != CROUCHING_MS && sinceMs != LYING_MS)
			return;

		int alive, hidden, placed;
		SKM_SquadEngage engage = utility.SKM_GetEngage();
		engage.SKMT_CountHidden(utility, alive, hidden, placed);
		int lying = engage.SKMT_CountLying();
		SKMT_Log.Line(string.Format("ENGAGECOVER,%1,waited=%2,lying=%3,alive=%4", m_sName, sinceMs, lying, alive));
		if (sinceMs == CROUCHING_MS && lying > 0)
			End("lay down before the search had time to end");
		else if (sinceMs == LYING_MS && lying < alive)
			End("kept crouching while the search waited for its turn");
	}

	//------------------------------------------------------------------------------------------------
	//! プレイヤーの分隊の代わり。プレイヤーが率いる AI は、プレイヤーの分隊の、子の分隊に入る
	protected void SpawnPlayerSquad(float behindM)
	{
		m_NewGroup = SpawnHoldingFire(GROUP_USSR, OnGround(m_vSite - m_vDir * behindM));
		if (m_NewGroup)
			m_NewGroup.SetSlave(m_Group);
	}

	//------------------------------------------------------------------------------------------------
	override protected SCR_ChimeraAIAgent GetFirstVictim()
	{
		if (m_sName.StartsWith("ENGAGE_SNIPED_PLAYER") && m_NewGroup)
			return LastSoldier(m_NewGroup);

		return super.GetFirstVictim();
	}

	//------------------------------------------------------------------------------------------------
	override protected void Follow(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadEngage engage, int sinceMs)
	{
		if (m_sName == "ENGAGE_SNIPED_PLAYER")
			JudgePlayerDown(engage);
		else if (m_sName == "ENGAGE_SNIPED_STUCK")
			FollowStuck(engage);
		else if (m_sName == "ENGAGE_SNIPED_LATE_SPOT")
			FollowLateSpot(utility, engage);
		else if (m_sName == "ENGAGE_SNIPED_SLOW_SEARCH")
			FollowSlowSearch(utility, engage);
		else if (m_sName == "ENGAGE_SNIPED_HIDE_ONLY")
			FollowHideOnly(utility, engage);
		else if (m_sName == "ENGAGE_SNIPED_BUSY")
			FollowBusy(utility, engage);
		else if (m_sName == "ENGAGE_SNIPED_LATE_SEARCH")
			FollowLateSearch(utility, engage);
		else if (m_sName == "ENGAGE_SNIPED_PEEK_FLANK")
			FollowPeekFlank(utility, engage);
		else if (m_sName == "ENGAGE_SNIPED_NEXT")
			FollowNext(engage);
		else if (m_sName == "ENGAGE_SNIPED_HEAL")
			FollowHeal(engage);
		else
			FollowSeated(engage);
	}

	//------------------------------------------------------------------------------------------------
	// 親の分隊に、AI の兵士が直接いるときは、そちらも、ほかの分隊と同じに隠れる
	protected void JudgePlayerDown(notnull SKM_SquadEngage engage)
	{
		SCR_AIGroupUtilityComponent players = GetUtility(m_NewGroup);
		if (!players || players.SKM_GetEngage().GetMode() != SKM_EEngageMode.TAKE_COVER)
			End("the AI soldiers in the squad of the player did not hide");
		else if (!engage.IsActive())
			End("came out too early");
		else
			End("");
	}

	//------------------------------------------------------------------------------------------------
	override protected bool MustNotHide()
	{
		return m_sName == "ENGAGE_SNIPED_PLAYER_FAR";
	}

	//------------------------------------------------------------------------------------------------
	override protected void JudgeNotHiding(notnull SCR_AIGroupUtilityComponent utility)
	{
		SCR_AIGroupUtilityComponent players = GetUtility(m_NewGroup);
		if (m_iBeginMs >= 0 || utility.SKM_GetEngage().GetLastEnd() != SKM_EEngageEnd.NONE)
			End("took cover although the player was far away");
		else if (!players || players.SKM_GetState().GetStage() != SKM_EAlertStage.ENGAGED)
			End("the squad of the player did not notice that it was shot at");
		else
			End("");
	}

	//------------------------------------------------------------------------------------------------
	protected void FollowStuck(notnull SKM_SquadEngage engage)
	{
		if (m_iPlaced > 0)
			End("a soldier who cannot arrive kept the spot");
		else if (!engage.IsActive())
			End("nobody looked for the enemy");
		else if (m_iPeeks > 0)
			End("");
	}

	//------------------------------------------------------------------------------------------------
	protected void FollowLateSpot(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadEngage engage)
	{
		if (m_iSecondMs < 0)
		{
			m_iSecondMs = m_iClock;
			if (m_iPlaced > 0)
				End("a spot was given although it was refused");

			utility.SKM_GetHidingSpots().m_bSKMT_NoSpots = false;
			return;
		}

		JudgeTaken(utility, engage, LATE_SPOT_MS, "stopped looking for a spot");
	}

	//------------------------------------------------------------------------------------------------
	//! 2つ目の出来事から maxMs のうちに、だれかが場所を受け取れば、合格
	protected void JudgeTaken(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadEngage engage, int maxMs, string problem)
	{
		int alive, hidden, placed;
		engage.SKMT_CountHidden(utility, alive, hidden, placed);
		if (placed > 0)
			End("");
		else if (m_iClock - m_iSecondMs > maxMs)
			End(problem);
	}

	//------------------------------------------------------------------------------------------------
	//! ここに来る前に、場所のない全員が伏せているのを、確かめ終えている (WasHidden)
	protected void FollowSlowSearch(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadEngage engage)
	{
		if (m_iSecondMs < 0)
		{
			m_iSecondMs = m_iClock;
			if (m_iPlaced > 0 || !utility.SKM_GetHidingSpots().IsSearching())
				End("the search did not wait for its turn");
			else if (engage.m_iSKMT_SearchingUpdates == 0 || engage.m_iSKMT_SlowUpdates > 0)
				End("did not come back early while searching");

			ResumeSearch();
			return;
		}

		JudgeTaken(utility, engage, SOON_MS, "did not take the spots right after they were found");
	}

	//------------------------------------------------------------------------------------------------
	//! ここに来るまでに、撃つ位置の検索の結果を使い回す時間 (5秒) より、長く待っている
	protected void FollowHideOnly(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadEngage engage)
	{
		SKM_SquadHidingSpots spots = utility.SKM_GetHidingSpots();
		if (m_iSecondMs < 0)
		{
			m_iSecondMs = m_iClock;
			SKMT_Log.Line(string.Format("ENGAGECOVER,%1,placed=%2,fireSearches=%3,hideSearches=%4", m_sName, m_iPlaced, spots.m_iSKMT_FireSearches, spots.m_iSKMT_HideSearches));
			if (m_iPlaced > 0 || !spots.IsSearchingFor(SKM_EHidePurpose.HIDE))
				End("the search for a place only to hide did not wait for its turn");
			else if (spots.m_iSKMT_FireSearches != 1)
				End("searched for firing posts again while waiting for a place to hide");

			spots.m_bSKMT_PauseAtHide = false;
			ResumeSearch();
			return;
		}

		JudgeTaken(utility, engage, SOON_MS, "did not take the spots right after they were found");
	}

	//------------------------------------------------------------------------------------------------
	protected void FollowBusy(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadEngage engage)
	{
		SKM_SquadHidingSpots spots = utility.SKM_GetHidingSpots();
		if (m_iSecondMs < 0)
		{
			m_iSecondMs = m_iClock;
			SKMT_Log.Line(string.Format("ENGAGECOVER,%1,placed=%2,fireSearches=%3,hideSearches=%4", m_sName, m_iPlaced, spots.m_iSKMT_FireSearches, spots.m_iSKMT_HideSearches));
			if (m_iPlaced > 0 || spots.m_iSKMT_FireSearches == 0)
				End("the squad did not wait for a firing post");
			else if (spots.m_iSKMT_HideSearches > 0)
				End("gave up a firing post that was only busy");

			spots.m_iSKMT_RefuseTakes = 0;
			return;
		}

		JudgeTaken(utility, engage, SOON_MS, "did not take the spots right after they could be checked");
	}

	//------------------------------------------------------------------------------------------------
	protected void FollowLateSearch(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadEngage engage)
	{
		SKM_SquadHidingSpots spots = utility.SKM_GetHidingSpots();
		if (!m_bSearchPaused)
		{
			// 続けて割り当て直している間は、間を空けていないので、確かめたことにならない
			if (!engage.SKMT_TakesSlowly())
				return;

			m_bSearchPaused = true;
			spots.m_bSKMT_NoSpots = false;
			spots.SKMT_DropResults();
			PauseSearch();
			return;
		}

		if (m_iSecondMs < 0)
		{
			if (!spots.IsSearching())
				return;

			m_iSecondMs = m_iClock;
			ResumeSearch();
			return;
		}

		JudgeTaken(utility, engage, SOON_MS, "did not take the spots right after they were found");
	}

	//------------------------------------------------------------------------------------------------
	protected void FollowPeekFlank(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadEngage engage)
	{
		if (m_iSecondMs < 0)
		{
			SCR_ChimeraAIAgent peeker = engage.SKMT_GetPeeker();
			if (!peeker || m_iPeekMs < STOOD_UP_MS)
				return;

			m_Peeker = ChimeraCharacter.Cast(peeker.GetControlledEntity());
			if (!m_Peeker || m_Peeker.GetCharacterController().GetStance() != ECharacterStance.STAND)
				return;

			m_iSecondMs = m_iClock;
			PauseSearch();
			utility.SKM_GetState().SetDangerPos(m_vSite - FirstDir() * 300);
			utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT);
			if (engage.SKMT_IsPeeking())
				End("the squad did not turn to the new direction");

			return;
		}

		if (!m_Peeker)
		{
			End("the soldier who looked out is gone");
			return;
		}

		ECharacterStance stance = m_Peeker.GetCharacterController().GetStance();
		SKMT_Log.Line(string.Format("ENGAGECOVER,%1,after=%2,stance=%3,searching=%4", m_sName, m_iClock - m_iSecondMs, stance, utility.SKM_GetHidingSpots().IsSearching()));
		if (stance != ECharacterStance.STAND)
			End("");
		else if (m_iClock - m_iSecondMs >= DUCK_MS)
			End("kept standing while the search waited for its turn");
	}

	//------------------------------------------------------------------------------------------------
	protected void FollowNext(notnull SKM_SquadEngage engage)
	{
		if (m_iSecondMs < 0)
		{
			m_iSecondMs = m_iClock;
			m_Group.RemoveWaypoint(m_Goal);
			return;
		}

		if (m_iClock - m_iSecondMs < OBEY_MS)
			return;

		if (!m_Group.GetCurrentWaypoint() || m_Group.GetCurrentWaypoint() == m_Goal)
			End("the squad did not go on to the next waypoint");
		else if (!engage.IsActive())
			End("came out although no new order was given");
		else
			End("");
	}

	//------------------------------------------------------------------------------------------------
	protected void FollowHeal(notnull SKM_SquadEngage engage)
	{
		if (m_iSecondMs < 0)
		{
			array<AIAgent> agents = {};
			m_Group.GetAgents(agents);
			foreach (AIAgent agent : agents)
			{
				SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(agent);
				if (soldier && engage.IsHiding(soldier))
					m_Patient = soldier;
			}

			if (!m_Patient)
				return;

			m_iSecondMs = m_iClock;
			m_vPatientPos = m_Patient.GetControlledEntity().GetOrigin();
			SCR_CharacterDamageManagerComponent damage = SCR_CharacterDamageManagerComponent.Cast(m_Patient.GetControlledEntity().FindComponent(SCR_CharacterDamageManagerComponent));
			// 本体が、出血が速いとき (気絶まで30秒未満) に、手当てを優先するのとは、別の経路を見る
			damage.AddParticularBleeding("Chest", ECharacterDamageState.WOUNDED, 0.9);
			return;
		}

		if (!m_Patient || !engage.IsActive())
		{
			End("came out before the wound was treated");
			return;
		}

		SCR_AIHealBehavior heal = SCR_AIHealBehavior.Cast(m_Patient.m_UtilityComponent.GetCurrentAction());
		if (!heal)
			return;

		float awayM = vector.DistanceXZ(m_Patient.GetControlledEntity().GetOrigin(), m_vPatientPos);
		SKMT_Log.Line(string.Format("ENGAGECOVER,%1,after=%2,awayM=%3,priority=%4,bleedS=%5", m_sName, m_iClock - m_iSecondMs, awayM, heal.Evaluate(), m_Patient.m_InfoComponent.GetBleedTimeToUnconscious()));
		if (awayM > HEAL_PLACE_M)
			End("left the hiding spot to treat the wound");
		else
			End("");
	}

	//------------------------------------------------------------------------------------------------
	protected void FollowSeated(notnull SKM_SquadEngage engage)
	{
		if (m_iSecondMs < 0)
		{
			m_iSecondMs = m_iClock;
			SCR_ChimeraAIAgent driver = LastSoldier(m_Group);
			IEntity vehicle = SpawnAt(VEHICLE, OnGround(m_vSite - m_vDir * PLAYER_BEHIND_M));
			if (!driver || !vehicle || !SeatDriver(vehicle, driver.GetControlledEntity()))
				End("could not seat a soldier");

			return;
		}

		if (m_iClock - m_iSecondMs < OBEY_MS)
			return;

		bool held;
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(agent);
			if (soldier && soldier.m_UtilityComponent.FindActionOfType(SKM_HoldSpotBehavior))
				held = true;
		}

		if (engage.IsActive() || engage.GetLastEnd() != SKM_EEngageEnd.NOT_ALLOWED)
			End("kept hiding although a soldier got into a vehicle");
		else if (held)
			End("a soldier is still held");
		else
			End("");
	}
}
