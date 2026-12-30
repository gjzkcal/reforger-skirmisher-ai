//! AI が使える車両に付くコンポーネント。車両か、乗っている兵士が撃たれたことを、車両ごとに記録する。
//! 記録を、分隊の側ではなく、車両の側に持つ。分隊が戦闘の行動を選んでいない間の被弾や、
//! 別の分隊の兵士が同乗しているときの被弾も、同じ記録に集めるため
modded class SCR_AIVehicleUsageComponent
{
	protected bool m_SKM_bShot;
	protected ref ScriptInvokerVoid m_SKM_OnShot;

	//------------------------------------------------------------------------------------------------
	protected override void EOnInit(IEntity owner)
	{
		super.EOnInit(owner);

		// 設定は見ない。ここが呼ばれる時点では、ミッションの設定を、まだ読んでいないことがある。
		// 記録するだけなら、AI の動きは変わらない。設定は、記録を使う側 (SKM_VehicleCrewHold) が見る
		if (m_DamageManager)
			m_DamageManager.GetOnDamage().Insert(SKM_OnVehicleDamage);

		SKM_ArmorMaps.OnSpawned(owner);
	}

	//------------------------------------------------------------------------------------------------
	protected void ~SCR_AIVehicleUsageComponent()
	{
		if (m_DamageManager)
			m_DamageManager.GetOnDamage().Remove(SKM_OnVehicleDamage);
	}

	//------------------------------------------------------------------------------------------------
	//! 車両か、乗っている兵士が、撃たれたことがあるか。
	//! 一度撃たれた車両は、敵に狙われる的として扱い、その後は、本体と同じく、戦闘が始まった時点で乗組員を降ろす。
	//! 修理や、乗組員の交代では、戻さない
	bool SKM_WasShot()
	{
		return m_SKM_bShot;
	}

	//------------------------------------------------------------------------------------------------
	void SKM_SetShot()
	{
		if (m_SKM_bShot)
			return;

		m_SKM_bShot = true;
		if (m_SKM_OnShot)
			m_SKM_OnShot.Invoke();
	}

	//------------------------------------------------------------------------------------------------
	ScriptInvokerVoid SKM_GetOnShot()
	{
		if (!m_SKM_OnShot)
			m_SKM_OnShot = new ScriptInvokerVoid();

		return m_SKM_OnShot;
	}

	//------------------------------------------------------------------------------------------------
	protected void SKM_OnVehicleDamage(BaseDamageContext damageContext)
	{
		if (SKM_VehicleCrewHold.IsFromWeapon(damageContext.damageType) && !SKM_VehicleCrewHold.IsFromFriend(damageContext, GetOwner()))
			SKM_SetShot();
	}
}
