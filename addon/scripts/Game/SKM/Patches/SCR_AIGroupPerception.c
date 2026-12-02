//! 分隊が知っている敵の一覧。銃声が分隊に届いた時点を、警戒の段階を上げるきっかけにする
modded class SCR_AIGroupPerception
{
	//------------------------------------------------------------------------------------------------
	// 本体が、分隊長の兵士が敵の銃声を聞くたびに呼ぶ。撃ち合いが続く間は、1秒に何度も呼ばれるので、ここに足す処理は、軽く、
	// 何度呼ばれても結果が変わらないものにする。
	// 銃声では、分隊長が倒れているか、聞こえる範囲の外にいる間は、ほかの兵士が聞いていても、呼ばれない。
	// 敵の手りゅう弾が近くに落ちたときにも、どの兵士の近くでも、endangering が真で呼ばれる (1.9.0.37、2026-12-02 に読んで確かめた)。
	// 元の処理は、撃ったのが航空機だと、敵の一覧に入れずに戻る (制圧射撃の的にしないため)。段階は、その場合も上げる。
	// 敵の航空機に撃たれたことに、変わりはないため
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
