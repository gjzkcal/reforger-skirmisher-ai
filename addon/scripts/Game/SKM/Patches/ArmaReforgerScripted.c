//! ゲームの開始時に、設定を読み込んで、ログに出す
modded class ArmaReforgerScripted
{
	//------------------------------------------------------------------------------------------------
	override protected void OnMissionSet(MissionHeader mission)
	{
		super.OnMissionSet(mission);

		SKM_Settings.TryApplyHeader(mission);
	}

	//------------------------------------------------------------------------------------------------
	override bool OnGameStart()
	{
		bool result = super.OnGameStart();

		// AI の処理はサーバーでだけ動かす。クライアントでは、設定を読む必要もない
		if (Replication.IsServer())
		{
			SKM_Log.Line("START," + SKM_Settings.Get().ToLogString());
			SKM_FightSites.Clear();
			SKM_ArmorMaps.Restart();
		}

		return result;
	}
}
