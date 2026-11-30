//! 分隊の警戒の段階。値の大きいほうが、警戒が高い
enum SKM_EAlertStage
{
	CALM = 0,		//!< 平時
	WARY = 1,		//!< 警戒 (敵がいるかもしれない)
	CONTACT_NEAR = 2,	//!< 接敵間近 (敵が近くにいると分かっている)
	ENGAGED = 3		//!< 交戦
}

//! 分隊ごとに1つ持つ、この Mod の状態
class SKM_SquadState
{
	protected SKM_EAlertStage m_eStage = SKM_EAlertStage.CALM;
	// 段階とは別の軸。待ち伏せ中の分隊は、接敵間近でも露呈していない
	protected bool m_bExposed;

	//------------------------------------------------------------------------------------------------
	SKM_EAlertStage GetStage()
	{
		return m_eStage;
	}

	//------------------------------------------------------------------------------------------------
	//! 敵に位置を知られているか
	bool IsExposed()
	{
		return m_bExposed;
	}
}
