//! 身を隠す場所を探す目的
enum SKM_EHidePurpose
{
	HIDE,		//!< 敵から見えない
	HIDE_AND_FIRE	//!< 隠れられて、少し動けば、敵への射線が通る
}

//! 何の陰か。ログと、テストの判定に使う
enum SKM_EHideKind
{
	COVER,		//!< 本体の遮蔽物の検索が返した場所
	PLANT,		//!< 木か茂み
	BUILDING	//!< 建物
}

//! 身を隠せる場所。このオブジェクトがある間、ほかの兵士には渡らない。破棄すると、また使えるようになる
class SKM_HidingSpot : Managed
{
	// 2人が、同じ茂みに重ならない間隔
	protected static const float SPACING_M = 2;

	// 木、茂み、建物の陰は、本体の遮蔽物の一覧にないので、使用中かどうかを、この Mod の側で持つ
	protected static ref array<SKM_HidingSpot> s_aInUse;

	SKM_EHideKind m_eKind;
	vector m_vPos;
	//! 敵から見えない、いちばん高い姿勢
	ECharacterStance m_eHideStance;
	//! 立てば、主な敵への射線が通る位置。目的が HIDE_AND_FIRE のときだけ入る
	vector m_vFirePos;

	protected ref SCR_AICoverLock m_Cover;

	//------------------------------------------------------------------------------------------------
	//! \param cover 本体の遮蔽物なら、その占有。本体の兵士も、この場所を選ばなくなる
	void SKM_HidingSpot(SKM_EHideKind kind, vector pos, SCR_AICoverLock cover = null)
	{
		m_eKind = kind;
		m_vPos = pos;
		m_Cover = cover;
		if (!s_aInUse)
			s_aInUse = {};

		s_aInUse.Insert(this);
	}

	//------------------------------------------------------------------------------------------------
	void ~SKM_HidingSpot()
	{
		if (s_aInUse)
			s_aInUse.RemoveItem(this);
	}

	//------------------------------------------------------------------------------------------------
	//! この Mod が使用中の、隠れる位置と撃つ位置の、どちらにも近すぎないか
	static bool IsFree(vector pos)
	{
		if (!s_aInUse)
			return true;

		foreach (SKM_HidingSpot spot : s_aInUse)
		{
			if (!spot)
				continue;

			if (vector.DistanceSq(spot.m_vPos, pos) < SPACING_M * SPACING_M)
				return false;

			if (spot.m_vFirePos != vector.Zero && vector.DistanceSq(spot.m_vFirePos, pos) < SPACING_M * SPACING_M)
				return false;
		}

		return true;
	}
}
