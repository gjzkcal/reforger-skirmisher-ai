//! サーバーの管理者が切り替える設定。ミッションヘッダー (サーバーの設定ファイルの missionHeader) に書く
[BaseContainerProps()]
class SKM_Settings
{
	// WARNING: フィールドに初期値 (= true) を書かない。設定から読んだ値が、初期値で上書きされる
	// (m_bVoice 0 と書いたヘッダーを読んでも、1 のままだった)。new で作るときの既定値は CreateDefault で入れる
	[Attribute(defvalue: "1", uiwidget: UIWidgets.CheckBox, desc: "Vehicle crews stay in their vehicles unless they can no longer fight.")]
	bool m_bVehicle;

	[Attribute(defvalue: "1", uiwidget: UIWidgets.CheckBox, desc: "Soldiers stay quiet until the enemy knows where they are.")]
	bool m_bVoice;

	[Attribute(defvalue: "1", uiwidget: UIWidgets.CheckBox, desc: "Squads that expect contact avoid roads, move in a staggered column, keep their weapons raised and, once the enemy is thought to be near, move from cover to cover.")]
	bool m_bMovement;

	[Attribute(defvalue: "1", uiwidget: UIWidgets.CheckBox, desc: "Squads take cover before opening fire, and hide when hit by an unseen shooter.")]
	bool m_bEngagement;

	protected static ref SKM_Settings s_Instance;
	protected static bool s_bHeaderApplied;
	protected static bool s_bCLIHeaderRead;

	//------------------------------------------------------------------------------------------------
	//! 今の設定を返す。ミッションヘッダーに設定がなければ、すべて有効の既定値
	static SKM_Settings Get()
	{
		if (!s_bHeaderApplied)
			TryApplyHeader(GetGame().GetMissionHeader());

		if (!s_bHeaderApplied)
			TryApplyCLIHeader();

		if (!s_Instance)
			s_Instance = CreateDefault();

		return s_Instance;
	}

	//------------------------------------------------------------------------------------------------
	// 設定を書いていないサーバー用。new では Attribute の defvalue が入らないので、ここで入れる
	protected static SKM_Settings CreateDefault()
	{
		SKM_Settings settings = new SKM_Settings();
		settings.m_bVehicle = true;
		settings.m_bVoice = true;
		settings.m_bMovement = true;
		settings.m_bEngagement = true;
		return settings;
	}

	//------------------------------------------------------------------------------------------------
	//! ミッションヘッダーの設定を取り込む。取り込めたら true
	// 取り込むのは最初の1回だけ。サーバーの設定ファイルの上書きは、最初のミッションヘッダーにしか載らない
	// (ACE Core が同じ扱いをしている。https://feedback.bistudio.com/T172515)
	static bool TryApplyHeader(MissionHeader header)
	{
		if (s_bHeaderApplied)
			return true;

		SCR_MissionHeader scripted = SCR_MissionHeader.Cast(header);
		if (!scripted || !scripted.m_SKM_Settings)
			return false;

		s_Instance = scripted.m_SKM_Settings;
		s_bHeaderApplied = true;
		SKM_Log.Line("SETTINGS,source=header," + s_Instance.ToLogString());
		return true;
	}

	//------------------------------------------------------------------------------------------------
	// ワールドを直接開く起動 (-world) では、ミッションヘッダーがゲームに設定されない。
	// 起動パラメータ -MissionHeader で渡されたヘッダーを、自分で読む (WCS Armaments が同じ扱いをしている)
	protected static void TryApplyCLIHeader()
	{
		if (s_bCLIHeaderRead)
			return;

		s_bCLIHeaderRead = true;
		string path;
		if (!System.GetCLIParam("MissionHeader", path) || path.IsEmpty())
			return;

		TryApplyHeader(MissionHeader.ReadMissionHeader(path));
	}

	//------------------------------------------------------------------------------------------------
	string ToLogString()
	{
		return string.Format("vehicle=%1,voice=%2,movement=%3,engagement=%4", m_bVehicle, m_bVoice, m_bMovement, m_bEngagement);
	}
}
