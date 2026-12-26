//! この Mod が、開けた場所を渡らせたことを、ケースに伝える
modded class SKM_SquadBounds
{
	//! 最初の候補を、足りないことにする。横にずらした所を選ばせる
	bool m_bSKMT_SkipFirst;
	//! 区切りの間に、少しも進まなかったことにする
	bool m_bSKMT_NoProgress;
	//! 諦めた理由と、そのときの区切りの数
	string m_sSKMT_GaveUp;
	int m_iSKMT_GaveUpBounds;
	//! 道筋から横にずらした所へ寄った区切りの数
	int m_iSKMT_SideBounds;
	//! 場所の割り当てを断られている間に、動き出したか
	bool m_bSKMT_StartedShort;
	//! 走って渡った後、次に動き出すまでに待った、いちばん長い時間
	float m_fSKMT_DashWaitMs;
	//! 計画した場所の割り当てを、1度断ってから、呼び直させる
	bool m_bSKMT_TakeAgain;
	//! 検索を待っている間の更新のうち、次の更新を早めなかった回数
	int m_iSKMT_SlowUpdates;
	protected bool m_bSKMT_WaitedForNobody;
	protected bool m_bSKMT_Exposed;

	//------------------------------------------------------------------------------------------------
	override protected void Plan(notnull SCR_AIGroupUtilityComponent utility, notnull array<SCR_ChimeraAIAgent> soldiers, vector squadPos, float nowMs)
	{
		if (m_bSKMT_SkipFirst && m_iCandidate == 0)
			m_iCandidate = 1;

		super.Plan(utility, soldiers, squadPos, nowMs);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool IsStuck()
	{
		if (m_bSKMT_NoProgress)
			m_fStuckFromM = m_fProgressM;

		return super.IsStuck();
	}

	//------------------------------------------------------------------------------------------------
	override protected bool GiveUp(notnull SCR_AIGroupUtilityComponent utility, SCR_AIMoveActivity move, vector destination, string why)
	{
		m_sSKMT_GaveUp = why;
		m_iSKMT_GaveUpBounds = m_iBounds;
		return super.GiveUp(utility, move, destination, why);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool Stop(notnull SCR_AIGroupUtilityComponent utility, SCR_AIMoveActivity move, string why)
	{
		bool restart = super.Stop(utility, move, why);
		SKMT_Case current = SKMT_Runner.GetCurrentCase();
		if (restart && current)
			current.OnMoveRestartedByMod(utility.m_Owner);

		return restart;
	}

	//------------------------------------------------------------------------------------------------
	override protected void StartBound(bool dashing, float nowMs)
	{
		if (m_ePhase == SKM_EBoundPhase.WATCH && m_bDashing)
			m_fSKMT_DashWaitMs = Math.Max(m_fSKMT_DashWaitMs, nowMs - m_fPhaseMs);

		super.StartBound(dashing, nowMs);
		if (vector.DistanceXZ(m_vCenter, CenterAt(m_fCenterM, 0)) > LATERAL_M * 0.8)
			m_iSKMT_SideBounds++;
	}

	//------------------------------------------------------------------------------------------------
	override protected void AddLeg(notnull SCR_ChimeraAIAgent soldier, vector pos, bool exposed, ECharacterStance holdStance, notnull SKM_Threat threat)
	{
		m_bSKMT_Exposed = exposed;
		super.AddLeg(soldier, pos, exposed, holdStance, threat);
	}

	//------------------------------------------------------------------------------------------------
	override protected void MoveToSpots(notnull SCR_AIGroupUtilityComponent utility, notnull array<SCR_ChimeraAIAgent> soldiers, notnull SKM_Threat threat, vector squadPos, float nowMs)
	{
		SKMT_Case current = SKMT_Runner.GetCurrentCase();
		if (m_bSKMT_TakeAgain && m_iTakeTries == 0)
		{
			utility.SKM_GetHidingSpots().m_iSKMT_RefuseTakes = soldiers.Count();
		}
		else if (m_bSKMT_TakeAgain && m_iTakeTries == 1 && current)
		{
			m_bSKMT_TakeAgain = false;
			current.OnTakingAgain(utility.m_Owner);
		}

		int before = m_iBounds;
		super.MoveToSpots(utility, soldiers, threat, squadPos, nowMs);
		if (m_iBounds > before && utility.SKM_GetHidingSpots().m_iSKMT_RefuseTakes > 0)
			m_bSKMT_StartedShort = true;
	}

	//------------------------------------------------------------------------------------------------
	override bool Update(notnull SCR_AIGroupUtilityComponent utility, SCR_AIActionBase activity, bool starting, float nowMs)
	{
		bool restart = super.Update(utility, activity, starting, nowMs);
		// 時刻の丸めの分
		if (utility.SKM_GetHidingSpots().IsSearching() && m_fNextUpdateMs > nowMs + SEARCHING_INTERVAL_MS + 1)
			m_iSKMT_SlowUpdates++;

		return restart;
	}

	//------------------------------------------------------------------------------------------------
	//! 次に寄ると決めた所。割り当てを呼び直していなければ、原点
	vector SKMT_GetRetakeCenter()
	{
		if (m_iTakeTries == 0 || m_ePlan != SKM_EBoundPlan.SPOTS)
			return vector.Zero;

		return m_vPlannedCenter;
	}

	//------------------------------------------------------------------------------------------------
	//! 割り当てを呼び直している間に、移動が取りやめになったことにする
	void SKMT_StopWhileTaking(notnull SCR_AIGroupUtilityComponent utility)
	{
		m_iTakeTries = 1;
		Stop(utility, null, "test");
	}

	//------------------------------------------------------------------------------------------------
	//! 着けなかった兵士を、次の区切りからは待たず、着いたら、また待つか
	//! \return 違っていたこと。なければ空
	string SKMT_CheckLate(notnull SCR_AIGroupUtilityComponent utility, notnull SCR_ChimeraAIAgent late, notnull SCR_ChimeraAIAgent onTime)
	{
		array<SCR_ChimeraAIAgent> both = {late, onTime};
		SKMT_SetLegs(late, onTime);
		if (!IsAnyMoving(utility))
			return "did not wait for a soldier on the first bound";

		if (!EndMoves(utility, true) || m_aLegs[0].IsMoving() || !m_aLate.Contains(late) || m_aLate.Contains(onTime))
			return "the soldier who ran out of time was not remembered";

		SKMT_SetLegs(late, onTime);
		if (IsAnyMoving(utility))
			return "waited again for a late soldier";

		if (EndMoves(utility, false) || !m_aLegs[0].IsMoving())
			return "a late soldier was stopped before catching up";

		if (vector.Distance(FindMiddle(both), onTime.GetControlledEntity().GetOrigin()) > 0.1)
			return "a late soldier counts for the place of the squad";

		ForgetArrived();
		if (!m_aLate.Contains(late))
			return "a late soldier was forgotten before arriving";

		m_aLegs[0].m_Move.Fail();
		m_aLegs[0].m_vPos = late.GetControlledEntity().GetOrigin();
		ForgetArrived();
		if (m_aLate.Contains(late))
			return "a soldier who arrived still counts as late";

		return "";
	}

	//------------------------------------------------------------------------------------------------
	//! 1人は移っている途中、もう1人は着いている、にする。行動は、兵士には足さない
	protected void SKMT_SetLegs(notnull SCR_ChimeraAIAgent late, notnull SCR_ChimeraAIAgent onTime)
	{
		m_aLegs.Clear();
		SKM_BoundLeg moving = new SKM_BoundLeg();
		moving.m_Soldier = late;
		moving.m_vPos = late.GetControlledEntity().GetOrigin() + "50 0 0";
		moving.m_Move = new SKM_MoveToSpotBehavior(late.m_UtilityComponent, null, moving.m_vPos);
		m_aLegs.Insert(moving);
		SKM_BoundLeg arrived = new SKM_BoundLeg();
		arrived.m_Soldier = onTime;
		arrived.m_vPos = onTime.GetControlledEntity().GetOrigin();
		m_aLegs.Insert(arrived);
	}

	//------------------------------------------------------------------------------------------------
	//! 今の区切りで、道が敵から見えると判断したか
	bool SKMT_IsExposed()
	{
		return m_bSKMT_Exposed;
	}

	//------------------------------------------------------------------------------------------------
	vector SKMT_GetCenter()
	{
		return m_vCenter;
	}

	//------------------------------------------------------------------------------------------------
	vector SKMT_GetDestination()
	{
		return m_vDestination;
	}

	//------------------------------------------------------------------------------------------------
	SKM_Threat SKMT_FindThreat(notnull SCR_AIGroupUtilityComponent utility, vector squadPos, vector center, vector destination)
	{
		m_vDestination = destination;
		return FindThreat(utility, squadPos, center);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool EndMoves(notnull SCR_AIGroupUtilityComponent utility, bool timedOut)
	{
		bool waitedFor = super.EndMoves(utility, timedOut);
		if (timedOut && !waitedFor)
			m_bSKMT_WaitedForNobody = true;

		return waitedFor;
	}

	//------------------------------------------------------------------------------------------------
	//! 動ける兵士がだれも残っていないのに、上限まで待った区切りが、一度でもあったか
	bool SKMT_WaitedForNobody()
	{
		return m_bSKMT_WaitedForNobody;
	}

	//------------------------------------------------------------------------------------------------
	override protected void Dash(notnull SCR_AIGroupUtilityComponent utility, notnull array<SCR_ChimeraAIAgent> soldiers, notnull SKM_Threat threat, vector squadPos, float nowMs)
	{
		super.Dash(utility, soldiers, threat, squadPos, nowMs);
		SKMT_BoundCase current = SKMT_BoundCase.Cast(SKMT_Runner.GetCurrentCase());
		if (current)
			current.OnDash(utility.m_Owner);
	}

	//------------------------------------------------------------------------------------------------
	int SKMT_GetBounds()
	{
		return m_iBounds;
	}
}
