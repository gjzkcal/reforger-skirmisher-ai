//! 兵士の戦闘のコンポーネント。撃たれたことを、分隊の警戒の段階と、乗っている車両の記録に伝える
modded class SCR_AICombatComponent
{
	//------------------------------------------------------------------------------------------------
	override protected void Event_OnDamage(BaseDamageContext damageContext)
	{
		super.Event_OnDamage(damageContext);

		if (!SKM_VehicleCrewHold.IsFromWeapon(damageContext.damageType))
			return;

		// 味方の誤射や、自分たちの手りゅう弾では、段階を上げない。敵と出会ったことには、ならないため
		if (SKM_IsFromEnemy(damageContext))
			SCR_AIGroupUtilityComponent.SKM_OnShotAt(GetAiAgent());

		// 屋根や装甲のない車両では、車体に当たらずに、乗っている兵士だけが撃たれることがある。
		// 分隊が戦闘の行動を選んでいない間の被弾も記録するために、兵士が生きている間ずっと働く、この場所で見る
		if (m_CurrentVehicle && SKM_Settings.Get().m_bVehicle && !SKM_VehicleCrewHold.IsFromFriend(damageContext, GetOwner()))
			SKM_VehicleCrewHold.MarkShot(m_CurrentVehicle);
	}

	//------------------------------------------------------------------------------------------------
	//! ダメージを与えた相手が、分かっていて、敵か。相手が分からないダメージは、敵からとは見ない
	protected bool SKM_IsFromEnemy(BaseDamageContext damageContext)
	{
		if (!damageContext.instigator)
			return false;

		IEntity instigator = damageContext.instigator.GetInstigatorEntity();
		SCR_ChimeraAIAgent agent = SCR_ChimeraAIAgent.Cast(GetAiAgent());
		return instigator && agent && agent.IsEnemy(instigator);
	}
}
