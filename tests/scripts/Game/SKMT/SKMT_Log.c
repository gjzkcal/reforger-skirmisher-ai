// Skirmisher AI の自動テスト (ローカル専用。公開しない)。
// 起動パラメータ -skmtSuite があるときだけ動く。結果は "SKMT," で始まる行でログに出し、tools/test.sh が読む。
class SKMT_Log
{
	//------------------------------------------------------------------------------------------------
	static void Line(string text)
	{
		Print("SKMT," + text, LogLevel.NORMAL);
	}
}
