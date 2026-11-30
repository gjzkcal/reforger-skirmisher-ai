//! 兵士の戦闘のコンポーネント。車内で撃たれたことを、乗っている車両の記録に伝える
modded class SCR_AICombatComponent
{
	//------------------------------------------------------------------------------------------------
	override protected void Event_OnDamage(BaseDamageContext damageContext)
	{
		super.Event_OnDamage(damageContext);

		// 屋根や装甲のない車両では、車体に当たらずに、乗っている兵士だけが撃たれることがある。
		// 分隊が戦闘の行動を選んでいない間の被弾も記録するために、兵士が生きている間ずっと働く、この場所で見る
		if (!m_CurrentVehicle || !SKM_Settings.Get().m_bVehicle)
			return;

		if (SKM_VehicleCrewHold.IsFromWeapon(damageContext.damageType))
			SKM_VehicleCrewHold.MarkShot(GetAiAgent(), m_CurrentVehicle);
	}
}
