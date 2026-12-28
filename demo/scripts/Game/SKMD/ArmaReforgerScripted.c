modded class ArmaReforgerScripted
{
	//------------------------------------------------------------------------------------------------
	override bool OnGameStart()
	{
		bool result = super.OnGameStart();
		// AI の処理は、サーバーでだけ動かす。クライアントで分隊を出すと、サーバーと食い違う
		if (System.IsCLIParam("skmdBattle") && Replication.IsServer())
			GetCallqueue().CallLater(SKMD_Battle.Start, 20000);

		return result;
	}

	//------------------------------------------------------------------------------------------------
	override void OnGameEnd()
	{
		GetCallqueue().Remove(SKMD_Battle.Start);
		SKMD_Battle.Stop();
		super.OnGameEnd();
	}
}
