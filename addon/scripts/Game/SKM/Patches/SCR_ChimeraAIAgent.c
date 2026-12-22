//! 兵士に、この Mod が道筋の選び方と、武器の構えを変えているかの印を持たせる。
//! 分隊の側ではなく、兵士が持つのは、兵士が別の分隊に移ったときに、移った先の分隊が、印を見て元に戻せるようにするため
modded class SCR_ChimeraAIAgent
{
	bool m_SKM_bAvoidsRoads;
	bool m_SKM_bRaisedWeapon;
}
