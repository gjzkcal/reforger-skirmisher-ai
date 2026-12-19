modded class ArmaReforgerScripted
{
	//------------------------------------------------------------------------------------------------
	override bool OnGameStart()
	{
		bool result = super.OnGameStart();
		if (!System.IsCLIParam("skmtSuite"))
			return result;

		int delay = 20000;
		string p;
		if (System.GetCLIParam("skmtDelay", p) && !p.IsEmpty())
			delay = p.ToInt();

		GetCallqueue().CallLater(SKMT_Runner.Start, delay);
		return result;
	}

	//------------------------------------------------------------------------------------------------
	// ケースの予約は、ケースが持つキューに積むので、ゲームのキューと同じ時間の刻みで、ここから進める
	override void OnUpdate(BaseWorld world, float timeslice)
	{
		super.OnUpdate(world, timeslice);
		SKMT_Runner.Tick(timeslice);
	}
}
