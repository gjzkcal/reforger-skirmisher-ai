//! サーバーで動いている、軍事の陣営の AI の分隊の一覧。
//! 本体のスクリプトには、AI だけの分隊を列挙する仕組みが、見つからなかった (SCR_GroupsManagerComponent が持つのは、
//! プレイヤーが入れる分隊だけ。1.9.0.37、2026-12-02 に、本体のスクリプトを調べた。エンジン側は、見ていない)。
//! 分隊をまたいで伝える機能 (叫び声) のために、この Mod の側で持つ
class SKM_SquadRegistry
{
	protected static ref array<SCR_AIGroupUtilityComponent> s_aSquads;

	//------------------------------------------------------------------------------------------------
	//! 何度呼んでも、1回だけ入る
	static void Register(notnull SCR_AIGroupUtilityComponent utility)
	{
		if (!s_aSquads)
			s_aSquads = {};

		// 一覧を読む処理 (叫び声) が、長く起きないミッションでも、消えた分隊が、たまり続けないようにする
		Prune();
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

		Prune();
		outSquads.Copy(s_aSquads);
	}

	//------------------------------------------------------------------------------------------------
	// 消えた分隊を、一覧に入れるときと、読むときに、外す。消えたコンポーネントへの参照は、null になる
	// (1.9.0.37、2026-12-02 に、専用サーバーで確かめた。分隊を消した後のケースで、一覧に、前の分隊が残らず、例外も出なかった)。
	// 分隊が消える時点で外す形にしていないのは、本体のクラスの書き換えを、増やさないため。
	// ミッションをやり直したときに残った、前の回の分隊も、ここで外れる
	protected static void Prune()
	{
		for (int i = s_aSquads.Count() - 1; i >= 0; i--)
		{
			SCR_AIGroupUtilityComponent utility = s_aSquads[i];
			if (!utility || !utility.m_Owner)
				s_aSquads.Remove(i);
		}
	}
}
