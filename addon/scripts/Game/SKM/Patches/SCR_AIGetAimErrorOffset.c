//! 狙う場所と、狙いのずれを決める処理。車両の銃座から、狙う点が大きすぎる車両を撃つときに、点の大きさを抑える。
//! 装甲車両を撃つときは、壊したい部品か砲手の席にずっと当たりやすい場所があれば、狙いをそこへ移す。
//! 固まっている歩兵を主砲で撃つときは、狙う高さを下げる
modded class SCR_AIGetAimErrorOffset
{
	protected BaseTarget m_SKM_Target;
	protected ref AimPoint m_SKM_Point;
	protected ref SKM_WeakSpotAim m_SKM_WeakSpot;
	protected vector m_vSKM_Right;
	protected vector m_vSKM_Up;
	protected float m_fSKM_Distance;
	protected ref array<float> m_aSKM_Random = {};

	//------------------------------------------------------------------------------------------------
	override ENodeResult EOnTaskSimulate(AIAgent owner, float dt)
	{
		m_aSKM_Random.Clear();
		m_SKM_Point = null;
		ENodeResult result = super.EOnTaskSimulate(owner, dt);
		if (result != ENodeResult.SUCCESS || !m_SKM_Point || m_aSKM_Random.Count() != 2)
			return result;

		if (SKM_WeakSpotAim.IsTarget(m_SKM_Target))
			SKM_MoveAim(owner.GetControlledEntity());
		else if (m_CombatComponent.SKM_GetCrowdAim())
			SKM_LowerAim(owner.GetControlledEntity());

		return result;
	}

	//------------------------------------------------------------------------------------------------
	// 本体が決めたずれは、外から読めない。決めるのに使った値を控え、同じ式で求める。狙う先を変えても、腕前による差を残すため
	protected void SKM_MoveAim(notnull IEntity shooter)
	{
		float spread = SKM_GetSpread();
		if (!m_SKM_WeakSpot)
			m_SKM_WeakSpot = new SKM_WeakSpotAim();

		vector spot;
		if (m_SKM_WeakSpot.Find(shooter, m_SKM_Target, m_SKM_Point, spread, spot))
			SetVariableOut(PORT_ERROR_OFFSET, spot - m_SKM_Point.GetPosition() + SKM_GetMiss());
	}

	//------------------------------------------------------------------------------------------------
	protected void SKM_LowerAim(notnull IEntity shooter)
	{
		vector spot;
		if (!m_CombatComponent.SKM_GetCrowdAim().FindSpot(shooter, m_SKM_Target, SKM_GetSpread(), m_CombatComponent.SKM_GetCrowdRange(), spot))
			return;

		float chest = m_SKM_Point.GetPosition()[1] - m_SKM_Target.GetTargetEntity().GetOrigin()[1];
		float height = spot[1] - m_SKM_Target.GetLastSeenPosition()[1];
		SetVariableOut(PORT_ERROR_OFFSET, SKM_GetLowered(height - chest));
	}

	//------------------------------------------------------------------------------------------------
	protected vector SKM_GetLowered(float rise)
	{
		return Vector(0, rise, 0) + SKM_GetMiss();
	}

	//------------------------------------------------------------------------------------------------
	protected float SKM_GetScale()
	{
		return AIMING_ERROR_SCALE * GetDistanceFactor(m_fSKM_Distance) * GetOffsetWeaponTypeFactor(m_CombatComponent.GetCurrentWeaponType()) * GetTargetIlluminationFactor(m_SKM_Target);
	}

	//------------------------------------------------------------------------------------------------
	//! 狙いのずれの標準偏差 (m)
	protected float SKM_GetSpread()
	{
		return m_vSKM_Right.Length() * SKM_GetScale() * SKM_AimSpread.GetSigma(m_CombatComponent.GetAISkill());
	}

	//------------------------------------------------------------------------------------------------
	//! 本体が、くじで決めたずれ
	protected vector SKM_GetMiss()
	{
		return (m_vSKM_Right * m_aSKM_Random[0] + m_vSKM_Up * m_aSKM_Random[1]) * SKM_GetScale();
	}

	//------------------------------------------------------------------------------------------------
	override float GetRandomFactor(EAISkill skill, float mu)
	{
		float value = super.GetRandomFactor(skill, mu);
		m_aSKM_Random.Insert(value);
		return value;
	}

	//------------------------------------------------------------------------------------------------
	// 点の大きさを使うメソッドには、目標が渡されない。その前に呼ばれるここで控える
	override AimPoint GetAimPoint(BaseTarget target, EAimPointType aimpointTypes[3])
	{
		m_SKM_Target = target;
		m_SKM_Point = super.GetAimPoint(target, aimpointTypes);
		return m_SKM_Point;
	}

	//------------------------------------------------------------------------------------------------
	// ずれの幅と、撃ってよいとみる角度の、両方がここの大きさから決まる。ずれだけを抑えると、砲が向ききらないうちに撃つ
	override void GetTargetAngularBounds(IEntity shooter, AimPoint targetAimpoint, out vector sizeVectorX, out vector sizeVectorY, out float angularSize, out float distance)
	{
		super.GetTargetAngularBounds(shooter, targetAimpoint, sizeVectorX, sizeVectorY, angularSize, distance);
		float scale = SKM_AimSpread.GetScale(shooter, m_SKM_Target, targetAimpoint.GetDimension(), SKM_GetMaxDimension());
		if (scale != 1)
		{
			sizeVectorX *= scale;
			sizeVectorY *= scale;
			angularSize = Math.Atan2(Math.Tan(angularSize * Math.DEG2RAD) * scale, 1) * Math.RAD2DEG;
		}

		m_vSKM_Right = sizeVectorX;
		m_vSKM_Up = sizeVectorY;
		m_fSKM_Distance = distance;
	}

	//------------------------------------------------------------------------------------------------
	protected float SKM_GetMaxDimension()
	{
		return SKM_AimSpread.MAX_DIMENSION;
	}
}
