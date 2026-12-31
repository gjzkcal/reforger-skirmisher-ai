//! 車両の銃座から車両を撃つときに、狙う点が大きすぎる車両で、狙いのずれも大きくなりすぎるのを防ぐ。
//! 本体は、狙う点の大きさに比例して狙いをずらし、砲がその幅まで向けば撃つ。戦車の Mod には、点の大きさが 3 の車両があり、ずれも6倍になる。
//! 150 m 先の戦車を撃つと、本体が決めたずれは、中央値が 3.2 m、最大で 18.2 m だった (1.9.0.42、2026-12-30)
class SKM_AimSpread
{
	// 本体の車両の点は、どれもこれ以下 (1.9.0.42、2026-12-30 に、本体の prefab と設定で確かめた)。本体の車両を撃つときの精度は変わらない
	static const float MAX_DIMENSION = 0.5;

	//------------------------------------------------------------------------------------------------
	//! \return 狙う点の大きさに掛ける割合。変えなくてよければ 1
	static float GetScale(notnull IEntity shooter, BaseTarget target, float dimension, float limit = MAX_DIMENSION)
	{
		if (dimension <= limit || !Replication.IsServer() || !SKM_Settings.Get().m_bVehicle)
			return 1;

		if (!target || !Vehicle.Cast(target.GetTargetEntity()) || !IsVehicleGunner(shooter))
			return 1;

		return limit / dimension;
	}

	//------------------------------------------------------------------------------------------------
	//! 三脚に載せた機関銃など、車両でない銃座は除く
	static bool IsVehicleGunner(notnull IEntity shooter)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(shooter);
		if (!character || !character.IsInVehicle() || !Vehicle.Cast(shooter.GetRootParent()))
			return false;

		return TurretCompartmentSlot.Cast(character.GetCompartmentAccessComponent().GetCompartment()) != null;
	}

	//------------------------------------------------------------------------------------------------
	//! \return 車両の銃座の砲手が使う砲塔。砲手でないか、武器のない砲塔なら null
	static TurretControllerComponent GetTurret(notnull IEntity shooter)
	{
		if (!IsVehicleGunner(shooter))
			return null;

		BaseCompartmentSlot seat = ChimeraCharacter.Cast(shooter).GetCompartmentAccessComponent().GetCompartment();
		TurretControllerComponent turret = TurretControllerComponent.Cast(seat.GetController());
		if (!turret || !turret.GetWeaponManager())
			return null;

		return turret;
	}

	//------------------------------------------------------------------------------------------------
	//! 腕前ごとの、狙いのずれの大きさ。本体の GetRandomFactor が使う値で、外から読めない (1.9.0.42、2026-12-30)
	static float GetSigma(EAISkill skill)
	{
		switch (skill)
		{
			case EAISkill.NOOB: return 4;
			case EAISkill.ROOKIE: return 2;
			case EAISkill.REGULAR: return 1;
			case EAISkill.VETERAN: return 0.5;
			case EAISkill.EXPERT: return 0.25;
		}

		return 0;
	}
}
