//! 本体の、分隊が車両に乗り切れるかの判定を、Behavior Tree の外から呼べるようにする。
//! 同じ条件を書き写すと、本体やほかの Mod が判定を変えたときに、答えがずれるため
class SKM_CanGroupDriveTest : SCR_AIDecoTestCanGroupDriveVehicle
{
	//------------------------------------------------------------------------------------------------
	bool Test(notnull SCR_AIGroup group)
	{
		return TestFunction(group, null);
	}
}
