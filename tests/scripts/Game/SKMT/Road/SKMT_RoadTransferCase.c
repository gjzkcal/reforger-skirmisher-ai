//! 警戒の分隊と、平時の分隊の間で、兵士を1人ずつ入れ替える。道路を避ける印が、移った先の分隊に合うかと、
//! この Mod が構えさせた武器を、移った先の平時の分隊が下ろすかを見る。歩かせないので、道筋そのものは見ない
class SKMT_RoadTransferCase : SKMT_Case
{
	static const int SPAWN_WAIT_MS = 6000;
	// 分隊は、2秒おきに、兵士を見直す
	static const int UPDATE_WAIT_MS = 5000;
	static const float GROUP_GAP_M = 20;

	protected SCR_ChimeraAIAgent m_FromWary;
	protected SCR_ChimeraAIAgent m_FromCalm;
	protected bool m_bLoweredByMod;
	protected int m_iMarkedAgain;

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		vector site = GetSite();
		vector other;
		m_Group = SCR_AIGroup.Cast(SpawnAt(GROUP_US, site));
		if (FindLandPoint(site, GROUP_GAP_M, other))
			m_ThirdGroup = SCR_AIGroup.Cast(SpawnAt(GROUP_US, other));

		if (!m_Group || !m_ThirdGroup)
		{
			Fail("no group");
			return;
		}

		m_Queue.CallLater(MakeWary, SPAWN_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void MakeWary()
	{
		KeepAwake(m_Group);
		KeepAwake(m_ThirdGroup);
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility)
		{
			Fail("no utility");
			return;
		}

		utility.SKM_Stimulate(SKM_EAlertStage.WARY, SKM_EAlertReason.GUNSHOT_FAR);
		m_Queue.CallLater(Swap, UPDATE_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void Swap()
	{
		m_FromWary = LastSoldier(m_Group);
		m_FromCalm = LastSoldier(m_ThirdGroup);
		if (!m_FromWary || !m_FromCalm)
		{
			Fail("no soldier to move");
			return;
		}

		if (!StagesAsPlanned())
		{
			Fail("unexpected stage before the swap");
			return;
		}

		// 設定で切った回は、警戒の分隊も、道筋を変えない
		if (m_FromWary.m_SKM_bAvoidsRoads != SKM_Settings.Get().m_bMovement || m_FromCalm.m_SKM_bAvoidsRoads)
		{
			Fail(string.Format("wrong before the swap: wary=%1 calm=%2", m_FromWary.m_SKM_bAvoidsRoads, m_FromCalm.m_SKM_bAvoidsRoads));
			return;
		}

		// 下で印を書き換えるので、機能が無効なのに付いた印は、その前に見る
		if (m_FromWary.m_SKM_bRaisedWeapon && !SKM_Settings.Get().m_bMovement)
		{
			Fail("the mod marked a weapon while disabled");
			return;
		}

		RaiseBeforeMoving();
		m_Queue.CallLater(KeepRaisedUntilLowered, 200, true);
		m_Group.RemoveAgent(m_FromWary);
		m_ThirdGroup.RemoveAgent(m_FromCalm);
		m_ThirdGroup.AddAgent(m_FromWary);
		m_Group.AddAgent(m_FromCalm);
		// 印がないと、移った先の分隊は、武器を下ろさない
		if (m_FromWary.m_SKM_bRaisedWeapon != SKM_Settings.Get().m_bMovement)
		{
			Fail("the weapon mark was lost while changing squads");
			return;
		}

		m_Queue.CallLater(Judge, UPDATE_WAIT_MS * 2);
	}

	//------------------------------------------------------------------------------------------------
	// 移る前に、この Mod が構えさせた状態にする。立ち止まっている分隊では、この Mod は構えさせないため。
	// 移動の機能が無効の回は、印を付けず、構えた武器を、この Mod が下ろさないことを見る
	protected void RaiseBeforeMoving()
	{
		m_FromWary.m_SKM_bRaisedWeapon = SKM_Settings.Get().m_bMovement;
		KeepRaisedUntilLowered();
	}

	//------------------------------------------------------------------------------------------------
	override void OnWeaponSetByMod(notnull SCR_ChimeraAIAgent soldier, bool raised)
	{
		if (soldier == m_FromWary && !raised)
			m_bLoweredByMod = true;
	}

	//------------------------------------------------------------------------------------------------
	// この Mod の見直しは2秒おきなので、その前に、本体の待機の動作が、武器を下ろすことがある。この Mod が下ろすのを見るために、
	// もう一度構えさせる
	protected void KeepRaisedUntilLowered()
	{
		if (!m_FromWary || m_bLoweredByMod)
			return;

		ChimeraCharacter body = ChimeraCharacter.Cast(m_FromWary.GetControlledEntity());
		if (body && !body.GetCharacterController().IsWeaponRaised())
			body.GetCharacterController().SetWeaponRaised(true);
	}

	//------------------------------------------------------------------------------------------------
	// 本体が下ろした後、もう一度構えさせる前に、この Mod の見直しが来ると、下ろさずに、印だけを消す (2026-12-24)。
	// その回は、この Mod が下ろすのを見られないので、印を付け直す。ほかの理由で消えた印は、誤りなので、付け直さない
	override void OnMarkClearedByMod(notnull SCR_ChimeraAIAgent soldier)
	{
		if (soldier != m_FromWary || m_bLoweredByMod)
			return;

		m_iMarkedAgain++;
		m_FromWary.m_SKM_bRaisedWeapon = true;
		KeepRaisedUntilLowered();
	}

	//------------------------------------------------------------------------------------------------
	protected void Judge()
	{
		if (!m_FromWary || !m_FromCalm)
		{
			Fail("a moved soldier is gone");
			return;
		}

		bool swapped = m_FromWary.GetParentGroup() == m_ThirdGroup && m_FromCalm.GetParentGroup() == m_Group;
		SKMT_Log.Line(string.Format("ROADTRANSFER,swapped=%1,toCalm=%2,toWary=%3,loweredByMod=%4,stillMarked=%5,markedAgain=%6", swapped, m_FromWary.m_SKM_bAvoidsRoads, m_FromCalm.m_SKM_bAvoidsRoads, m_bLoweredByMod, m_FromWary.m_SKM_bRaisedWeapon, m_iMarkedAgain));
		if (!swapped)
			Fail("the soldiers did not change squads");
		else if (!StagesAsPlanned())
			Fail("unexpected stage after the swap");
		else if (m_FromWary.m_SKM_bAvoidsRoads)
			Fail("still avoids roads in the calm squad");
		else if (m_FromCalm.m_SKM_bAvoidsRoads != SKM_Settings.Get().m_bMovement)
			Fail("wrong routes in the wary squad");
		else if (m_bLoweredByMod != SKM_Settings.Get().m_bMovement || m_FromWary.m_SKM_bRaisedWeapon)
			Fail("the weapon raised by the mod was not lowered in the calm squad");
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected bool StagesAsPlanned()
	{
		SCR_AIGroupUtilityComponent wary = GetUtility(m_Group);
		SCR_AIGroupUtilityComponent calm = GetUtility(m_ThirdGroup);
		if (!wary || !calm)
			return false;

		return wary.SKM_GetState().GetStage() >= SKM_EAlertStage.WARY && calm.SKM_GetState().GetStage() == SKM_EAlertStage.CALM;
	}
}
