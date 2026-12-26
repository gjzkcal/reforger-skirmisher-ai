//! 見えない相手から隠れている間の、ほかの出来事。
//! ENGAGE_SNIPED_PLAYER: 率いるプレイヤーが倒されたら、隠れる。ENGAGE_SNIPED_PLAYER_FAR: 離れた所で倒されたら、隠れない。ENGAGE_SNIPED_STUCK: 場所に着けない兵士は、その場で伏せ、そこからも交替で見る。
//! ENGAGE_SNIPED_LATE_SPOT: 場所が見つからない兵士は伏せて待ち、後で空いたら、移る。ENGAGE_SNIPED_NEXT: 前からの命令の、次のウェイポイントに進んでも、隠れ続ける。
//! ENGAGE_SNIPED_SLOW_SEARCH: 検索が、ほかの分隊の順番を長く待つ間は、しゃがみ続けずに伏せ、見つかったら、すぐ移る。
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

	protected SCR_ChimeraAIAgent m_Patient;
	protected vector m_vPatientPos;

	//------------------------------------------------------------------------------------------------
	override bool ActsAsPlayerSquad(notnull SCR_AIGroup group)
	{
		return group == m_Group && m_sName == "ENGAGE_SNIPED_NEXT";
	}

	//------------------------------------------------------------------------------------------------
	override void Cleanup()
	{
		SKM_EngagePost.s_bSKMT_NeverArrive = false;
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
		else if (m_sName == "ENGAGE_SNIPED_LATE_SPOT")
			utility.SKM_GetHidingSpots().m_iSKMT_RefuseTakes = int.MAX;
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

			utility.SKM_GetHidingSpots().m_iSKMT_RefuseTakes = 0;
			return;
		}

		int alive, hidden, placed;
		engage.SKMT_CountHidden(utility, alive, hidden, placed);
		if (placed > 0)
			End("");
		else if (m_iClock - m_iSecondMs > LATE_SPOT_MS)
			End("stopped looking for a spot");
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

			ResumeSearch();
			return;
		}

		int alive, hidden, placed;
		engage.SKMT_CountHidden(utility, alive, hidden, placed);
		if (placed > 0)
			End("");
		else if (m_iClock - m_iSecondMs > SOON_MS)
			End("did not take the spots right after they were found");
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
