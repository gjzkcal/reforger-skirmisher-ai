//! 検索を1フレームで終わらせる方法を足し、引いた線を、上限を決める側とは別に数える。同じ数を見ると、数え方の間違いに気付けない
modded class SKM_HidingSpotSearch
{
	//! 最後に線を引いたフレームで、すべての検索が引いた線の数
	static int s_iSKMT_FrameLines;
	//! 候補1つを調べるのに引いた線の、いちばん多かった数
	static int s_iSKMT_MostInCandidate;
	//! 撃つ位置が、どこにもないことにする
	static bool s_bSKMT_NoFirePos;
	protected static float s_fSKMT_FrameMs = -1;
	protected static int s_iSKMT_Lines;
	// 本体の遮蔽物を押さえた候補。押さえ続けないように、ここでは、弱い参照で持つ。手放されると null になる
	protected static ref array<SKM_HidingCandidate> s_aSKMT_Covers = {};

	//------------------------------------------------------------------------------------------------
	//! 1フレームの上限によらず、最後まで検索する
	void SKMT_Run(int maxSpots, notnull array<ref SKM_HidingSpot> outSpots)
	{
		int saved = s_iLinesPerFrame;
		s_iLinesPerFrame = int.MAX;
		Gather();
		CheckCandidates(maxSpots, outSpots);
		s_iLinesPerFrame = saved;
	}

	//------------------------------------------------------------------------------------------------
	//! このフレームで、ほかの分隊の検索が、count 本の線を引いたことにする
	static void SKMT_UseLines(int count)
	{
		NoteFrame();
		s_iFrameLines += count;
	}

	//------------------------------------------------------------------------------------------------
	static void SKMT_ResetLines()
	{
		s_iSKMT_FrameLines = 0;
		s_iSKMT_MostInCandidate = 0;
	}

	//------------------------------------------------------------------------------------------------
	static void SKMT_ForgetCovers()
	{
		s_aSKMT_Covers.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! 押さえた本体の遮蔽物のうち、まだ手放していないものの数
	static int SKMT_CountCovers()
	{
		int held;
		foreach (SKM_HidingCandidate candidate : s_aSKMT_Covers)
		{
			if (candidate)
				held++;
		}

		return held;
	}

	//------------------------------------------------------------------------------------------------
	override protected float TraceLine(notnull TraceParam trace)
	{
		float nowMs = GetGame().GetWorld().GetWorldTime();
		if (nowMs != s_fSKMT_FrameMs)
			s_iSKMT_FrameLines = 0;

		s_fSKMT_FrameMs = nowMs;
		s_iSKMT_FrameLines++;
		s_iSKMT_Lines++;
		return super.TraceLine(trace);
	}

	//------------------------------------------------------------------------------------------------
	override protected SKM_HidingSpot Check(notnull SKM_HidingCandidate candidate)
	{
		int before = s_iSKMT_Lines;
		SKM_HidingSpot spot = super.Check(candidate);
		s_iSKMT_MostInCandidate = Math.Max(s_iSKMT_MostInCandidate, s_iSKMT_Lines - before);
		return spot;
	}

	//------------------------------------------------------------------------------------------------
	override protected void AddCovers(notnull array<ref SKM_HidingCandidate> candidates)
	{
		super.AddCovers(candidates);
		foreach (SKM_HidingCandidate candidate : candidates)
		{
			if (candidate.m_Cover)
				s_aSKMT_Covers.Insert(candidate);
		}
	}

	//------------------------------------------------------------------------------------------------
	override protected bool FindFirePos(vector pos, ECharacterStance hideStance, out vector firePos)
	{
		return !s_bSKMT_NoFirePos && super.FindFirePos(pos, hideStance, firePos);
	}
}
