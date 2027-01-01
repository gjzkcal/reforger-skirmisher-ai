//! 本体には戦車砲がないので、機関砲を、威力の大きい主砲に見せられるようにする。敵までの距離も、別の値に見せられる。
//! 徒歩の敵を、車両に乗ったように見せられる
modded class SKM_CrowdFire
{
	static bool s_bSKMT_FakeMainGun;
	// 0 なら、本当の距離
	static float s_fSKMT_DistanceM;
	static bool s_bSKMT_Boarded;

	//------------------------------------------------------------------------------------------------
	static override bool IsMainGun(BaseWeaponComponent weapon)
	{
		if (s_bSKMT_FakeMainGun)
			return SKM_AmmoChoice.IsCannon(weapon);

		return super.IsMainGun(weapon);
	}

	//------------------------------------------------------------------------------------------------
	static override bool IsOnFoot(BaseTarget target)
	{
		return !s_bSKMT_Boarded && super.IsOnFoot(target);
	}

	//------------------------------------------------------------------------------------------------
	override protected float GetDistance(notnull IEntity shooter, notnull BaseTarget target)
	{
		if (s_fSKMT_DistanceM > 0)
			return s_fSKMT_DistanceM;

		return super.GetDistance(shooter, target);
	}

	//------------------------------------------------------------------------------------------------
	float SKMT_GetDistance(notnull IEntity shooter, notnull BaseTarget target)
	{
		return super.GetDistance(shooter, target);
	}
}
