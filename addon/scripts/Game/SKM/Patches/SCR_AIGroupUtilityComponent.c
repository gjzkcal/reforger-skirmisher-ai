//! 分隊の判断の中心になるコンポーネントに、この Mod の状態を持たせる
modded class SCR_AIGroupUtilityComponent
{
	protected ref SKM_SquadState m_SKM_State;

	//------------------------------------------------------------------------------------------------
	//! この分隊の状態。最初に呼ばれたときに作る
	SKM_SquadState SKM_GetState()
	{
		if (!m_SKM_State)
			m_SKM_State = new SKM_SquadState();

		return m_SKM_State;
	}
}
