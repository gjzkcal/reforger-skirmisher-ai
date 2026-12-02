//! 分隊の警戒の段階。値の大きいほうが、警戒が高い
enum SKM_EAlertStage
{
	CALM = 0,		//!< 平時
	WARY = 1,		//!< 警戒 (敵がいるかもしれない)
	CONTACT_NEAR = 2,	//!< 接敵間近 (敵が近くにいると分かっている)
	ENGAGED = 3		//!< 交戦
}

//! 段階が変わった理由。ログと、テストの判定に使う
enum SKM_EAlertReason
{
	NONE = 0,
	GUNSHOT_FAR,	//!< 遠くの銃声を聞いた
	GUNSHOT_NEAR,	//!< 近くの銃声を聞いた
	ENEMY_FOUND,	//!< 敵を見つけた
	SHOT_AT,	//!< 撃たれた (至近弾、被弾)
	FIRING,		//!< 撃ち始めた
	DECAY		//!< 時間がたって、1段下がった
}

//! 段階の上げ下げに使う、調整する値。遊んで確かめながら変える
class SKM_AlertTuning
{
	//! これより近い銃声は「近く」(接敵間近)、遠い銃声は「遠く」(警戒)。本体が銃声を伝えるのは、500 m まで
	static float s_fNearGunshotM = 200;

	// その段階を保つ時間。この間、同じ段階以上のきっかけがなければ、1段下がる。
	// 平時まで戻るのは、相当長い時間がたってから、という仕様に合わせて、下の段階ほど長くしている
	static int s_iEngagedHoldMs = 60000;
	static int s_iContactNearHoldMs = 180000;
	static int s_iWaryHoldMs = 600000;

	//------------------------------------------------------------------------------------------------
	static int GetHoldMs(SKM_EAlertStage stage)
	{
		if (stage == SKM_EAlertStage.ENGAGED)
			return s_iEngagedHoldMs;

		if (stage == SKM_EAlertStage.CONTACT_NEAR)
			return s_iContactNearHoldMs;

		return s_iWaryHoldMs;
	}
}

//! 分隊ごとに1つ持つ、この Mod の状態
class SKM_SquadState
{
	protected static const int STAGE_COUNT = 4;
	protected static const int HISTORY_MAX = 16;

	protected SKM_EAlertStage m_eStage = SKM_EAlertStage.CALM;
	// 段階とは別の軸。待ち伏せ中の分隊は、接敵間近でも露呈していない
	protected bool m_bExposed;
	// 段階ごとに、最後にきっかけがあった時刻。今の段階より低い段階のきっかけも、覚えておく。
	// 交戦の間に聞いた遠くの銃声は、交戦を保つ理由にはならないが、警戒まで下がった後は、警戒を保つ理由になる
	protected float m_aStimulatedMs[4];
	protected SKM_EAlertReason m_eLastReason;
	protected ref array<string> m_aHistory = {};
	protected string m_sLabel;

	//------------------------------------------------------------------------------------------------
	//! \param label ログで、分隊を見分けるための名前
	void SKM_SquadState(string label = string.Empty)
	{
		m_sLabel = label;
	}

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

	//------------------------------------------------------------------------------------------------
	//! 最後に段階が変わった理由
	SKM_EAlertReason GetLastReason()
	{
		return m_eLastReason;
	}

	//------------------------------------------------------------------------------------------------
	//! 段階の移り変わりの記録 (古い順。"CALM>WARY:GUNSHOT_FAR" の形)。新しいものから HISTORY_MAX 件だけ残す
	void GetHistory(notnull array<string> outHistory)
	{
		outHistory.Copy(m_aHistory);
	}

	//------------------------------------------------------------------------------------------------
	//! きっかけを伝える。今の段階より高ければ、その段階に上げる。低くても、起きた時刻は覚える
	void Stimulate(SKM_EAlertStage stage, SKM_EAlertReason reason, float nowMs)
	{
		if (stage <= SKM_EAlertStage.CALM || stage >= STAGE_COUNT)
			return;

		m_aStimulatedMs[stage] = nowMs;
		if (stage > m_eStage)
			SetStage(stage, reason);
	}

	//------------------------------------------------------------------------------------------------
	//! 時間による下がり方を進める。分隊ごとに、数秒おきに呼ぶ
	void Update(float nowMs)
	{
		if (m_eStage == SKM_EAlertStage.CALM)
			return;

		// 今の段階を保つ理由になるのは、今の段階以上のきっかけだけ
		float last = m_aStimulatedMs[m_eStage];
		for (int stage = m_eStage + 1; stage < STAGE_COUNT; stage++)
		{
			if (m_aStimulatedMs[stage] > last)
				last = m_aStimulatedMs[stage];
		}

		if (nowMs - last < SKM_AlertTuning.GetHoldMs(m_eStage))
			return;

		// 下がった先の段階も、そこから数え直して、保つ時間だけ留まる。一気に平時まで落とさない
		SKM_EAlertStage lower = m_eStage - 1;
		if (m_aStimulatedMs[lower] < nowMs)
			m_aStimulatedMs[lower] = nowMs;

		SetStage(lower, SKM_EAlertReason.DECAY);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetStage(SKM_EAlertStage stage, SKM_EAlertReason reason)
	{
		string entry = string.Format("%1>%2:%3", typename.EnumToString(SKM_EAlertStage, m_eStage), typename.EnumToString(SKM_EAlertStage, stage), typename.EnumToString(SKM_EAlertReason, reason));
		m_eStage = stage;
		m_eLastReason = reason;
		m_aHistory.Insert(entry);
		if (m_aHistory.Count() > HISTORY_MAX)
			m_aHistory.RemoveOrdered(0);

		SKM_Log.Line(string.Format("STAGE,%1,squad=%2", entry, m_sLabel));
	}
}
