//! 分隊ごとの状態の入れ物。分隊を1つ出し、状態が取れて、最初は平時で露呈していないことを見る
class SKMT_StateCase : SKMT_Case
{
	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		m_Group = SCR_AIGroup.Cast(SpawnAt(GROUP_US, GetSite()));
		if (!m_Group)
		{
			Fail("no group");
			return;
		}

		// 分隊の兵士が出そろうのを待つ
		m_Queue.CallLater(CheckState, 6000);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckState()
	{
		if (!m_Group)
		{
			Fail("group gone");
			return;
		}

		SCR_AIGroupUtilityComponent utility = SCR_AIGroupUtilityComponent.Cast(m_Group.FindComponent(SCR_AIGroupUtilityComponent));
		if (!utility)
		{
			Fail("no utility component");
			return;
		}

		SKM_SquadState state = utility.SKM_GetState();
		if (!state)
		{
			Fail("no state");
			return;
		}

		bool same = state == utility.SKM_GetState();
		SKMT_Log.Line(string.Format("STATE,agents=%1,same=%2,stage=%3,exposed=%4", m_Group.GetAgentsCount(), same, state.GetStage(), state.IsExposed()));
		if (!same)
			Fail("state is recreated on every call");
		else if (state.GetStage() != SKM_EAlertStage.CALM || state.IsExposed())
			Fail("a new squad must start calm and unexposed");
		else
			Finish();
	}
}
