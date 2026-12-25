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
	SHOT_AT,	//!< 撃たれた (至近弾、近くへの着弾、敵からの被弾)
	FIRING,		//!< 撃ち始めた
	SHOUT_HEARD,	//!< 近くの味方の分隊が撃たれて、叫んだ
	HEADING_TO_FIGHT,	//!< 味方が戦っている場所が、目的地になっている
	NEAR_FIGHT,	//!< 味方が戦っている場所へ向かっていて、そこに近づいた
	DECAY		//!< 時間がたって、1段下がった
}

//! 露呈が、立った理由と、解けた理由。ログと、テストの判定に使う
enum SKM_EExposeReason
{
	NONE = 0,
	SHOT_AT,	//!< 撃たれた
	FIRED,		//!< 自分から撃ち、その音で位置を知られる距離の中に、敵がいた
	MOVED,		//!< 解けた。露呈した位置から、離れた
	COVERED		//!< 解けた。遮蔽物に隠れたまま、時間がたった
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
	//! 撃たれた分隊の叫び声が、味方の分隊に届く距離。分隊長どうし (分隊長がいなければ、兵士の位置の平均) の距離で測る
	static float s_fShoutRangeM = 100;
	//! 戦闘の場所の広さ。目的地が、記録した戦闘の場所からこの距離の中なら「戦闘中の場所が目的地」(警戒)、
	//! 分隊自身がこの距離の中に入ったら「近づいた」(接敵間近)。記録するのは、味方が交戦した位置で、敵は、その先にいる
	static float s_fFightAreaM = 300;
	//! 戦闘の場所の記録を、最後に交戦が確かめられてから、残す時間
	static int s_iFightSiteKeepMs = 600000;

	// 自分から撃ったときに、位置を知られる距離。分隊が知っている敵か、撃つ兵士が狙っている相手が、この中にいれば、露呈する。
	// 本体が銃声を伝える距離 (サプレッサー付き 100 m、そのほか 500 m) より、短くしてある。聞こえることと、位置が分かることは、別のため
	//! サプレッサーを付けた武器
	static float s_fExposeSuppressedM = 50;
	//! 小銃、拳銃、狙撃銃
	static float s_fExposeSmallArmsM = 200;
	//! 機関銃、対戦車火器、てき弾発射機、機関砲
	static float s_fExposeHeavyM = 400;
	//! 露呈した位置から、これより離れたら、露呈が解ける
	static float s_fUnexposeMoveM = 50;
	//! 最後のきっかけの後、遮蔽物に隠れたまま、この時間がたったら、露呈が解ける
	static int s_iUnexposeCoverMs = 30000;

	//------------------------------------------------------------------------------------------------
	//! 敵が、これより近ければ、撃てる位置を探さずに、その場で撃つ
	static float s_fFireAtOnceM = 50;
	//! 敵を見つけてから、全員が撃てる位置に着くのを待つ上限。撃つ位置へ出る動きも含む
	static int s_iPrepareMaxMs = 15000;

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
	protected static const int HISTORY_MAX = 16;

	protected SKM_EAlertStage m_eStage = SKM_EAlertStage.CALM;
	// 段階とは別の軸。待ち伏せ中の分隊は、接敵間近でも露呈していない
	protected bool m_bExposed;
	// 今の段階を保つ時間を、数え始めた時刻。今の段階以上のきっかけがあるたびに、数え直す。
	// 今の段階より低いきっかけ (交戦の間に聞いた、遠くの銃声など) では、数え直さない
	protected float m_fHoldSinceMs;
	protected SKM_EAlertReason m_eLastReason;
	protected ref array<string> m_aHistory = {};
	protected ref array<float> m_aHistoryMs = {};
	protected string m_sLabel;
	// 届いたきっかけの理由を、ビットで持つ。今の段階以下のきっかけは、段階を変えないので、移り変わりの記録には残らない。
	// 届くはずのないきっかけが届いていないかを、テストが見分けるのに使う
	protected int m_iReceivedReasons;
	// 味方に伝える処理 (叫び声、戦闘の場所の記録) を、次に行ってよい時刻。撃ち合いの間、きっかけは1秒に何度も届くので、間引く
	protected float m_fNextShoutMs;
	protected float m_fNextFightReportMs;
	// 最後に、露呈のきっかけがあったときの、分隊の位置と時刻。露呈している間、きっかけのたびに更新する
	protected vector m_vExposedPos;
	// 敵がいそうな所と、それを覚えた時刻。敵の姿を知らない間の、隠れる向きに使う
	protected vector m_vDangerPos;
	protected float m_fDangerMs;
	protected bool m_bDangerFromFriend;
	// 2秒おきの判定の、その時点の値。外から、後で読み直すと、分隊が動いた後の値になり、判定が早すぎたか、遅すぎたかが分からない
	protected float m_fUnexposedAtM = -1;
	protected float m_fFiringEnemyM = -1;
	protected float m_fExposedMs;
	protected SKM_EExposeReason m_eExposeReason;
	// 露呈している分隊が、遮蔽物に隠れ始めた時刻。隠れていない間と、露呈していない間は、負の値
	protected float m_fHidingSinceMs = -1;
	// 声を出した回数と、止めた回数。止めた回数は、本体が判定を見た回数で、1つの声につき、2回数えることがある
	protected int m_iVoicesSpoken;
	protected int m_iVoicesSilenced;
	// 時間による下がり方を、最後に進めた時刻。分隊が休止している間は、進まない
	protected float m_fLastUpdateMs = -1;

	// 下がり方の更新が、これより長く止まっていたら、休止していると見る。更新は、2秒おき
	protected static const float UPDATE_STALE_MS = 10000;

	//------------------------------------------------------------------------------------------------
	//! 時間による下がり方の更新 (Update) が、最近、動いているか。休止している分隊と、まだ一度も更新していない分隊では、偽
	bool IsUpdatedRecently(float nowMs)
	{
		return m_fLastUpdateMs >= 0 && nowMs - m_fLastUpdateMs <= UPDATE_STALE_MS;
	}

	//------------------------------------------------------------------------------------------------
	//! 味方に伝える処理の、どちらかを、今、行えるか。行えない間は、伝える先を調べる前に、戻れる
	bool HasShareSlot(float nowMs)
	{
		return nowMs >= m_fNextShoutMs || nowMs >= m_fNextFightReportMs;
	}

	//------------------------------------------------------------------------------------------------
	//! 今、叫んでよいか。よければ、次に叫べる時刻を、intervalMs だけ先に進める
	bool TakeShoutSlot(float nowMs, float intervalMs)
	{
		if (nowMs < m_fNextShoutMs)
			return false;

		m_fNextShoutMs = nowMs + intervalMs;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 今、戦闘の場所を記録してよいか。よければ、次に記録できる時刻を、intervalMs だけ先に進める
	bool TakeFightReportSlot(float nowMs, float intervalMs)
	{
		if (nowMs < m_fNextFightReportMs)
			return false;

		m_fNextFightReportMs = nowMs + intervalMs;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! その理由のきっかけが、段階を変えたかどうかに関わらず、一度でも届いたか
	bool HasReceived(SKM_EAlertReason reason)
	{
		return (m_iReceivedReasons & (1 << reason)) != 0;
	}

	//------------------------------------------------------------------------------------------------
	//! ログで、分隊を見分けるための名前が、付いているか
	bool HasLabel()
	{
		return !m_sLabel.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	void SetLabel(string label)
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
	//! 露呈が、最後に立った、または解けた理由
	SKM_EExposeReason GetExposeReason()
	{
		return m_eExposeReason;
	}

	//------------------------------------------------------------------------------------------------
	//! 敵の銃声がした所を覚える。位置は、おおよそなので、使う側は、方向だけを使う
	void SetDangerPos(vector pos)
	{
		m_vDangerPos = pos;
		m_fDangerMs = GetGame().GetWorld().GetWorldTime();
		m_bDangerFromFriend = false;
	}

	//------------------------------------------------------------------------------------------------
	//! 味方が戦っている所を覚える。敵ではなく、味方の位置なので、自分で聞いた銃声があれば、そちらを残す。
	//! 前に覚えた味方の戦闘は、新しいものに置き換える
	void SetFriendlyFightPos(vector pos)
	{
		vector known;
		if (GetDangerPos(known) && !m_bDangerFromFriend)
			return;

		SetDangerPos(pos);
		m_bDangerFromFriend = true;
	}

	//------------------------------------------------------------------------------------------------
	bool GetDangerPos(out vector pos)
	{
		pos = m_vDangerPos;
		return pos != vector.Zero && GetGame().GetWorld().GetWorldTime() - m_fDangerMs <= SKM_AlertTuning.s_iContactNearHoldMs;
	}

	//------------------------------------------------------------------------------------------------
	//! 敵が撃った所。味方が戦っている所しか覚えていないか、maxAgeMs より前に聞いたものなら、false
	bool GetEnemyFirePos(out vector pos, float maxAgeMs)
	{
		return GetDangerPos(pos) && !m_bDangerFromFriend && GetGame().GetWorld().GetWorldTime() - m_fDangerMs <= maxAgeMs;
	}

	//------------------------------------------------------------------------------------------------
	vector GetExposedPos()
	{
		return m_vExposedPos;
	}

	//------------------------------------------------------------------------------------------------
	//! 離れたことで露呈が解けた時点の、露呈した位置からの距離 (m)。まだ、離れて解けたことがなければ、負の値
	float GetUnexposedAtM()
	{
		return m_fUnexposedAtM;
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士が撃ったときに、位置を知られる距離と比べた、敵までの距離 (m) のうち、いちばん短いもの。
	//! 敵は、分隊が知っている敵と、撃つ兵士が狙っている相手。どちらもいない状態でしか撃っていなければ、負の値
	float GetFiringEnemyM()
	{
		return m_fFiringEnemyM;
	}

	//------------------------------------------------------------------------------------------------
	void NoteFiringEnemy(float distM)
	{
		if (m_fFiringEnemyM < 0 || distM < m_fFiringEnemyM)
			m_fFiringEnemyM = distM;
	}

	//------------------------------------------------------------------------------------------------
	float GetExposedMs()
	{
		return m_fExposedMs;
	}

	//------------------------------------------------------------------------------------------------
	//! 露呈のきっかけを伝える。すでに露呈していれば、位置と時刻だけを、新しくする
	void Expose(SKM_EExposeReason reason, vector pos, float nowMs)
	{
		m_vExposedPos = pos;
		m_fExposedMs = nowMs;
		if (m_bExposed)
			return;

		m_bExposed = true;
		m_eExposeReason = reason;
		m_fHidingSinceMs = -1;
		SKM_Log.Line(string.Format("EXPOSED,1:%1,squad=%2", typename.EnumToString(SKM_EExposeReason, reason), m_sLabel));
	}

	//------------------------------------------------------------------------------------------------
	//! \param movedM 離れたことで解く (MOVED) ときの、露呈した位置からの距離。ほかの理由では、渡さない
	void Unexpose(SKM_EExposeReason reason, float movedM = -1)
	{
		if (!m_bExposed)
			return;

		m_bExposed = false;
		m_eExposeReason = reason;
		m_fHidingSinceMs = -1;
		if (movedM >= 0)
			m_fUnexposedAtM = movedM;

		SKM_Log.Line(string.Format("EXPOSED,0:%1,squad=%2", typename.EnumToString(SKM_EExposeReason, reason), m_sLabel));
	}

	//------------------------------------------------------------------------------------------------
	//! 露呈している分隊が、今、遮蔽物に隠れているかを伝える。隠れ始めた時刻を覚え、隠れるのをやめたら、忘れる
	void TrackHiding(bool hiding, float nowMs)
	{
		if (!hiding)
			m_fHidingSinceMs = -1;
		else if (m_fHidingSinceMs < 0)
			m_fHidingSinceMs = nowMs;
	}

	//------------------------------------------------------------------------------------------------
	//! 遮蔽物に隠れ始めた時刻。隠れていなければ、負の値
	float GetHidingSinceMs()
	{
		return m_fHidingSinceMs;
	}

	//------------------------------------------------------------------------------------------------
	void CountVoice(bool spoken)
	{
		if (spoken)
			m_iVoicesSpoken++;
		else
			m_iVoicesSilenced++;
	}

	//------------------------------------------------------------------------------------------------
	int GetVoicesSpoken()
	{
		return m_iVoicesSpoken;
	}

	//------------------------------------------------------------------------------------------------
	int GetVoicesSilenced()
	{
		return m_iVoicesSilenced;
	}

	//------------------------------------------------------------------------------------------------
	//! 最後に段階が変わった理由
	SKM_EAlertReason GetLastReason()
	{
		return m_eLastReason;
	}

	//------------------------------------------------------------------------------------------------
	//! 段階の移り変わりの記録 (古い順。"CALM>WARY:GUNSHOT_FAR" の形) と、それぞれが起きた時刻。新しいものから HISTORY_MAX 件だけ残す
	void GetHistory(notnull array<string> outHistory, array<float> outTimesMs = null)
	{
		outHistory.Copy(m_aHistory);
		if (outTimesMs)
			outTimesMs.Copy(m_aHistoryMs);
	}

	//------------------------------------------------------------------------------------------------
	//! きっかけを伝える。今の段階より高ければ、その段階に上げる。今の段階と同じなら、保つ時間を数え直す
	void Stimulate(SKM_EAlertStage stage, SKM_EAlertReason reason, float nowMs)
	{
		m_iReceivedReasons |= 1 << reason;
		if (stage <= SKM_EAlertStage.CALM || stage < m_eStage)
			return;

		m_fHoldSinceMs = nowMs;
		if (stage > m_eStage)
			SetStage(stage, reason, nowMs);
	}

	//------------------------------------------------------------------------------------------------
	//! 時間による下がり方を進める。分隊ごとに、数秒おきに呼ぶ
	void Update(float nowMs)
	{
		m_fLastUpdateMs = nowMs;
		if (m_eStage == SKM_EAlertStage.CALM)
			return;

		if (nowMs - m_fHoldSinceMs < SKM_AlertTuning.GetHoldMs(m_eStage))
			return;

		// 下がった先の段階も、そこから数え直して、保つ時間だけ留まる。一気に平時まで落とさない
		m_fHoldSinceMs = nowMs;
		SetStage(m_eStage - 1, SKM_EAlertReason.DECAY, nowMs);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetStage(SKM_EAlertStage stage, SKM_EAlertReason reason, float nowMs)
	{
		string entry = string.Format("%1>%2:%3", typename.EnumToString(SKM_EAlertStage, m_eStage), typename.EnumToString(SKM_EAlertStage, stage), typename.EnumToString(SKM_EAlertReason, reason));
		m_eStage = stage;
		m_eLastReason = reason;
		m_aHistory.Insert(entry);
		m_aHistoryMs.Insert(nowMs);
		if (m_aHistory.Count() > HISTORY_MAX)
		{
			m_aHistory.RemoveOrdered(0);
			m_aHistoryMs.RemoveOrdered(0);
		}

		SKM_Log.Line(string.Format("STAGE,%1,squad=%2", entry, m_sLabel));
	}
}
