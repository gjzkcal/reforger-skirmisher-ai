//! ミッションヘッダーに、この Mod の設定を足す
modded class SCR_MissionHeader
{
	// WARNING: 設定を、1つのオブジェクトにまとめない (ref SKM_Settings など)。サーバーの設定ファイル (config.json) から
	// 作られるオブジェクトには defvalue が入らず、書かなかった項目が、すべて 0 (無効) になる (2026-12-26、1.9.0.42)
	[Attribute(defvalue: "1", uiwidget: UIWidgets.CheckBox, desc: "Vehicle crews stay in their vehicles unless they can no longer fight.", category: "Skirmisher AI")]
	bool m_bSKM_Vehicle;

	[Attribute(defvalue: "1", uiwidget: UIWidgets.CheckBox, desc: "Soldiers stay quiet until the enemy knows where they are.", category: "Skirmisher AI")]
	bool m_bSKM_Voice;

	[Attribute(defvalue: "1", uiwidget: UIWidgets.CheckBox, desc: "Squads that expect contact avoid roads, move in a staggered column, keep their weapons raised and, once the enemy is thought to be near, move from cover to cover.", category: "Skirmisher AI")]
	bool m_bSKM_Movement;

	[Attribute(defvalue: "1", uiwidget: UIWidgets.CheckBox, desc: "Squads take cover before opening fire, and hide when hit by an unseen shooter.", category: "Skirmisher AI")]
	bool m_bSKM_Engagement;

	//------------------------------------------------------------------------------------------------
	bool SKM_IsAnyDisabled()
	{
		return !m_bSKM_Vehicle || !m_bSKM_Voice || !m_bSKM_Movement || !m_bSKM_Engagement;
	}
}
