//! 部品だけで狙いを見るケースでは、砲手の席を見せない
modded class SKM_GunnerSeat
{
	//------------------------------------------------------------------------------------------------
	override void AddOpen(notnull Vehicle vehicle, vector from, notnull SKM_ShellPower power, notnull array<SKM_ArmorHit> outOpen)
	{
		SKMT_WeakSpotCase spotCase = SKMT_WeakSpotCase.Cast(SKMT_Runner.GetCurrentCase());
		if (!spotCase || spotCase.SeesGunner())
			super.AddOpen(vehicle, from, power, outOpen);
	}

	//------------------------------------------------------------------------------------------------
	static int SKMT_GetRank(EWeaponType type)
	{
		return GetRank(type);
	}
}
