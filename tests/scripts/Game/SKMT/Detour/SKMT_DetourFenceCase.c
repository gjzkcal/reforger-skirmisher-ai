//! 動けない車両から降りた銃手が、個別の移動の途中で、高い木の塀に突き当たっても、回り込んで分隊に追いつくか。
//! 銃手のケースの流れ (GUNNER_OUT_REJOIN) を、塀のある北東へ向かわせて使う。1人の兵士を塀の近くから歩かせるだけでは、
//! 本体が正しく回り込み、突き当たらない (1.9.0.42、2026-12-27、専用サーバー)
class SKMT_DetourFenceCase : SKMT_GunnerCase
{
	// 突き当たってから気づくまでと、回り込む分だけ、長く見る
	protected static const int DETOUR_EXTRA_S = 30;

	protected bool m_bGunnerBlocked;
	protected bool m_bGunnerDetoured;

	//------------------------------------------------------------------------------------------------
	override protected bool IsSentOutByOther()
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool AvoidsTallFence()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override protected void StartWatching()
	{
		m_iGunnerLimitS += DETOUR_EXTRA_S;
		super.StartWatching();
	}

	//------------------------------------------------------------------------------------------------
	override void OnSoldierBlocked(notnull SCR_ChimeraAIAgent soldier)
	{
		if (soldier == m_GunnerAgent)
			m_bGunnerBlocked = true;
	}

	//------------------------------------------------------------------------------------------------
	override void OnSoldierDetoured(notnull SCR_ChimeraAIAgent soldier)
	{
		if (soldier == m_GunnerAgent)
			m_bGunnerDetoured = true;
	}

	//------------------------------------------------------------------------------------------------
	override protected string JudgeGunner(bool modOn, bool high, bool gunnerIn, int inVehicle, float toLeaderM, string release, SCR_EBurningState fireEnd)
	{
		bool movementOn = SKM_Settings.Get().m_bMovement;
		SKMT_Log.Line(string.Format("DETOURFENCE,movementOn=%1,blocked=%2,toLeader=%3,rejoins=%4,detoured=%5", movementOn, m_bGunnerBlocked, toLeaderM, m_iGunnerRejoins, m_bGunnerDetoured));
		if (!movementOn)
		{
			if (m_bGunnerBlocked)
				return "a soldier was watched although the movement feature is disabled";

			return string.Empty;
		}

		string reason = super.JudgeGunner(modOn, high, gunnerIn, inVehicle, toLeaderM, release, fireEnd);
		if (reason == string.Empty && !m_bGunnerDetoured)
			SKMT_Log.Line("UNTESTED,DETOUR_FENCE,the gunner was not blocked by the fence, or rejoined without a detour");
		// 車両の機能が無効だと、銃手のケースの判定は、分隊長のところへ着いたかを見ない
		else if (reason == string.Empty && !modOn)
			SKMT_Log.Line("UNTESTED,DETOUR_FENCE,the vehicle feature is disabled, so rejoining was not checked");

		return reason;
	}
}
