//! 兵士に、この Mod が道筋の選び方と、武器の構えを変えているかの印を持たせる。
//! 分隊の側ではなく、兵士が持つのは、兵士が別の分隊に移ったときに、移った先の分隊が、印を見て元に戻せるようにするため
modded class SCR_ChimeraAIAgent
{
	bool m_SKM_bAvoidsRoads;
	bool m_SKM_bRaisedWeapon;
	//! 撃ち始めたばかりで、この時刻までは、今の場所から動かさない (SKM_SquadEngage)
	float m_SKM_fStayUntilMs;
	//! 倒れたことを、分隊が数えた (SKM_SquadEngage)。立ち直ったら消す
	bool m_SKM_bDown;
	//! 個別の移動の途中で、止まっていないか (SKM_SquadDetour)
	ref SKM_StillWatch m_SKM_StillWatch;

	//------------------------------------------------------------------------------------------------
	bool SKM_MustStay()
	{
		return GetGame().GetWorld().GetWorldTime() < m_SKM_fStayUntilMs;
	}
}
