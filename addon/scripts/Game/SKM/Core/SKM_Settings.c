//! 有効にする機能。サーバーの管理者が、ミッションヘッダー (サーバーの設定ファイルの missionHeader) の m_bSKM_ で始まる項目で切り替える
class SKM_Settings
{
	bool m_bVehicle = true;
	bool m_bVoice = true;
	bool m_bMovement = true;
	bool m_bEngagement = true;

	protected static ref SKM_Settings s_Instance;
	protected static bool s_bHeaderApplied;
	protected static ref array<ResourceName> s_aAllEnabledHeaders = {};

	//------------------------------------------------------------------------------------------------
	//! 今の設定を返す。ミッションヘッダーで無効にしていなければ、すべて有効
	static SKM_Settings Get()
	{
		// 後から渡されるヘッダーは、OnMissionSet で取り込む。ここは頻繁に呼ばれるので、読むのは最初だけにする
		if (s_Instance)
			return s_Instance;

		if (!TryApplyHeader(GetGame().GetMissionHeader()))
			TryApplyCLIHeader();

		if (!s_Instance)
			s_Instance = new SKM_Settings();

		return s_Instance;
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
		if (!scripted)
			return false;

		// 何も無効にしていないヘッダーは、設定を書いていないものと見分けられない。取り込んだことにすると、別のシナリオの設定を読まなくなる
		if (!scripted.SKM_IsAnyDisabled())
		{
			if (!s_aAllEnabledHeaders.Contains(scripted.GetHeaderResourceName()))
				s_aAllEnabledHeaders.Insert(scripted.GetHeaderResourceName());

			return false;
		}

		// シナリオが無効にした機能を、管理者が設定ファイルで有効に戻していると、同じシナリオの2回目のヘッダーでは、無効に見える
		if (s_aAllEnabledHeaders.Contains(scripted.GetHeaderResourceName()))
			return false;

		s_Instance = new SKM_Settings();
		s_Instance.m_bVehicle = scripted.m_bSKM_Vehicle;
		s_Instance.m_bVoice = scripted.m_bSKM_Voice;
		s_Instance.m_bMovement = scripted.m_bSKM_Movement;
		s_Instance.m_bEngagement = scripted.m_bSKM_Engagement;
		s_bHeaderApplied = true;
		SKM_Log.Line("SETTINGS,source=header," + s_Instance.ToLogString());
		return true;
	}

	//------------------------------------------------------------------------------------------------
	// ワールドを直接開く起動 (-world) では、ミッションヘッダーがゲームに設定されない。
	// 起動パラメータ -MissionHeader で渡されたヘッダーを、自分で読む (WCS Armaments が同じ扱いをしている)
	protected static void TryApplyCLIHeader()
	{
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
