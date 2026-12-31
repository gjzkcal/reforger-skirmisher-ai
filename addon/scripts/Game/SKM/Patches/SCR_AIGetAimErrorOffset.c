//! 狙う場所と、狙いのずれを決める処理。車両の銃座から、狙う点が大きすぎる車両を撃つときに、点の大きさを抑える。
//! 装甲車両を撃つときは、壊したい部品か砲手の席にずっと当たりやすい場所があれば、狙いをそこへ移す。
//! 自分の車体が速く動いている間は、砲が目標を向くまで、撃つのを待たせる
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
		if (result == ENodeResult.SUCCESS && m_SKM_Point && m_aSKM_Random.Count() == 2 && SKM_WeakSpotAim.IsTarget(m_SKM_Target))
			SKM_MoveAim(owner.GetControlledEntity());

		return result;
	}

	//------------------------------------------------------------------------------------------------
	// 本体が決めたずれは、外から読めない。決めるのに使った値を控え、同じ式で求める。狙う先を変えても、腕前による差を残すため
	protected void SKM_MoveAim(notnull IEntity shooter)
	{
		float scale = AIMING_ERROR_SCALE * GetDistanceFactor(m_fSKM_Distance) * GetOffsetWeaponTypeFactor(m_CombatComponent.GetCurrentWeaponType()) * GetTargetIlluminationFactor(m_SKM_Target);
		float spread = m_vSKM_Right.Length() * scale * SKM_AimSpread.GetSigma(m_CombatComponent.GetAISkill());
		if (!m_SKM_WeakSpot)
			m_SKM_WeakSpot = new SKM_WeakSpotAim();

		vector spot;
		if (m_SKM_WeakSpot.Find(shooter, m_SKM_Target, m_SKM_Point, spread, spot))
			SetVariableOut(PORT_ERROR_OFFSET, spot - m_SKM_Point.GetPosition() + (m_vSKM_Right * m_aSKM_Random[0] + m_vSKM_Up * m_aSKM_Random[1]) * scale);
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
	// 許す角度は、本体が少し速いとみるときと同じ、ふだんの2倍 (angularSize の半分の2倍) までにする
	override float GetTolerance(IEntity observer, IEntity target, float angularSize, float distance, EWeaponType weaponType)
	{
		float tolerance = super.GetTolerance(observer, target, angularSize, distance, weaponType);
		if (tolerance < MAXIMAL_TOLERANCE || distance < CLOSE_RANGE_THRESHOLD || !SKM_MovingFire.IsCausedByOwnHull(observer, target))
			return tolerance;

		return Math.Min(tolerance, Math.Max(angularSize * GetWeaponTypeFactor(weaponType), SKM_MovingFire.MIN_TOLERANCE_DEG));
	}

	//------------------------------------------------------------------------------------------------
	protected float SKM_GetMaxDimension()
	{
		return SKM_AimSpread.MAX_DIMENSION;
	}
}
