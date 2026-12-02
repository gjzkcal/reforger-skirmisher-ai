//! 兵士ごとの、脅威を数える仕組み。至近弾を受けた時点を、分隊が「撃たれた」きっかけにする
modded class SCR_AIThreatSystem
{
	//------------------------------------------------------------------------------------------------
	// 本体が、敵の弾が兵士のすぐ近く (半径 13 m) を通ったときに、兵士ごとに呼ぶ (SCR_AIDangerReaction_WeaponFired.OnProjectileFlyby)。
	// 撃たれたことを、兵士の制圧の値を外から読んで推し量るのは、やめた。値は、兵士が行動を選び直すたびに、まとめて減り、
	// 休止している兵士では減らないので、読むたびの増え方や大きさからは、撃たれたかどうかを、正しく見分けられなかった (2026-12-02)。
	// 近くへの着弾 (ThreatBulletImpact) は、拾わない。本体は、味方の弾の着弾でも、それを呼ぶ
	override void ThreatProjectileFlyby(int count)
	{
		super.ThreatProjectileFlyby(count);
		SKM_AlertEvents.OnShotAt(m_Agent);
	}
}
