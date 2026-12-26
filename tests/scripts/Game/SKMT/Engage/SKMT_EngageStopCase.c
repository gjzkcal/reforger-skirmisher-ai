//! 撃つのを待つのをやめる理由と、待たない理由のうち、SKMT_EngageCase にないもの。
//! ENGAGE_NO_SPOT: 撃てる場所がなければ、すぐ撃つ。ENGAGE_ENEMY_GONE: 待つ間に敵がいなくなったら、待つのをやめる。
//! ENGAGE_NEAR_LATER: 待つ間に敵がごく近くに来たら、すぐ撃つ。ENGAGE_SHOT_LATER: 撃ち始めた後に撃たれたら、その場に留まらせるのをやめる。
//! ENGAGE_RETURN_FIRE: 「撃たれたら撃ち返せ」の分隊は、待たせず、撃ち方の命令も変えない。ENGAGE_VEHICLE: 車両の中の敵は、待たずに撃つ。
//! ENGAGE_BOARDED: 待つ間に敵が車両に乗ったら、待つのをやめる。ENGAGE_JOINED: 待つ間に加わった兵士も、歩き回らせず、撃たせない。
//! ENGAGE_HELD_FIRE: 待つ間に、制圧射撃の行動が続いていても、撃たせない。
//! ENGAGE_SLOW_SEARCH: 場所の検索が、ほかの分隊の順番を長く待っても、場所がないとはみなさず、見つかったら移って撃つ。
//! ENGAGE_ENDLESS_SEARCH: 検索が終わらなければ、撃つ位置へ出る時間を残して、待つのをやめる。
//! ENGAGE_LATE_SPOT: 割り当ての途中で、撃つ位置へ出る時間が来たら、出た後には割り当てない。
//! ENGAGE_LATE_SPOT_LOST: そのときに、場所を持つ兵士が気絶していたら、場所がないとみなす。
//! ENGAGE_LOADING: 歩ける場所のデータの読み込みが終わらず、何度探し直しても、見つかっている分は、待つ上限で配る
class SKMT_EngageStopCase : SKMT_EngageCase
{
	protected static const ResourceName VEHICLE = "{259EE7B78C51B624}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469.et";
	protected static const int SEAT_AT_MS = 6000;
	protected static const int SQUAD_AT_MS = 9000;
	protected static const int RETURN_FIRE_WATCH_MS = 15000;
	protected static const int SEARCH_MAX_MS = 4000;
	// 場所のデータを待つ上限 (4秒) と、結果を使い回す時間 (5秒) より長くする
	protected static const int SLOW_SEARCH_MS = 6000;
	// 撃つ位置へ出始める時刻 (上限の3秒前) より前で、場所を待つ上限 (検索の後の4秒) が、それより後に来るようにする
	protected static const int LATE_SEARCH_MS = 9000;
	protected static const int STEP_OUT_MS = 3000;
	// 気絶させた兵士は、すぐ立ち直ることがあるので、撃つ位置へ出る直前にする
	protected static const int FAINT_MS = 11250;
	// 検索が、必ず何フレームにも分かれるようにする
	protected static const int FEW_LINES = 50;
	// 分隊の知っている敵は、2秒おきにしか更新されない
	protected static const int PERCEPTION_MS = 2000;
	protected static const float SUPPRESS_S = 5;
	// 移る行動と、待つ行動に勝ち、必ず選ばれるようにする
	protected static const float SUPPRESS_PRIORITY = 95;

	protected IEntity m_Vehicle;
	protected float m_fSavedCloseM = -1;
	protected bool m_bHeldBeforeHit;
	protected bool m_bHeldAfterHit = true;
	protected SCR_AIGroup m_NewGroup;
	protected SCR_ChimeraAIAgent m_Newcomer;
	protected bool m_bNewcomerHeld;
	protected ref array<ref SCR_AISuppressBehavior> m_aSuppressing = {};
	protected SCR_ChimeraAIAgent m_Fainted;

	//------------------------------------------------------------------------------------------------
	override void Cleanup()
	{
		if (m_fSavedCloseM >= 0)
			SKM_AlertTuning.s_fFireAtOnceM = m_fSavedCloseM;

		DeleteSoldiers(m_NewGroup);
		m_NewGroup = null;
		super.Cleanup();
	}

	//------------------------------------------------------------------------------------------------
	override protected bool Waits()
	{
		return m_sName != "ENGAGE_VEHICLE";
	}

	//------------------------------------------------------------------------------------------------
	override protected bool FiresAfterWait()
	{
		array<string> onlyWaits = {"ENGAGE_ENEMY_GONE", "ENGAGE_BOARDED", "ENGAGE_ENDLESS_SEARCH", "ENGAGE_LATE_SPOT", "ENGAGE_LATE_SPOT_LOST", "ENGAGE_LOADING"};
		return !onlyWaits.Contains(m_sName);
	}

	//------------------------------------------------------------------------------------------------
	// 車両に乗る前の敵を見つけると、待つのが正しい動きになる。乗せてから、分隊を出す
	override protected void SpawnSquad()
	{
		if (m_sName != "ENGAGE_VEHICLE")
		{
			super.SpawnSquad();
			return;
		}

		vector pos = OnGround(m_vSite + m_vDir * ENEMY_TO_M);
		m_Vehicle = SpawnAt(VEHICLE, pos);
		super.SpawnEnemy(ENEMY_TO_M);
		m_Queue.CallLater(SeatEnemies, SEAT_AT_MS);
		m_Queue.CallLater(SpawnSquadLate, SQUAD_AT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void SpawnSquadLate()
	{
		super.SpawnSquad();
	}

	//------------------------------------------------------------------------------------------------
	override protected void SpawnEnemy(float distanceM)
	{
		if (m_sName != "ENGAGE_VEHICLE")
			super.SpawnEnemy(distanceM);
	}

	//------------------------------------------------------------------------------------------------
	protected void SeatEnemies()
	{
		array<AIAgent> agents = {};
		array<BaseCompartmentSlot> slots = {};
		BaseCompartmentManagerComponent seats;
		if (m_Vehicle)
			seats = BaseCompartmentManagerComponent.Cast(m_Vehicle.FindComponent(BaseCompartmentManagerComponent));

		if (!seats || !m_EnemyGroup)
		{
			Fail("no vehicle or enemy");
			return;
		}

		// 気付かせると、降りてしまう
		KeepAwake(m_EnemyGroup);
		BlindEnemy();
		seats.GetCompartments(slots);
		m_EnemyGroup.GetAgents(agents);
		foreach (int i, AIAgent agent : agents)
		{
			ChimeraCharacter body = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (!body)
				continue;

			if (i >= slots.Count() || !body.GetCompartmentAccessComponent().GetInVehicle(m_Vehicle, slots[i], true, -1, ECloseDoorAfterActions.INVALID, false))
				SCR_EntityHelper.DeleteEntityAndChildren(body);
		}
	}

	//------------------------------------------------------------------------------------------------
	override protected void Meet()
	{
		// 前のケースの値が残っていると、制圧射撃を足せなかった回が、合格に見える
		SCR_AIUpdateTargetSuppressionData.s_iSKMT_Held = 0;
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (utility && m_sName == "ENGAGE_NO_SPOT")
			utility.SKM_GetHidingSpots().m_iSKMT_RefuseTakes = int.MAX;

		if (utility && m_sName == "ENGAGE_RETURN_FIRE")
			utility.SetCombatMode(EAIGroupCombatMode.RETURN_FIRE);

		if (m_sName == "ENGAGE_SLOW_SEARCH" || m_sName == "ENGAGE_ENDLESS_SEARCH" || IsLateSpot())
			PauseSearch();

		if (utility && IsLateSpot())
			utility.SKM_GetHidingSpots().m_iSKMT_GiveTakes = 1;

		if (utility && m_sName == "ENGAGE_LOADING")
		{
			utility.SKM_GetHidingSpots().m_bSKMT_Loading = true;
			LimitSearch(FEW_LINES);
		}

		if (m_sName == "ENGAGE_JOINED")
			m_NewGroup = SpawnHoldingFire(GROUP_USSR, OnGround(m_vSite - m_vDir * SIDE_M));

		super.Meet();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsLateSpot()
	{
		return m_sName == "ENGAGE_LATE_SPOT" || m_sName == "ENGAGE_LATE_SPOT_LOST";
	}

	//------------------------------------------------------------------------------------------------
	//! \return ケースを終えたか
	protected bool FollowLateSpot(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadEngage engage)
	{
		if (m_iBeginMs < 0)
			return false;

		if (m_iClock - m_iBeginMs == LATE_SEARCH_MS)
			ResumeSearch();

		// 出始めた後は、割り当てようとすれば、受け取れるようにする
		if (m_sName == "ENGAGE_LATE_SPOT")
		{
			if (engage.m_bSKMT_SteppedOut)
				utility.SKM_GetHidingSpots().m_iSKMT_GiveTakes = -1;

			return false;
		}

		if (engage.IsActive() && m_iClock - m_iBeginMs == FAINT_MS)
		{
			array<SCR_ChimeraAIAgent> placed = {};
			engage.SKMT_GetPlaced(placed);
			SKMT_Log.Line(string.Format("ENGAGESTOP,%1,placed=%2", m_sName, placed.Count()));
			if (placed.Count() != 1)
			{
				EndCase("the only spot was not given");
				return true;
			}

			m_Fainted = placed[0];
			ChimeraCharacter.Cast(m_Fainted.GetControlledEntity()).GetCharacterController().SetUnconscious(true);
		}

		if (m_iEndMs != m_iClock || !m_Fainted || m_Fainted.m_InfoComponent.HasUnitState(EUnitState.UNCONSCIOUS))
			return false;

		SKMT_Log.Line("UNTESTED," + m_sName + ",the soldier woke up before the squad stepped out");
		Finish();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected void StartEvent(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadEngage engage)
	{
		super.StartEvent(utility, engage);
		if (m_sName == "ENGAGE_HELD_FIRE")
		{
			Suppress(utility);
		}
		else if (m_sName == "ENGAGE_ENEMY_GONE")
		{
			DeleteSoldiers(m_EnemyGroup);
		}
		else if (m_sName == "ENGAGE_NEAR_LATER")
		{
			// 敵を動かす代わりに、近いとみなす距離を広げる
			m_fSavedCloseM = SKM_AlertTuning.s_fFireAtOnceM;
			SKM_AlertTuning.s_fFireAtOnceM = ENEMY_FROM_M * 2;
		}
		else if (m_sName == "ENGAGE_BOARDED")
		{
			AIAgent enemy;
			if (m_EnemyGroup)
				enemy = LastSoldier(m_EnemyGroup);

			if (enemy)
				m_Vehicle = SpawnAt(VEHICLE, enemy.GetControlledEntity().GetOrigin());

			SeatEnemies();
		}
		else if (m_sName == "ENGAGE_JOINED" && m_NewGroup)
		{
			m_Newcomer = LastSoldier(m_NewGroup);
			if (!m_Newcomer)
				return;

			m_NewGroup.RemoveAgent(m_Newcomer);
			m_Group.AddAgent(m_Newcomer);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 待ち始める前に選ばれた制圧射撃が続いているのと、同じ形にする。狙って起こせないので、行動を直接足す
	protected void Suppress(notnull SCR_AIGroupUtilityComponent utility)
	{
		foreach (SCR_AIInfoComponent info : utility.m_aInfoComponents)
		{
			SCR_ChimeraAIAgent soldier = SKM_SquadAlertSensors.GetActiveAgent(info);
			if (!soldier)
				continue;

			SCR_AISuppressBehavior suppress = new SCR_AISuppressBehavior(soldier.m_UtilityComponent, null, MakeSuppressionTarget(), SUPPRESS_S, 1);
			suppress.SetPriority(SUPPRESS_PRIORITY);
			soldier.m_UtilityComponent.AddAction(suppress);
			m_aSuppressing.Insert(suppress);
		}

		m_Queue.CallLater(StopSuppressing, SUPPRESS_S * 1000);
	}

	//------------------------------------------------------------------------------------------------
	protected void StopSuppressing()
	{
		foreach (SCR_AISuppressBehavior suppress : m_aSuppressing)
		{
			suppress.Complete();
		}

		m_aSuppressing.Clear();
		SKMT_Log.Line(string.Format("ENGAGESTOP,%1,held=%2,shots=%3", m_sName, SCR_AIUpdateTargetSuppressionData.s_iSKMT_Held, m_iShots));
	}

	//------------------------------------------------------------------------------------------------
	override protected bool OnSampled(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadEngage engage)
	{
		if (m_sName == "ENGAGE_SHOT_LATER" && m_iEndMs >= 0)
		{
			int sinceMs = m_iClock - m_iEndMs;
			if (sinceMs == EVENT_AFTER_MS)
			{
				m_bHeldBeforeHit = engage.KeepsPosts() && engage.SKMT_CountHolds() > 0;
				utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT);
			}
			else if (sinceMs == EVENT_AFTER_MS + TIMING_SLACK_MS)
			{
				// 終わった行動は、本体が次に選び直すときまで、一覧に残る
				m_bHeldAfterHit = engage.KeepsPosts() || engage.SKMT_CountHolds() > 0 || StillStays();
				SKMT_Log.Line(string.Format("ENGAGESTOP,%1,heldBefore=%2,keeps=%3,holds=%4,stillStays=%5", m_sName, m_bHeldBeforeHit, engage.KeepsPosts(), engage.SKMT_CountHolds(), StillStays()));
			}
		}

		if (m_sName == "ENGAGE_SLOW_SEARCH" && m_iBeginMs >= 0 && m_iClock - m_iBeginMs == SLOW_SEARCH_MS)
			ResumeSearch();

		if (IsLateSpot() && FollowLateSpot(utility, engage))
			return true;

		if (m_Newcomer && engage.IsActive() && m_iClock - m_iEventMs == TIMING_SLACK_MS)
		{
			SKM_HoldSpotBehavior hold = SKM_HoldSpotBehavior.Cast(m_Newcomer.m_UtilityComponent.FindActionOfType(SKM_HoldSpotBehavior));
			m_bNewcomerHeld = hold && !hold.HasEnded();
			SKMT_Log.Line(string.Format("ENGAGESTOP,%1,newcomerHeld=%2", m_sName, m_bNewcomerHeld));
		}

		if (m_sName != "ENGAGE_RETURN_FIRE" || m_iFoundMs < 0 || m_iClock - m_iFoundMs < RETURN_FIRE_WATCH_MS)
			return false;

		SKMT_Log.Line(string.Format("ENGAGESTOP,%1,begin=%2,mode=%3,shots=%4,asked=%5", m_sName, m_iBeginMs, utility.GetCombatModeExternal(), m_iShots, engage.m_iSKMT_Asked));
		if (engage.m_iSKMT_Asked == 0)
			EndCase("nobody was about to fire at the enemy");
		else if (m_iBeginMs >= 0 || engage.GetLastEnd() != SKM_EEngageEnd.NONE)
			EndCase("waited although it was ordered only to return fire");
		else if (utility.GetCombatModeExternal() != EAIGroupCombatMode.RETURN_FIRE)
			EndCase("the order to return fire was changed");
		else
			EndCase("");

		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected string JudgeWait(notnull SKM_SquadEngage engage, SKM_EEngageEnd end, int waitMs)
	{
		bool soon = waitMs <= EVENT_AFTER_MS + TIMING_SLACK_MS;
		if (m_sName == "ENGAGE_NO_SPOT" && (end != SKM_EEngageEnd.NO_SPOT || waitMs > SEARCH_MAX_MS + TIMING_SLACK_MS))
			return "kept waiting without any spot";

		// 場所を割り当てる前に、撃たれるなどで終わった回は、何も確かめていない
		if (m_sName == "ENGAGE_SLOW_SEARCH" && (waitMs <= SLOW_SEARCH_MS || engage.m_iSKMT_AtPost == 0))
			return "did not wait for the search, or did not take the posts it found";

		if (m_sName == "ENGAGE_SLOW_SEARCH" && (engage.m_iSKMT_SearchingUpdates == 0 || engage.m_iSKMT_SlowUpdates > 0))
			return "did not come back early while searching";

		int steppingMs = SKM_AlertTuning.s_iPrepareMaxMs - STEP_OUT_MS;
		bool endedAtStep = waitMs >= steppingMs - TIMING_SLACK_MS && waitMs <= steppingMs + TIMING_SLACK_MS;
		if ((m_sName == "ENGAGE_ENDLESS_SEARCH" || m_sName == "ENGAGE_LATE_SPOT_LOST") && (end != SKM_EEngageEnd.NO_SPOT || !endedAtStep))
			return "did not give up when it was time to step out without any spot";

		if (m_sName == "ENGAGE_LATE_SPOT" && (end != SKM_EEngageEnd.TIME_UP || engage.m_fSKMT_AssignedAfterMs >= 0))
			return "gave spots after the squad had stepped out";

		if (m_sName == "ENGAGE_LOADING")
		{
			SKMT_Log.Line(string.Format("ENGAGESTOP,%1,assignedAfter=%2,searches=%3", m_sName, engage.m_fSKMT_AssignedAfterMs, GetUtility(m_Group).SKM_GetHidingSpots().m_iSKMT_FireSearches));
			if (engage.m_fSKMT_AssignedAfterMs < SEARCH_MAX_MS - TIMING_SLACK_MS || engage.m_fSKMT_AssignedAfterMs > SEARCH_MAX_MS + TIMING_SLACK_MS)
				return "did not give the known spots when the time to wait for loading was over";
		}

		if (m_sName == "ENGAGE_ENEMY_GONE" && (end != SKM_EEngageEnd.NO_ENEMY || waitMs > EVENT_AFTER_MS + PERCEPTION_MS + TIMING_SLACK_MS))
			return "kept waiting for an enemy who is gone";

		if (m_sName == "ENGAGE_NEAR_LATER" && (end != SKM_EEngageEnd.TOO_CLOSE || !soon))
			return "kept waiting although the enemy came close";

		if (m_sName == "ENGAGE_BOARDED" && (end != SKM_EEngageEnd.VEHICLE || waitMs > EVENT_AFTER_MS + PERCEPTION_MS + TIMING_SLACK_MS))
			return "kept waiting for an enemy who got into a vehicle";

		if (m_sName == "ENGAGE_HELD_FIRE" && SCR_AIUpdateTargetSuppressionData.s_iSKMT_Held == 0)
			return "nobody was about to suppress while waiting";

		if (m_sName == "ENGAGE_JOINED" && !m_bNewcomerHeld)
			return "a soldier who joined was not told to wait";

		if (m_sName == "ENGAGE_SHOT_LATER" && (!m_bHeldBeforeHit || m_bHeldAfterHit))
			return "was not held before being shot at, or was still held after it";

		return "";
	}
}
