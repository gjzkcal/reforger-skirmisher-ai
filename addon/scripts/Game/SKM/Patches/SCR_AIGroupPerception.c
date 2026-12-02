//! 分隊が知っている敵の一覧。銃声が分隊に届いた時点を、警戒の段階を上げるきっかけにする
modded class SCR_AIGroupPerception
{
	//------------------------------------------------------------------------------------------------
	// 本体が、分隊長の兵士が敵の銃声を聞いたときに、分隊につき1回呼ぶ。手りゅう弾が近くに落ちたときにも、投げた敵について呼ぶ。
	// 分隊長が倒れているか、聞こえる範囲の外にいる間は、ほかの兵士が聞いていても、呼ばれない (1.9.0.37、2026-12-02 に読んで確かめた)。
	//
	// WARNING: 銃声への反応そのもの (SCR_AIDangerReaction_WeaponFired) を、modded class で書き換えてはいけない。
	// 書き換えると、兵士の設定から、その反応が作られなくなり、AI が銃声にまったく反応しなくなる
	// (1.9.0.37、2026-12-02 に、専用サーバーで確かめた)。ここは、その反応が呼ぶ先で、設定から作られるクラスではない
	override void AddOrUpdateGunshot(notnull IEntity shooter, vector worldPos, Faction faction, float timestamp, bool endangering)
	{
		super.AddOrUpdateGunshot(shooter, worldPos, faction, timestamp, endangering);
		if (m_Utility)
			m_Utility.SKM_OnGunshot(worldPos, endangering);
	}
}
