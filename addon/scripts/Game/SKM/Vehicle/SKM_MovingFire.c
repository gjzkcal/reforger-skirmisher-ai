//! 自分の車体が速く動いている間、車両の砲手が、砲が目標を向ききらないうちに撃つのを防ぐ。
//! 本体は、目標の見える向きが毎秒約10度より速く変わると、10度までのずれを許して撃つ。車体の回る速さもここに入るので、
//! 砲塔が目標を追えていても、砲がまだ別の向きを向いているうちに撃つ (1.9.0.42、2026-12-31)
class SKM_MovingFire
{
	// 下限がないと、揺れる砲が狭い角度に入るのを待ち、撃つ弾が約半分に減る。当たる弾は増えない (300 m、1.9.0.42、2026-12-31)
	static const float MIN_TOLERANCE_DEG = 1;

	// 本体が、10度までのずれを許し始める速さ (SCR_AIGetAimErrorOffset.GetAngularSpeedFactor の中の値で、外から読めない)
	protected static const float FAST_RAD = 0.17;

	//------------------------------------------------------------------------------------------------
	//! 本体が許したずれが広すぎるか。相手の動きだけでも速すぎるときは、本体のままにする
	static bool IsCausedByOwnHull(notnull IEntity shooter, notnull IEntity target)
	{
		if (!Replication.IsServer() || !SKM_Settings.Get().m_bVehicle || !SKM_AimSpread.IsVehicleGunner(shooter))
			return false;

		// 飛んでいる間は、ほぼずっと速く動く。銃手が撃てなくなるおそれがあるので、本体のままにする
		IEntity hull = shooter.GetRootParent();
		if (hull.FindComponent(HelicopterControllerComponent) || hull.FindComponent(AirplaneControllerComponent))
			return false;

		Physics physics = target.GetRootParent().GetPhysics();
		if (!physics)
			return true;

		vector toTarget = target.GetOrigin() - shooter.GetOrigin();
		return (toTarget * physics.GetVelocity()).Length() < FAST_RAD * toTarget.LengthSq();
	}
}
