//! 兵士の戦闘のコンポーネント。撃たれたことを、分隊の警戒の段階と、乗っている車両の記録に伝える。自分のそばの茂み越しに、敵を見る
modded class SCR_AICombatComponent
{
	protected ref SKM_OwnBushSight m_SKM_OwnBush;

	//------------------------------------------------------------------------------------------------
	override protected void Event_OnDamage(BaseDamageContext damageContext)
	{
		super.Event_OnDamage(damageContext);

		if (!SKM_VehicleCrewHold.IsFromWeapon(damageContext.damageType))
			return;

		// 味方の誤射や、自分たちの手りゅう弾では、段階を上げない。敵と出会ったことには、ならないため
		if (SKM_IsFromEnemy(damageContext))
			SKM_AlertEvents.OnShotAt(GetAiAgent());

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

	//------------------------------------------------------------------------------------------------
	// 目標を選ぶ前に見直す。後にすると、見失ったと決まった敵を、本体が先に外してしまう
	override void EvaluateWeaponAndTarget(out bool outWeaponEvent, out bool outSelectedTargetChanged,
		out BaseTarget outPrevTarget, out BaseTarget outCurrentTarget,
		out bool outRetreatTargetChanged, out bool outCompartmentChanged)
	{
		SKM_UpdateOwnBush();
		super.EvaluateWeaponAndTarget(outWeaponEvent, outSelectedTargetChanged, outPrevTarget, outCurrentTarget, outRetreatTargetChanged, outCompartmentChanged);
	}

	//------------------------------------------------------------------------------------------------
	void SKM_UpdateOwnBush()
	{
		if (!Replication.IsServer() || !SKM_Settings.Get().m_bEngagement || !m_Perception)
			return;

		if (!m_SKM_OwnBush)
			m_SKM_OwnBush = new SKM_OwnBushSight(GetOwner(), m_Perception);

		m_SKM_OwnBush.Update(GetGame().GetWorld().GetWorldTime());
	}

	//------------------------------------------------------------------------------------------------
	bool SKM_IsGunSelected()
	{
		BaseWeaponComponent weapon;
		int muzzleId;
		GetSelectedWeapon(weapon, muzzleId);
		return SKM_OwnBushSight.IsGun(weapon, muzzleId);
	}

	//------------------------------------------------------------------------------------------------
	bool SKM_UsesOwnBush()
	{
		return m_SKM_OwnBush && m_SKM_OwnBush.IsInUse();
	}

	//------------------------------------------------------------------------------------------------
	bool SKM_SeesThroughOwnBush(notnull BaseTarget target)
	{
		return m_SKM_OwnBush && m_SKM_OwnBush.IsSeenThrough(target);
	}

	//------------------------------------------------------------------------------------------------
	bool SKM_CanFireThroughOwnBush(notnull BaseTarget target)
	{
		return m_SKM_OwnBush && m_SKM_OwnBush.CanFireThrough(target);
	}
}
