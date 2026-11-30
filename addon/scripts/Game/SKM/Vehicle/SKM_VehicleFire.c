//! 車両の火の段階を、乗組員が降りるかどうかの判断に使える形で答える
class SKM_VehicleFire
{
	//------------------------------------------------------------------------------------------------
	//! 車両が、もうすぐ燃えるか、燃えているか。
	//! 本体は、軽い煙 (SMOKING_LIGHT) から「燃えている」と見る。軽い煙と濃い煙は、時間がたつと収まるので、降りる理由にしない。
	//! 着火しかけ (SMOKING_IGNITING) は、そのまま炎に移る段階なので、ここから降りる。
	//! 炎 (BURNING) まで待つと、乗っている兵士が火のダメージを受け始める
	static bool IsAboutToBurn(IEntity vehicle)
	{
		if (!vehicle)
			return false;

		SCR_DamageManagerComponent damageManager = SCR_DamageManagerComponent.GetDamageManager(vehicle);
		if (!damageManager)
			return false;

		// 本体の判定 (SCR_AIVehicleUsability.VehicleIsOnFire) と同じく、車体のヒットゾーンを見る
		SCR_FlammableHitZone hull = SCR_FlammableHitZone.Cast(damageManager.GetDefaultHitZone());
		if (!hull)
			return false;

		return hull.GetFireState() >= SCR_EBurningState.SMOKING_IGNITING;
	}
}
