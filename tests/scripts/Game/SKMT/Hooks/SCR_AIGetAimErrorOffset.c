//! 狙いの幅を、ケースに伝える。ほかの兵士が撃つときの幅も、同じ目標と点で聞けるようにする。
//! 本体の車両には、大きすぎる点がないので、上限を下げて、本体の点を大きすぎる点に見せる
modded class SCR_AIGetAimErrorOffset
{
	//------------------------------------------------------------------------------------------------
	override void GetTargetAngularBounds(IEntity shooter, AimPoint targetAimpoint, out vector sizeVectorX, out vector sizeVectorY, out float angularSize, out float distance)
	{
		super.GetTargetAngularBounds(shooter, targetAimpoint, sizeVectorX, sizeVectorY, angularSize, distance);
		SKMT_AimCase aimCase = SKMT_AimCase.Cast(SKMT_Runner.GetCurrentCase());
		if (aimCase)
			aimCase.NoteBounds(this, m_SKM_Target, shooter, targetAimpoint, sizeVectorX.Length(), sizeVectorY.Length(), angularSize, distance);

		SKMT_WeakSpotCase spotCase = SKMT_WeakSpotCase.Cast(SKMT_Runner.GetCurrentCase());
		if (spotCase)
			spotCase.NoteBounds(shooter, m_SKM_Target, sizeVectorX, sizeVectorY);
	}

	//------------------------------------------------------------------------------------------------
	override protected void SKM_MoveAim(notnull IEntity shooter)
	{
		super.SKM_MoveAim(shooter);
		SKMT_WeakSpotCase spotCase = SKMT_WeakSpotCase.Cast(SKMT_Runner.GetCurrentCase());
		if (spotCase)
			spotCase.NoteMoveAsked();
	}

	//------------------------------------------------------------------------------------------------
	// 乱数を決まった値にし、係数を 1 でない別々の値にして、狙いを移した後のずれを、ケースが先に計算できるようにする
	override float GetRandomFactor(EAISkill skill, float mu)
	{
		float value = super.GetRandomFactor(skill, mu);
		if (!SKMT_FixesSpread())
			return value;

		value = SKMT_WeakSpotCase.RANDOM_RIGHT;
		if (m_aSKM_Random.Count() == 2)
			value = SKMT_WeakSpotCase.RANDOM_UP;

		m_aSKM_Random[m_aSKM_Random.Count() - 1] = value;
		return value;
	}

	//------------------------------------------------------------------------------------------------
	override float GetDistanceFactor(float distance)
	{
		float value = super.GetDistanceFactor(distance);
		if (SKMT_FixesSpread())
			return SKMT_WeakSpotCase.FACTOR_DISTANCE;

		return value;
	}

	//------------------------------------------------------------------------------------------------
	override float GetOffsetWeaponTypeFactor(EWeaponType weaponType)
	{
		float value = super.GetOffsetWeaponTypeFactor(weaponType);
		if (SKMT_FixesSpread())
			return SKMT_WeakSpotCase.FACTOR_WEAPON;

		return value;
	}

	//------------------------------------------------------------------------------------------------
	override float GetTargetIlluminationFactor(BaseTarget tgt)
	{
		float value = super.GetTargetIlluminationFactor(tgt);
		if (SKMT_FixesSpread())
			return SKMT_WeakSpotCase.FACTOR_LIGHT;

		return value;
	}

	//------------------------------------------------------------------------------------------------
	protected bool SKMT_FixesSpread()
	{
		SKMT_WeakSpotCase spotCase = SKMT_WeakSpotCase.Cast(SKMT_Runner.GetCurrentCase());
		return spotCase && spotCase.FixesSpread();
	}

	//------------------------------------------------------------------------------------------------
	override protected float SKM_GetMaxDimension()
	{
		SKMT_AimCase aimCase = SKMT_AimCase.Cast(SKMT_Runner.GetCurrentCase());
		if (aimCase && aimCase.LowersLimit())
			return SKMT_AimCase.LOW_LIMIT;

		return super.SKM_GetMaxDimension();
	}

	//------------------------------------------------------------------------------------------------
	float SKMT_GetWidth(notnull IEntity shooter, notnull AimPoint point)
	{
		vector right, up;
		float deg, distance;
		GetTargetAngularBounds(shooter, point, right, up, deg, distance);
		return right.Length();
	}
}
