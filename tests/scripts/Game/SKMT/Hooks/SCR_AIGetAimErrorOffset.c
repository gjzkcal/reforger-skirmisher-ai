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
