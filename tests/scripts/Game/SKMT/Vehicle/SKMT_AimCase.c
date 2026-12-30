//! 車両の砲で車両を撃つときに、狙う点が大きすぎても、狙いのずれの幅と、撃ってよいとみる角度が、上限の大きさの点と同じになるか (AIM_*)。
//! AIM_CAP と AIM_OFF では、上限を下げて、本体の車両の点を、大きすぎる点に見せる。AIM_OFF で、機能を切ると幅がそのままなのを見る。
//! AIM_NORMAL では、上限を下げずに、本体の車両を撃つときの幅が変わらないのを見る
class SKMT_AimCase : SKMT_CannonSiteCase
{
	static const float LOW_LIMIT = 0.1;

	protected static const ResourceName TARGET = "{C012BB3488BEA0C2}Prefabs/Vehicles/Wheeled/BTR70/BTR70.et";
	protected static const int WAIT_MS = 90000;
	protected static const int NOTES = 3;
	protected static const float NEAR = 0.001;
	// 戦車の Mod の車両にある、大きすぎる点
	protected static const float BIG_DIMENSION = 3;
	protected static const float VANILLA_DIMENSION = 0.5;

	protected IEntity m_Walker;
	protected int m_iNotes;
	protected string m_sWrong;

	//------------------------------------------------------------------------------------------------
	bool LowersLimit()
	{
		return m_sName != "AIM_NORMAL";
	}

	//------------------------------------------------------------------------------------------------
	override protected bool IsFeatureOn()
	{
		return m_sName != "AIM_OFF";
	}

	//------------------------------------------------------------------------------------------------
	override protected ResourceName GetTargetPrefab()
	{
		return TARGET;
	}

	//------------------------------------------------------------------------------------------------
	//! 書き換えたクラスが、狙いの幅を決めるたびに呼ぶ。本体は、幅を、点の大きさの2倍にする
	void NoteBounds(notnull SCR_AIGetAimErrorOffset node, IEntity shooter, notnull AimPoint point, float width, float height, float deg, float distance)
	{
		if (!m_Walker || shooter != m_Gunner || m_iNotes >= NOTES)
			return;

		float vanillaWidth = point.GetDimension() * 2;
		float expected = vanillaWidth;
		if (m_sName == "AIM_CAP")
			expected = LOW_LIMIT * 2;

		float expectedDeg = Math.Atan2(expected, distance) * Math.RAD2DEG;
		float walkerWidth = node.SKMT_GetWidth(m_Walker, point);
		float driverWidth = node.SKMT_GetWidth(m_Shooter.GetPilot(), point);
		SKMT_Log.Line(string.Format("AIM,%1,dimension=%2,width=%3,height=%4,deg=%5,expectedDeg=%6,walker=%7,driver=%8", m_sName, point.GetDimension(), width, height, deg, expectedDeg, walkerWidth, driverWidth));
		m_iNotes++;
		if (Math.AbsFloat(width - expected) > NEAR || Math.AbsFloat(height - expected) > NEAR || Math.AbsFloat(deg - expectedDeg) > NEAR)
			m_sWrong = "wrong spread";
		// 歩いている兵士と、車両に乗っていても銃座にいない兵士の射撃は、変えない
		else if (Math.AbsFloat(walkerWidth - vanillaWidth) > NEAR || Math.AbsFloat(driverWidth - vanillaWidth) > NEAR)
			m_sWrong = "changed the spread of a soldier who is not a vehicle gunner";
	}

	//------------------------------------------------------------------------------------------------
	override protected void Watch()
	{
		if (!m_Walker)
			m_Walker = SpawnAt(CREW_US, OnGround(m_Shooter.GetOrigin() - m_Shooter.GetTransformAxis(2) * 10));

		if (m_iNotes < NOTES && m_iClockMs < WAIT_MS)
			return;

		if (m_iNotes < NOTES)
			Fail("gunner never aimed");
		else if (m_sWrong != string.Empty)
			Fail(m_sWrong);
		else if (m_sName == "AIM_NORMAL")
			CheckLimits();
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	//! 上限を下げないときの割合。兵士を狙うときと、目標がないときは、大きすぎる点でも変えない
	protected void CheckLimits()
	{
		BaseTarget target = GetCombat().GetCurrentTarget();
		// 銃手の知覚には、同じ車両の運転手も、味方の兵士の目標として入っている
		PerceptionComponent perception = PerceptionComponent.Cast(m_Gunner.FindComponent(PerceptionComponent));
		BaseTarget soldier = perception.FindTargetPerceptionObject(m_Shooter.GetPilot());
		if (!target || !soldier)
			Fail("no target to ask about");
		else if (SKM_AimSpread.GetScale(m_Gunner, target, VANILLA_DIMENSION) != 1
			|| Math.AbsFloat(SKM_AimSpread.GetScale(m_Gunner, target, BIG_DIMENSION) - VANILLA_DIMENSION / BIG_DIMENSION) >= NEAR)
			Fail("wrong limit");
		else if (SKM_AimSpread.GetScale(m_Gunner, soldier, BIG_DIMENSION) != 1 || SKM_AimSpread.GetScale(m_Gunner, null, BIG_DIMENSION) != 1)
			Fail("limited without a vehicle target");
		else
			Finish();
	}
}
