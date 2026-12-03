//! 兵士ごとの、声の出し手。敵に位置を知られていない分隊の兵士には、声を出させない
modded class SCR_AICommsHandler
{
	//------------------------------------------------------------------------------------------------
	// 本体は、声を出す前に、これを2回見る。出す側が、声の依頼を作る前に (引数なし)、そして、送る直前に (依頼つき)。
	// 真を返すと、本体は、その声を「省いてよい」と見て、依頼を作らないか、送らずに「済んだ」とする。
	// Behavior Tree は、声が済んだものとして先へ進むので、AI の行動は止まらない (1.9.0.37、2026-12-03 に、本体のスクリプトで確かめた)。
	// SetMuted は使わない。依頼を「失敗」にするので、声を待っている Behavior Tree のノードが、失敗するおそれがある。
	// 被弾と死亡の声は、別の経路 (SCR_CommunicationSoundComponent) で、ここを通らない。撃たれた時点で、位置は知られているので、止めない
	override bool CanBypass(SCR_AITalkRequest request = null)
	{
		if (super.CanBypass(request))
			return true;

		return SKM_Voice.ShouldSilence(m_Agent);
	}

	//------------------------------------------------------------------------------------------------
	// 回線が空くのを待っている声は、本体が、CanBypass を見直さずに送る (本体の Update の、WAITING の分岐。1.9.0.37、
	// 2026-12-03 に、本体のスクリプトで確かめた)。待っている間に、露呈が解けていたら、本体が送る前に、CanBypass のときと同じに「済んだ」にする。
	// 送る処理 (TransmitRequest) の側では、止めない。本体は、何も送らなくても、声の長さの分 (2秒) だけ「送信中」にして、
	// 近くの味方の回線を塞ぐ
	override void Update(float timeSlice)
	{
		if (m_eState == SCR_EAICommunicationState.WAITING && m_CurrentRequest && SKM_Voice.ShouldSilence(m_Agent))
		{
			CompleteRequest(m_CurrentRequest);
			m_CurrentRequest = null;
			SwitchToState(SCR_EAICommunicationState.IDLE);
		}

		super.Update(timeSlice);
	}

	//------------------------------------------------------------------------------------------------
	// 本体が、声を、実際に送るときに通る。声を出した回数を、分隊ごとに数える
	override protected void TransmitRequest(SCR_AITalkRequest rq)
	{
		super.TransmitRequest(rq);
		SKM_Voice.OnSpoken(m_Agent);
	}
}
