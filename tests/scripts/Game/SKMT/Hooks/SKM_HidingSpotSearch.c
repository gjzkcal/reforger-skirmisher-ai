//! 1フレームに引いた線を、上限を決める側とは別に数える。同じ数を見ると、数え方の間違いに気付けない
modded class SKM_HidingSpotSearch
{
	//! 最後に線を引いたフレームで、すべての検索が引いた線の数
	static int s_iSKMT_FrameLines;
	protected static float s_fSKMT_FrameMs = -1;

	//------------------------------------------------------------------------------------------------
	override protected void CountLines(int count)
	{
		super.CountLines(count);
		float nowMs = GetGame().GetWorld().GetWorldTime();
		if (nowMs != s_fSKMT_FrameMs)
			s_iSKMT_FrameLines = 0;

		s_fSKMT_FrameMs = nowMs;
		s_iSKMT_FrameLines += count;
	}
}
