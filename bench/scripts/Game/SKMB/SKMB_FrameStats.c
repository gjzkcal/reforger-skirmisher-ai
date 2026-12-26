//! フレームの長さの分布。1フレームごとに値を配列に足すと、測る側の処理とメモリが、測る時間に比例して増えるので、幅を決めた箱に数える
class SKMB_FrameStats
{
	// 30 FPS を割ったとみなす長さ
	static const float SLOW_MS = 33.4;

	protected static const float BIN_MS = 0.25;
	protected static const int BINS = 4000;

	protected ref array<int> m_aBins = {};
	protected int m_iFrames;
	protected float m_fSumMs;
	protected float m_fMaxMs;
	protected int m_iOver33;
	protected int m_iOver50;

	//------------------------------------------------------------------------------------------------
	void SKMB_FrameStats()
	{
		m_aBins.Resize(BINS);
	}

	//------------------------------------------------------------------------------------------------
	void Add(float ms)
	{
		m_iFrames++;
		m_fSumMs += ms;
		if (ms > m_fMaxMs)
			m_fMaxMs = ms;

		if (ms > SLOW_MS)
			m_iOver33++;

		if (ms > 50)
			m_iOver50++;

		int bin = Math.Min(ms / BIN_MS, BINS - 1);
		m_aBins[bin] = m_aBins[bin] + 1;
	}

	//------------------------------------------------------------------------------------------------
	//! 全体の share (0〜1) のフレームが、この長さ以下に収まる。箱の幅の分だけ、大きめに出る
	float Percentile(float share)
	{
		int need = Math.Ceil(m_iFrames * share);
		int seen;
		foreach (int i, int count : m_aBins)
		{
			seen += count;
			if (seen >= need)
				return (i + 1) * BIN_MS;
		}

		return BINS * BIN_MS;
	}

	//------------------------------------------------------------------------------------------------
	string ToLogString()
	{
		if (m_iFrames == 0)
			return "frames=0";

		return string.Format("frames=%1,avg=%2,p50=%3,p95=%4,p99=%5,max=%6,over33=%7,over50=%8", m_iFrames, m_fSumMs / m_iFrames, Percentile(0.5), Percentile(0.95), Percentile(0.99), m_fMaxMs, m_iOver33, m_iOver50);
	}
}
