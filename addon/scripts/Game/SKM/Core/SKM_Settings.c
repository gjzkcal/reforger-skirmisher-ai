//! 有効にする機能。サーバーの管理者が、ミッションヘッダー (サーバーの設定ファイルの missionHeader) の m_bSKM_ で始まる項目で切り替える
class SKM_Settings
{
	bool m_bVehicle = true;
	bool m_bVoice = true;
	bool m_bMovement = true;
	bool m_bEngagement = true;

	protected static ref SKM_Settings s_Instance;
	// サーバーの設定ファイルで上書きされたヘッダーの値と、そのシナリオの、上書きのない値
	protected static ref SKM_Settings s_Overridden;
	protected static ref SKM_Settings s_BeforeOverride;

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
	// サーバーの設定ファイルの上書きは、最初のミッションヘッダーにしか載らない (https://feedback.bistudio.com/T172515)。
	// 上書きされた項目は覚えておき、後のヘッダーでも、その値を使う。ほかの項目は、シナリオごとの値に従う
	static bool TryApplyHeader(MissionHeader header)
	{
		SCR_MissionHeader scripted = SCR_MissionHeader.Cast(header);
		if (!scripted)
			return false;

		SKM_Settings settings = FromHeader(scripted);

		// 上書きされたかは、渡されたヘッダーだけでは分からないので、シナリオのファイルから読み直したものと比べる
		SCR_MissionHeader original = SCR_MissionHeader.Cast(MissionHeader.ReadMissionHeader(scripted.GetHeaderResourceName()));
		if (original)
		{
			SKM_Settings before = FromHeader(original);
			if (settings.ToLogString() != before.ToLogString())
			{
				s_Overridden = settings;
				s_BeforeOverride = before;
			}
		}

		if (s_Overridden)
			settings = settings.WithOverrides();

		s_Instance = settings;
		SKM_Log.Line("SETTINGS,source=header," + s_Instance.ToLogString());
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static SKM_Settings FromHeader(SCR_MissionHeader header)
	{
		SKM_Settings settings = new SKM_Settings();
		settings.m_bVehicle = header.m_bSKM_Vehicle;
		settings.m_bVoice = header.m_bSKM_Voice;
		settings.m_bMovement = header.m_bSKM_Movement;
		settings.m_bEngagement = header.m_bSKM_Engagement;
		return settings;
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_Settings WithOverrides()
	{
		SKM_Settings settings = new SKM_Settings();
		settings.m_bVehicle = OverriddenOr(m_bVehicle, s_Overridden.m_bVehicle, s_BeforeOverride.m_bVehicle);
		settings.m_bVoice = OverriddenOr(m_bVoice, s_Overridden.m_bVoice, s_BeforeOverride.m_bVoice);
		settings.m_bMovement = OverriddenOr(m_bMovement, s_Overridden.m_bMovement, s_BeforeOverride.m_bMovement);
		settings.m_bEngagement = OverriddenOr(m_bEngagement, s_Overridden.m_bEngagement, s_BeforeOverride.m_bEngagement);
		return settings;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool OverriddenOr(bool value, bool overridden, bool beforeOverride)
	{
		if (overridden != beforeOverride)
			return overridden;

		return value;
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
