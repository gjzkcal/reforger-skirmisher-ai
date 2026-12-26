modded class ArmaReforgerScripted
{
	//------------------------------------------------------------------------------------------------
	override bool OnGameStart()
	{
		bool result = super.OnGameStart();
		if (System.IsCLIParam("skmbScenario"))
			GetCallqueue().CallLater(SKMB_Bench.Start, 20000);

		return result;
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(BaseWorld world, float timeslice)
	{
		super.OnUpdate(world, timeslice);
		SKMB_Bench.Tick(timeslice);
	}
}
