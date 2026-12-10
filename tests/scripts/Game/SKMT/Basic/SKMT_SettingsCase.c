//! 設定の読み込み。値をそのまま出し、期待との比較は tools/test.sh がする
class SKMT_SettingsCase : SKMT_Case
{
	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		SKM_Settings s = SKM_Settings.Get();
		SKMT_Log.Line("SETTINGS," + s.ToLogString());
		Finish();
	}
}
