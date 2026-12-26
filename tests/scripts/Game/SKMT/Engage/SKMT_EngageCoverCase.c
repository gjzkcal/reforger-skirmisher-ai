//! 姿の見えない敵に味方を倒された分隊が、全員隠れて、撃たずに探すかを見る。
//! ENGAGE_SNIPED: 撃たれなくなって時間がたったら、元の命令に戻る。ENGAGE_SNIPED_AGAIN: 身を出して見ている兵士が倒されても、残りは隠れ続ける。
//! ENGAGE_SNIPED_FLANK: 隠れている間に、反対のほうから撃たれたら、隠れ直す。ENGAGE_SNIPED_GUESSED: 見込みで選んだ方向と違うと分かっても、同じ。
//! ENGAGE_SNIPED_STALE: 前に聞いた銃声の方向は、見込みとして扱う。ENGAGE_SNIPED_LEFT: 分隊を抜けた兵士を、隠れさせ続けない。
//! ENGAGE_SNIPED_REORDERED: プレイヤーの新しい移動の命令に、すぐ従う。ENGAGE_SNIPED_HEARD: 銃声を聞いただけの敵は、居場所を知っているとは数えない。
//! その敵とは別のほうから、今撃たれたら、今のほうから隠れる。
//! ENGAGE_SNIPED_ORDER_SOON: 倒れてすぐに命令に従った分隊は、また撃たれても、気絶した兵士が死んでも、隠れ直さない。別の兵士が倒れたら、隠れる。
//! ENGAGE_SNIPED_REVIVED: 立ち直った兵士が、また倒れたら、隠れる。
//! ENGAGE_SNIPED_KNOWN、_FORCED、_SUPPRESS、_OFF: 敵の居場所を知っている、強制の命令で動いている、制圧射撃を命じられた、設定が切られている分隊は、隠れさせない。
//! ENGAGE_SEARCH: 隠れている間に敵を見つけたら、撃つ。ENGAGE_SEARCH_HOLD: 「撃つな」の分隊は、見つけても、隠れたまま撃たない
class SKMT_EngageCoverCase : SKMT_EngageCase
{
	protected static const float SNIPER_M = 900;
	protected static const int HOLD_MS = 25000;
	// 敵を出してから見つけるまでに、10秒近くかかる。その後も隠れているのを見る
	protected static const int SEARCH_HOLD_MS = 45000;
	protected static const int SNIPE_AT_MS = 6000;
	// 出した直後の分隊には、まだ兵士がいない
	protected static const int HEAR_AT_MS = 3000;
	// 銃声で知った敵を、本体が「見失った」にするまで (10秒) より長くする
	protected static const int SNIPE_HEARD_AT_MS = 18000;
	protected static const int HIDDEN_AFTER_MS = 12000;
	// 見に出た兵士が、隠れる位置へ戻り終えるまで
	protected static const int HIDDEN_SLACK_MS = 3000;
	protected static const int FLANK_AFTER_MS = 17000;
	protected static const int RESUME_MS = 30000;
	protected static const int OBEY_MS = 1500;
	// 隠れている時間 (HOLD_MS) の間に、露呈が解けるように縮める
	protected static const int UNEXPOSE_MS = 8000;
	// 段階が下がるのも、隠れるのをやめるのも、間を空けて調べるので、少し遅れる。測った値で、長くて 1.3秒
	protected static const int LATE_MS = 5000;
	protected static const float GOAL_M = 90;
	protected static const float PROGRESS_M = 15;

	protected AIWaypoint m_Goal;
	protected SCR_AIGroup m_Sniper;
	protected SCR_ChimeraAIAgent m_Leaver;
	protected SCR_AIGroup m_NewGroup;
	protected SCR_ChimeraAIAgent m_Wounded;
	protected float m_fLeftM;
	protected int m_iPeeks;
	protected int m_iPeekMs;
	// 隠れた後に、2つ目の出来事を起こした時刻
	protected int m_iSecondMs = -1;
	protected int m_iSawMs = -1;
	// 全員が隠れているのを、確かめ終えた時刻の組
	protected ref array<int> m_aCheckedMs = {};
	protected int m_iPlaced;
	// 反対のほうから撃たれる前の場所のうち、そのほうの敵には、目的に合わない数
	protected int m_iUnfitBefore;
	protected int m_iSavedUnexposeMs = -1;
	protected bool m_bExposedAtEnd;

	//------------------------------------------------------------------------------------------------
	override bool ActsAsPlayerSquad(notnull SCR_AIGroup group)
	{
		return group == m_Group && (m_sName == "ENGAGE_SNIPED_REORDERED" || KnocksOut());
	}

	//------------------------------------------------------------------------------------------------
	override void Cleanup()
	{
		if (m_iSavedUnexposeMs >= 0)
			SKM_AlertTuning.s_iUnexposeCoverMs = m_iSavedUnexposeMs;

		DeleteSoldiers(m_NewGroup);
		m_NewGroup = null;
		super.Cleanup();
	}

	//------------------------------------------------------------------------------------------------
	//! 初めの1人を、死なせずに、気絶させるケースか
	protected bool KnocksOut()
	{
		return m_sName == "ENGAGE_SNIPED_ORDER_SOON" || m_sName == "ENGAGE_SNIPED_REVIVED";
	}

	//------------------------------------------------------------------------------------------------
	protected bool MustNotHide()
	{
		return m_sName == "ENGAGE_SNIPED_OFF" || m_sName == "ENGAGE_SNIPED_KNOWN" || m_sName == "ENGAGE_SNIPED_FORCED" || m_sName == "ENGAGE_SNIPED_SUPPRESS";
	}

	//------------------------------------------------------------------------------------------------
	override protected void Meet()
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		vector sniperPos;
		if (FindLandPoint(m_vSite, SNIPER_M, sniperPos))
			m_Sniper = SpawnHoldingFire(GROUP_US, sniperPos);

		if (!utility || !m_Sniper)
		{
			Fail("no group");
			return;
		}

		m_ThirdGroup = m_Sniper;
		if (m_sName == "ENGAGE_SNIPED_OFF")
			SKM_Settings.Get().m_bEngagement = false;

		KeepAwake(m_Group);
		WatchShots(m_Group);
		SaveHoldTimes();
		SKM_AlertTuning.s_iEngagedHoldMs = HOLD_MS;
		m_iSavedUnexposeMs = SKM_AlertTuning.s_iUnexposeCoverMs;
		SKM_AlertTuning.s_iUnexposeCoverMs = UNEXPOSE_MS;
		if (m_sName == "ENGAGE_SEARCH_HOLD")
			SKM_AlertTuning.s_iEngagedHoldMs = SEARCH_HOLD_MS;

		if (m_sName == "ENGAGE_SNIPED_KNOWN" || m_sName == "ENGAGE_SEARCH_HOLD")
			utility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);

		if (m_sName == "ENGAGE_SNIPED_KNOWN")
			SpawnEnemy(ENEMY_FROM_M);

		m_Goal = AIWaypoint.Cast(SpawnAt(WP_MOVE, OnGround(m_vSite + m_vDir * GOAL_M)));
		if (!m_Goal)
		{
			Fail("no waypoint");
			return;
		}

		if (m_sName == "ENGAGE_SNIPED_FORCED")
			SCR_AIWaypoint.Cast(m_Goal).SetPriorityLevel(SCR_AIActionBase.PRIORITY_LEVEL_PLAYER);

		m_Group.AddWaypoint(m_Goal);
		if (m_sName == "ENGAGE_SNIPED_STALE")
			utility.SKM_GetState().SetDangerPos(m_vSite + FirstDir() * 300);

		m_Queue.CallLater(Sample, SAMPLE_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	//! 初めに隠れるはずの相手の向き
	protected vector FirstDir()
	{
		if (m_sName == "ENGAGE_SNIPED_STALE")
			return -m_vDir;

		return m_vDir;
	}

	//------------------------------------------------------------------------------------------------
	//! 銃声で知った敵とは、反対の向き
	protected vector AwayFromSniper()
	{
		vector dir = m_vSite - m_Sniper.GetOrigin();
		dir[1] = 0;
		return dir.Normalized();
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_ChimeraAIAgent GetFirstVictim()
	{
		return LastSoldier(m_Group);
	}

	//------------------------------------------------------------------------------------------------
	protected void HearSniper(notnull SCR_AIGroupUtilityComponent utility)
	{
		SCR_ChimeraAIAgent shooter = LastSoldier(m_Sniper);
		if (!shooter)
			return;

		IEntity body = shooter.GetControlledEntity();
		utility.m_Perception.AddOrUpdateGunshot(body, body.GetOrigin(), m_Sniper.GetFaction(), GetGame().GetPerceptionManager().GetTime(), false);
	}

	//------------------------------------------------------------------------------------------------
	//! 銃声で知った敵が、「見失った敵」として、分隊の知っている敵に残っているか
	protected bool RemembersLostEnemy(notnull SCR_AIGroupUtilityComponent utility)
	{
		foreach (SCR_AITargetInfo info : utility.m_Perception.m_aTargets)
		{
			if (info.m_eCategory == EAITargetInfoCategory.LOST)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void Sample()
	{
		m_iClock += SAMPLE_MS;
		KeepAwake(m_EnemyGroup);
		BlindEnemy();
		KeepAwake(m_Sniper);
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility || !m_Goal)
		{
			Fail("squad or waypoint gone");
			return;
		}

		CountShots(utility);
		SKM_SquadEngage engage = utility.SKM_GetEngage();
		if (m_iClock % 1000 == 0)
			LogSoldiers(utility);

		if (m_iEventMs < 0)
		{
			StartWhenReady(utility, engage);
			return;
		}

		if (m_iBeginMs < 0 && engage.GetMode() == SKM_EEngageMode.TAKE_COVER)
			m_iBeginMs = m_iClock;

		int sinceMs = m_iClock - m_iEventMs;
		if (MustNotHide())
		{
			if (sinceMs >= HIDDEN_AFTER_MS)
				JudgeNotHiding(utility);

			return;
		}

		if (m_iBeginMs < 0)
		{
			if (sinceMs > 3000)
				End("did not take cover");

			return;
		}

		if (m_sName == "ENGAGE_SNIPED_REVIVED")
		{
			FollowRevived(utility, engage);
			return;
		}

		if (m_sName == "ENGAGE_SNIPED_ORDER_SOON")
		{
			FollowSoonOrder(utility, engage);
			return;
		}

		if (m_iEndMs < 0 && !engage.IsActive())
		{
			m_iEndMs = m_iClock;
			m_fLeftM = LeftM();
			m_bExposedAtEnd = utility.SKM_GetState().IsExposed();
		}

		if (engage.SKMT_IsPeeking())
		{
			m_iPeeks++;
			m_iPeekMs += SAMPLE_MS;
		}
		else
		{
			m_iPeekMs = 0;
		}

		if (engage.SKMT_GetPeeker() && engage.IsHiding(engage.SKMT_GetPeeker()))
		{
			End("a soldier who looks out counts as hiding");
			return;
		}

		if (!WasHidden(engage, m_iEventMs + HIDDEN_AFTER_MS, 2))
			return;

		if (sinceMs > WAIT_MAX_MS)
		{
			End("hid forever");
			return;
		}

		Follow(utility, engage, sinceMs);
	}

	//------------------------------------------------------------------------------------------------
	protected void StartWhenReady(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadEngage engage)
	{
		bool ready = m_iClock >= SNIPE_AT_MS;
		if (m_sName == "ENGAGE_SNIPED_KNOWN")
			ready = engage.SKMT_KnowsEnemyPos(utility);
		else if (m_sName == "ENGAGE_SNIPED_HEARD")
			ready = m_iClock >= SNIPE_HEARD_AT_MS;

		if (!ready)
		{
			if (m_sName == "ENGAGE_SNIPED_HEARD" && m_iClock == HEAR_AT_MS)
				HearSniper(utility);

			if (m_iClock > WAIT_MAX_MS)
				End("the enemy was not found");

			return;
		}

		if (m_sName == "ENGAGE_SNIPED_HEARD" && !RemembersLostEnemy(utility))
		{
			End("the squad did not remember the gunshot");
			return;
		}

		if (m_sName == "ENGAGE_SNIPED_HEARD")
			utility.SKM_GetState().SetDangerPos(m_vSite + AwayFromSniper() * 300);

		// 撃たれた方向が分かっている分隊にする。分からない間は、見込みの方向から隠れ、分かった時点で隠れ直す
		if (m_sName == "ENGAGE_SNIPED_FLANK" || m_sName == "ENGAGE_SNIPED_PEEK_FLANK")
			utility.SKM_GetState().SetDangerPos(m_vSite + m_vDir * 300);

		if (m_sName == "ENGAGE_SNIPED_SUPPRESS")
			OrderSuppression(utility);

		m_iEventMs = m_iClock;
		if (KnocksOut())
			KnockOut(utility, GetFirstVictim());
		else
			Snipe(GetFirstVictim());
	}

	//------------------------------------------------------------------------------------------------
	//! dueMs までに、動ける兵士の全員が、隠れ終えたか。少し待っても隠れていなければ、ケースを失敗で終える
	protected bool WasHidden(notnull SKM_SquadEngage engage, int dueMs, int aliveMin)
	{
		if (m_aCheckedMs.Contains(dueMs))
			return true;

		if (m_iClock < dueMs)
			return false;

		int alive, hidden;
		engage.SKMT_CountHidden(GetUtility(m_Group), alive, hidden, m_iPlaced);
		bool ok = alive >= aliveMin && hidden == alive && m_iShots == 0;
		bool late = m_iClock >= dueMs + HIDDEN_SLACK_MS || m_iShots > 0;
		if (!ok && !late)
			return false;

		SKMT_Log.Line(string.Format("ENGAGECOVER,%1,t=%2,begin=%3,alive=%4,hidden=%5,placed=%6,shots=%7,late=%8", m_sName, m_iClock, m_iBeginMs - m_iEventMs, alive, hidden, m_iPlaced, m_iShots, m_iClock - dueMs));
		if (ok)
			m_aCheckedMs.Insert(dueMs);
		else
			End("not hidden, or fired");

		return ok;
	}

	//------------------------------------------------------------------------------------------------
	//! 隠れた後に起こすことと、その結果の判定
	protected void Follow(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadEngage engage, int sinceMs)
	{
		if (m_sName == "ENGAGE_SNIPED_HEARD")
			End(JudgeThreat(engage, AwayFromSniper()));
		else if (m_sName == "ENGAGE_SNIPED_AGAIN")
			FollowSecondHit(engage);
		else if (m_sName == "ENGAGE_SNIPED_FLANK" || m_sName == "ENGAGE_SNIPED_GUESSED" || m_sName == "ENGAGE_SNIPED_STALE")
			FollowFlank(utility, engage, sinceMs);
		else if (m_sName == "ENGAGE_SNIPED_LEFT")
			FollowLeaver(engage);
		else if (m_sName == "ENGAGE_SNIPED_REORDERED")
			FollowOrder(engage);
		else if (m_sName == "ENGAGE_SNIPED")
			JudgeResumed(engage, m_iEventMs);
		else
			FollowSearch(utility, engage);
	}

	//------------------------------------------------------------------------------------------------
	//! dir のほうから隠れているか。よくない点。なければ空
	protected string JudgeThreat(notnull SKM_SquadEngage engage, vector dir)
	{
		vector toThreat = engage.SKMT_GetThreatPos() - m_vSite;
		toThreat[1] = 0;
		if (vector.Dot(toThreat.Normalized(), dir) < 0.7)
			return "hides from the wrong direction";

		return "";
	}

	//------------------------------------------------------------------------------------------------
	protected void FollowSecondHit(notnull SKM_SquadEngage engage)
	{
		if (m_iSecondMs < 0)
		{
			// 立ち上がって、見ている途中に倒す
			if (m_iPeekMs < 1500)
				return;

			m_iSecondMs = m_iClock;
			Snipe(engage.SKMT_GetPeeker());
			return;
		}

		if (WasHidden(engage, m_iSecondMs + HIDDEN_AFTER_MS, 2))
			JudgeResumed(engage, m_iSecondMs);
	}

	//------------------------------------------------------------------------------------------------
	protected void FollowFlank(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadEngage engage, int sinceMs)
	{
		if (sinceMs < FLANK_AFTER_MS)
			return;

		if (m_iSecondMs < 0)
		{
			m_iSecondMs = m_iClock;
			if (engage.SKMT_IsGuessing() != (m_sName != "ENGAGE_SNIPED_FLANK") || !JudgeThreat(engage, FirstDir()).IsEmpty())
			{
				End("the squad hid from a direction of the wrong kind");
				return;
			}

			m_iUnfitBefore = engage.SKMT_RememberUnfitSpots(m_vSite - FirstDir() * 300);
			utility.SKM_GetState().SetDangerPos(m_vSite - FirstDir() * 300);
			utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT);
			return;
		}

		if (!WasHidden(engage, m_iSecondMs + HIDDEN_AFTER_MS, 2))
			return;

		int unfit = engage.SKMT_CountUnfitKept();
		SKMT_Log.Line(string.Format("ENGAGECOVER,%1,unfitSpots=%2>%3", m_sName, m_iUnfitBefore, unfit));
		if (m_iUnfitBefore <= 0)
			SKMT_Log.Line("UNTESTED," + m_sName + ",every first spot was also good against the new direction");

		if (unfit > 0)
			End("stayed in spots that do not suit the new direction");
		else
			End(JudgeThreat(engage, -FirstDir()));
	}

	//------------------------------------------------------------------------------------------------
	protected void FollowLeaver(notnull SKM_SquadEngage engage)
	{
		if (m_iSecondMs < 0)
		{
			m_iSecondMs = m_iClock;
			m_Leaver = LastSoldier(m_Group);
			if (!m_Leaver || !m_Leaver.m_UtilityComponent.FindActionOfType(SKM_HoldSpotBehavior))
			{
				End("the soldier who leaves was not hiding");
				return;
			}

			m_NewGroup = SCR_AIGroup.Cast(SpawnAt(GROUP_USSR, OnGround(m_vSite - m_vDir * 40)));
			if (!m_NewGroup)
			{
				End("no other group");
				return;
			}

			m_Group.RemoveAgent(m_Leaver);
			m_NewGroup.AddAgent(m_Leaver);
			return;
		}

		if (m_iClock - m_iSecondMs < OBEY_MS)
			return;

		int alive, hidden, placed;
		engage.SKMT_CountHidden(GetUtility(m_Group), alive, hidden, placed);
		bool kept = !m_Leaver || m_Leaver.m_UtilityComponent.FindActionOfType(SKM_HoldSpotBehavior);
		SKMT_Log.Line(string.Format("ENGAGECOVER,%1,leaverStillHolds=%2,alive=%3,hidden=%4", m_sName, kept, alive, hidden));
		if (kept)
			End("the soldier who left is still held");
		else if (!engage.IsActive() || alive != 2)
			End("the rest came out");
		else
			End("");
	}

	//------------------------------------------------------------------------------------------------
	protected void FollowOrder(notnull SKM_SquadEngage engage)
	{
		if (m_iSecondMs < 0)
		{
			m_iSecondMs = m_iClock;
			OrderBack();
			return;
		}

		if (m_iClock - m_iSecondMs < OBEY_MS)
			return;

		if (engage.IsActive() || engage.GetLastEnd() != SKM_EEngageEnd.ORDER)
			End("did not obey the new order");
		else
			End("");
	}

	//------------------------------------------------------------------------------------------------
	protected void OrderBack()
	{
		AIWaypoint order = AIWaypoint.Cast(SpawnAt(WP_MOVE, OnGround(m_vSite - m_vDir * 60)));
		m_Group.RemoveWaypoint(m_Goal);
		m_Group.AddWaypoint(order);
	}

	//------------------------------------------------------------------------------------------------
	//! 倒れてから、撃たれて倒れたとみなす時間 (3秒) の間に、命令に従わせ、また撃つ
	protected void FollowSoonOrder(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadEngage engage)
	{
		if (m_iSecondMs < 0)
		{
			m_iSecondMs = m_iClock;
			OrderBack();
			return;
		}

		int sinceMs = m_iClock - m_iSecondMs;
		if (sinceMs == OBEY_MS)
		{
			if (engage.IsActive() || engage.GetLastEnd() != SKM_EEngageEnd.ORDER)
				End("did not obey the new order");
			else
				utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT);
		}
		else if (sinceMs == OBEY_MS + 1000)
		{
			if (engage.IsActive())
				End("hid again although nobody else was hit");
			else if (!m_Wounded)
				End("the unconscious soldier is gone");
			else if (m_Wounded.m_InfoComponent.HasUnitState(EUnitState.UNCONSCIOUS))
				Snipe(m_Wounded);
			else
				// けがのない兵士を気絶させているので、ひとりでに、すぐ立ち直ることがある (2026-12-25)
				EndUntested("the soldier woke up before he could be hit again");
		}
		else if (sinceMs == OBEY_MS + 3000)
		{
			if (engage.IsActive())
				End("hid again because the same soldier died");
			else
				Snipe(LastSoldier(m_Group));
		}
		else if (sinceMs == OBEY_MS + 4000)
		{
			// ここで隠れなければ、上の2つは、隠れようのない場面を見ていただけになる
			if (engage.GetMode() != SKM_EEngageMode.TAKE_COVER)
				End("did not hide after another soldier was hit");
			else
				End("");
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void EndUntested(string reason)
	{
		m_Queue.Remove(Sample);
		SKMT_Log.Line("UNTESTED," + m_sName + "," + reason);
		Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected void FollowRevived(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadEngage engage)
	{
		if (m_iSecondMs < 0)
		{
			m_iSecondMs = m_iClock;
			OrderBack();
			return;
		}

		int sinceMs = m_iClock - m_iSecondMs;
		if (sinceMs == OBEY_MS)
		{
			ChimeraCharacter body;
			if (m_Wounded)
				body = ChimeraCharacter.Cast(m_Wounded.GetControlledEntity());

			if (engage.IsActive() || !body)
				End("did not obey the new order");
			else
				body.GetCharacterController().SetUnconscious(false);
		}
		else if (sinceMs == OBEY_MS + 4000)
		{
			if (engage.IsActive() || !m_Wounded || m_Wounded.m_InfoComponent.HasUnitState(EUnitState.UNCONSCIOUS))
				End("hid again, or the soldier did not wake up");
			else
				KnockOut(utility, m_Wounded);
		}
		else if (sinceMs == OBEY_MS + 5000)
		{
			if (engage.GetMode() != SKM_EEngageMode.TAKE_COVER)
				End("did not hide after the soldier was hit again");
			else
				End("");
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 撃たれて、意識を失ったことにする
	protected void KnockOut(notnull SCR_AIGroupUtilityComponent utility, SCR_ChimeraAIAgent victim)
	{
		m_Wounded = victim;
		ChimeraCharacter body;
		if (m_Wounded)
			body = ChimeraCharacter.Cast(m_Wounded.GetControlledEntity());

		if (!body)
		{
			End("nobody to shoot");
			return;
		}

		body.GetCharacterController().SetUnconscious(true);
		utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT);
	}

	//------------------------------------------------------------------------------------------------
	protected void FollowSearch(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadEngage engage)
	{
		if (m_iSecondMs < 0)
		{
			m_iSecondMs = m_iClock;
			SpawnEnemy(ENEMY_FROM_M);
			return;
		}

		if (m_iSawMs < 0 && engage.IsActive() && engage.SKMT_KnowsEnemyPos(utility))
			m_iSawMs = m_iClock;

		// 見つけた後も、出てこないか。見つけてから、少し間を置いて見る
		if (m_sName == "ENGAGE_SEARCH_HOLD" && m_iSawMs >= 0 && engage.IsActive() && !WasHidden(engage, m_iSawMs + HIDDEN_SLACK_MS, 2))
			return;

		if (m_iEndMs < 0)
			return;

		if (m_sName == "ENGAGE_SEARCH" && m_iClock - m_iEndMs < WATCH_AFTER_MS)
			return;

		SKM_EEngageEnd end = engage.GetLastEnd();
		SKMT_Log.Line(string.Format("ENGAGECOVER,%1,hid=%2,end=%3,shots=%4,peeks=%5,sawEnemy=%6", m_sName, m_iEndMs - m_iBeginMs, typename.EnumToString(SKM_EEngageEnd, end), m_iShots, m_iPeeks, m_iSawMs));
		if (m_iPeeks == 0)
			End("nobody looked for the enemy");
		else if (m_sName == "ENGAGE_SEARCH" && end == SKM_EEngageEnd.QUIET && m_iFirstShotMs > m_iEndMs && m_iSawMs < 0 && m_iEndMs - m_iEventMs >= HOLD_MS - TIMING_SLACK_MS)
			EndUntested("the enemy was seen only after the squad had stopped hiding");
		else if (m_sName == "ENGAGE_SEARCH" && (end != SKM_EEngageEnd.ENEMY_FOUND || m_iShots == 0))
			End("did not fire at the enemy who was found");
		else if (m_sName == "ENGAGE_SEARCH_HOLD" && m_iSawMs < 0)
			End("the enemy was not found");
		else if (m_sName == "ENGAGE_SEARCH_HOLD" && (end != SKM_EEngageEnd.QUIET || m_iShots > 0))
			End("came out, or fired against the order");
		else
			End("");
	}

	//------------------------------------------------------------------------------------------------
	//! \param lastHitMs 最後に撃たれた時刻
	protected void JudgeResumed(notnull SKM_SquadEngage engage, int lastHitMs)
	{
		if (m_iEndMs < 0)
			return;

		bool progressed = LeftM() <= m_fLeftM - PROGRESS_M;
		if (!progressed && m_iClock - m_iEndMs < RESUME_MS)
			return;

		SKM_EEngageEnd end = engage.GetLastEnd();
		SKMT_Log.Line(string.Format("ENGAGECOVER,%1,hid=%2,end=%3,after=%4,left=%5,shots=%6,peeks=%7,exposed=%8", m_sName, m_iEndMs - m_iBeginMs, typename.EnumToString(SKM_EEngageEnd, end), m_iClock - m_iEndMs, m_fLeftM.ToString() + ">" + LeftM().ToString(), m_iShots, m_iPeeks, m_bExposedAtEnd));
		if (m_iPeeks == 0)
			End("nobody looked for the enemy");
		else if (end != SKM_EEngageEnd.QUIET || m_iShots > 0 || !progressed)
			End("did not go back to the order");
		else if (m_sName == "ENGAGE_SNIPED" && m_bExposedAtEnd)
			End("still exposed after hiding");
		else if (m_iEndMs - lastHitMs < HOLD_MS - TIMING_SLACK_MS)
			End("came out too early");
		else if (m_iEndMs - lastHitMs > HOLD_MS + LATE_MS)
			End("came out too late");
		else
			End("");
	}

	//------------------------------------------------------------------------------------------------
	protected void JudgeNotHiding(notnull SCR_AIGroupUtilityComponent utility)
	{
		SKM_EAlertStage stage = utility.SKM_GetState().GetStage();
		SKMT_Log.Line(string.Format("ENGAGECOVER,%1,begin=%2,stage=%3", m_sName, m_iBeginMs, stage));
		// 見る間隔より短い間だけ隠れても、終えた理由は残る
		if (m_iBeginMs >= 0 || utility.SKM_GetEngage().GetLastEnd() != SKM_EEngageEnd.NONE)
			End("took cover");
		else if (stage != SKM_EAlertStage.ENGAGED)
			End("the squad did not notice that it was shot at");
		else
			End("");
	}

	//------------------------------------------------------------------------------------------------
	//! problem が空なら合格
	protected void End(string problem)
	{
		m_Queue.Remove(Sample);
		EndCase(problem);
	}

	//------------------------------------------------------------------------------------------------
	protected float LeftM()
	{
		vector pos = m_Group.GetCenterOfMass();
		return vector.DistanceXZ(pos, m_Goal.GetOrigin());
	}

	//------------------------------------------------------------------------------------------------
	//! 離れた所の敵の兵士に撃たれたことにして、1人を倒す
	protected void Snipe(SCR_ChimeraAIAgent victim)
	{
		SCR_ChimeraAIAgent shooter = LastSoldier(m_Sniper);
		if (!victim || !shooter)
		{
			End("nobody to shoot");
			return;
		}

		IEntity body = victim.GetControlledEntity();
		SCR_CharacterDamageManagerComponent damage = SCR_CharacterDamageManagerComponent.Cast(body.FindComponent(SCR_CharacterDamageManagerComponent));
		vector hit[3];
		hit[0] = body.GetOrigin() + "0 1.5 0";
		hit[1] = vector.Direction(shooter.GetControlledEntity().GetOrigin(), hit[0]).Normalized();
		hit[2] = -hit[1];
		SCR_DamageContext context = new SCR_DamageContext(EDamageType.KINETIC, 1000, hit, body, damage.GetHeadHitZone(), Instigator.CreateInstigator(shooter.GetControlledEntity()), null, -1, -1);
		damage.HandleDamage(context);
		bool alive = SCR_AIDamageHandling.IsAlive(body);
		SKMT_Log.Line(string.Format("ENGAGESNIPE,%1,t=%2,alive=%3", m_sName, m_iClock, alive));
		if (alive)
			End("the soldier survived");
	}
}
