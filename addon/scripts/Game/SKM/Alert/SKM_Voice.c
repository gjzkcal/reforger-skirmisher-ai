//! AI の声を、出してよいかを決める。敵に位置を知られていない分隊は、声で、自分の位置を知らせない
class SKM_Voice
{
	//------------------------------------------------------------------------------------------------
	//! この兵士の声を、止めるか。止めるのは、AI だけの、軍事の陣営の分隊が、露呈していない間
	static bool ShouldSilence(AIAgent agent)
	{
		if (!agent || !Replication.IsServer() || !SKM_Settings.Get().m_bVoice)
			return false;

		SCR_AIGroup group = SCR_AIGroup.Cast(agent.GetParentGroup());
		if (!group)
			return false;

		// プレイヤーが入っている分隊と、プレイヤーが指揮する AI の分隊の声は、本体のままにする。
		// 命令への復唱や報告が聞こえないと、プレイヤーは、命令が通ったかが分からない
		if (group.IsSlave() || group.GetPlayerCount(true) > 0)
			return false;

		// 軍事の陣営でない分隊は、撃たれても、露呈のきっかけが届かない (段階のきっかけの入口で、除いている)。
		// 止めると、ずっと声が出なくなるので、本体のままにする
		SCR_AIGroupUtilityComponent utility = group.GetGroupUtilityComponent();
		if (!utility || !utility.IsMilitary())
			return false;

		SKM_SquadState state = utility.SKM_GetState();
		if (state.IsExposed())
			return false;

		state.CountVoice(false);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 声を出した回数を、分隊ごとに数える。声が、止まったのか、もともと出なかったのかを、テストが見分けるのに使う
	static void OnSpoken(AIAgent agent)
	{
		if (!agent || !Replication.IsServer())
			return;

		SCR_AIGroup group = SCR_AIGroup.Cast(agent.GetParentGroup());
		if (!group)
			return;

		SCR_AIGroupUtilityComponent utility = group.GetGroupUtilityComponent();
		if (utility)
			utility.SKM_GetState().CountVoice(true);
	}
}
