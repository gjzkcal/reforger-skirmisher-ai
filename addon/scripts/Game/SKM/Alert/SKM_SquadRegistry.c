//! サーバーで動いている、AI の分隊の一覧。
//! 本体には、AI だけの分隊を列挙する仕組みがない (SCR_GroupsManagerComponent が持つのは、プレイヤーが入れる分隊だけ。
//! 1.9.0.37、2026-12-02 に、本体のスクリプトで確かめた)。分隊をまたいで伝える機能 (叫び声) のために、この Mod の側で持つ
class SKM_SquadRegistry
{
	protected static ref array<SCR_AIGroupUtilityComponent> s_aSquads;

	//------------------------------------------------------------------------------------------------
	//! 何度呼んでも、1回だけ入る
	static void Register(notnull SCR_AIGroupUtilityComponent utility)
	{
		if (!s_aSquads)
			s_aSquads = {};

		if (!s_aSquads.Contains(utility))
			s_aSquads.Insert(utility);
	}

	//------------------------------------------------------------------------------------------------
	//! 今いる分隊を、outSquads に入れる
	static void GetSquads(notnull array<SCR_AIGroupUtilityComponent> outSquads)
	{
		outSquads.Clear();
		if (!s_aSquads)
			return;

		// 消えた分隊を、ここで外す。分隊が消える時点を、1か所で拾える通知が、本体にないため。
		// ミッションをやり直したときに残った、前の回の分隊も、ここで外れる
		for (int i = s_aSquads.Count() - 1; i >= 0; i--)
		{
			SCR_AIGroupUtilityComponent utility = s_aSquads[i];
			if (!utility || !utility.m_Owner)
				s_aSquads.Remove(i);
			else
				outSquads.Insert(utility);
		}
	}
}
