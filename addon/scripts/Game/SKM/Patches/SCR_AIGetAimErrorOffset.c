//! 狙いのずれを決める処理。車両の銃座から、狙う点が大きすぎる車両を撃つときに、点の大きさを抑える
modded class SCR_AIGetAimErrorOffset
{
	protected BaseTarget m_SKM_Target;

	//------------------------------------------------------------------------------------------------
	// 点の大きさを使うメソッドには、目標が渡されない。その前に呼ばれるここで控える
	override AimPoint GetAimPoint(BaseTarget target, EAimPointType aimpointTypes[3])
	{
		m_SKM_Target = target;
		return super.GetAimPoint(target, aimpointTypes);
	}

	//------------------------------------------------------------------------------------------------
	// ずれの幅と、撃ってよいとみる角度の、両方がここの大きさから決まる。ずれだけを抑えると、砲が向ききらないうちに撃つ
	override void GetTargetAngularBounds(IEntity shooter, AimPoint targetAimpoint, out vector sizeVectorX, out vector sizeVectorY, out float angularSize, out float distance)
	{
		super.GetTargetAngularBounds(shooter, targetAimpoint, sizeVectorX, sizeVectorY, angularSize, distance);
		float scale = SKM_AimSpread.GetScale(shooter, m_SKM_Target, targetAimpoint.GetDimension(), SKM_GetMaxDimension());
		if (scale == 1)
			return;

		sizeVectorX *= scale;
		sizeVectorY *= scale;
		angularSize = Math.Atan2(Math.Tan(angularSize * Math.DEG2RAD) * scale, 1) * Math.RAD2DEG;
	}

	//------------------------------------------------------------------------------------------------
	protected float SKM_GetMaxDimension()
	{
		return SKM_AimSpread.MAX_DIMENSION;
	}
}
