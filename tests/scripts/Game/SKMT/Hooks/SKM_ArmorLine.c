//! 線の上で足した装甲を、ケースに伝える
modded class SKM_ArmorLine
{
	// 装甲の厚さを読めない車両に見せる
	static bool s_bSKMT_HidesPlates;
	// 調べる面の数の上限。0 なら変えない
	static int s_iSKMT_MaxPlates;
	float m_fSKMT_Armor;
	int m_iSKMT_Soldiers;
	int m_iSKMT_SoldierPlates;
	int m_iSKMT_Repeated;
	protected IEntity m_SKMT_Last;
	protected int m_iSKMT_Collider;
	protected vector m_vSKMT_Start;

	//------------------------------------------------------------------------------------------------
	override protected int GetMaxPlates()
	{
		if (s_iSKMT_MaxPlates > 0)
			return s_iSKMT_MaxPlates;

		return super.GetMaxPlates();
	}

	//------------------------------------------------------------------------------------------------
	override void Trace(vector from, vector to, notnull IEntity vehicle, bool aliveOnly = false)
	{
		m_fSKMT_Armor = 0;
		m_iSKMT_Soldiers = 0;
		m_iSKMT_SoldierPlates = 0;
		m_iSKMT_Repeated = 0;
		m_SKMT_Last = null;
		super.Trace(from, to, vehicle, aliveOnly);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool IsOnSoldier(notnull IEntity entity)
	{
		bool onSoldier = super.IsOnSoldier(entity);
		if (onSoldier)
			m_iSKMT_Soldiers++;

		return onSoldier;
	}

	//------------------------------------------------------------------------------------------------
	override protected void AddPlate(notnull TraceParam trace, vector dir, inout float kinetic, inout float chemical)
	{
		if (s_bSKMT_HidesPlates)
			return;

		// 厚さのない物だけを着た兵士では、足した値に出ない
		if (super.IsOnSoldier(trace.TraceEnt))
			m_iSKMT_SoldierPlates++;

		// 塊の中から引いた線は、進まずに同じ塊に当たる。続きの線の始まりが、決まった幅だけ進んで並ぶ
		if (trace.TraceEnt == m_SKMT_Last && trace.ColliderIndex == m_iSKMT_Collider && vector.Distance(trace.Start, m_vSKMT_Start) < STEP_IN_M * 1.1)
			m_iSKMT_Repeated++;

		m_SKMT_Last = trace.TraceEnt;
		m_iSKMT_Collider = trace.ColliderIndex;
		m_vSKMT_Start = trace.Start;
		super.AddPlate(trace, dir, kinetic, chemical);
		m_fSKMT_Armor = kinetic;
	}
}
