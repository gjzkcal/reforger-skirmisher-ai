//! 兵士の戦闘のコンポーネント。撃たれたことを、分隊の警戒の段階と、乗っている車両の記録に伝える。自分のそばの茂み越しに、敵を見る。
//! 自動装填の砲の砲手に、装填の間も、目標を保たせる。車両の砲手に、相手の装甲に合った弾の砲を選ばせ、
//! 固まっている歩兵には、戦車の主砲を撃たせる
modded class SCR_AICombatComponent
{
	protected ref SKM_OwnBushSight m_SKM_OwnBush;
	protected ref SKM_ReloadHold m_SKM_ReloadHold;
	protected ref SKM_AmmoChoice m_SKM_AmmoChoice;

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
		SKM_PostponeWhileReloading();
		super.EvaluateWeaponAndTarget(outWeaponEvent, outSelectedTargetChanged, outPrevTarget, outCurrentTarget, outRetreatTargetChanged, outCompartmentChanged);
		SKM_UpdateAmmoChoice();
	}

	//------------------------------------------------------------------------------------------------
	protected void SKM_UpdateAmmoChoice()
	{
		if (!m_SKM_AmmoChoice)
		{
			// 歩兵の機関銃手にも、ここまでは当てはまるので、砲塔の砲手かも見る
			if (!m_SelectedTarget || !SKM_AmmoChoice.CanReplaceFor(m_SelectedTarget, m_SelectedWeaponComp) || !SKM_AimSpread.GetTurret(GetOwner()))
				return;

			m_SKM_AmmoChoice = new SKM_AmmoChoice();
		}

		bool isVisible = m_SelectedTarget && IsTargetVisible(m_SelectedTarget);
		m_SKM_AmmoChoice.Update(GetGame().GetWorld().GetWorldTime(), GetOwner(), m_SelectedTarget, isVisible, m_SelectedWeaponComp);
	}

	//------------------------------------------------------------------------------------------------
	// 本体が控えた武器は書き換えない。書き換えると、本体が選び直すたびに、武器が替わったと数えられる
	override void GetSelectedWeaponAndMagazine(out BaseWeaponComponent outWeaponComp, out int outMuzzleId, out BaseMagazineComponent outMagazineComp)
	{
		super.GetSelectedWeaponAndMagazine(outWeaponComp, outMuzzleId, outMagazineComp);
		BaseWeaponComponent better = SKM_GetBetterGun(outWeaponComp);
		if (!better)
			return;

		outWeaponComp = better;
		outMuzzleId = 0;
		outMagazineComp = better.GetCurrentMagazine();
	}

	//------------------------------------------------------------------------------------------------
	override void GetSelectedWeapon(out BaseWeaponComponent outWeaponComp, out int outMuzzleId)
	{
		super.GetSelectedWeapon(outWeaponComp, outMuzzleId);
		BaseWeaponComponent better = SKM_GetBetterGun(outWeaponComp);
		if (!better)
			return;

		outWeaponComp = better;
		outMuzzleId = 0;
	}

	//------------------------------------------------------------------------------------------------
	// 本体は、ミサイルなら、車両の弱点とされた点を狙う。機関砲に替えたら、機関砲の狙い方にさせる
	override EWeaponType GetSelectedWeaponType()
	{
		EWeaponType type = super.GetSelectedWeaponType();
		BaseWeaponComponent better = SKM_GetReplacement();
		if (better)
			return better.GetWeaponType();

		return type;
	}

	//------------------------------------------------------------------------------------------------
	// 制圧射撃は、敵のいるあたりを、横に広く散らして撃つ。主砲では、どこに落ちるか決まらず、味方が近くにいても撃つ
	// (1.9.0.42、2027-01-01)。敵を見ていれば、目標を選んで撃つ行動が、主砲を使うかを決める
	override void EvaluateSuppressionWeapon(EAIUnitType targetUnitType, float distanceToTarget, out BaseWeaponComponent outWeaponComp, out int outMuzzleId, out BaseMagazineComponent outMagazineComp)
	{
		super.EvaluateSuppressionWeapon(targetUnitType, distanceToTarget, outWeaponComp, outMuzzleId, outMagazineComp);
		if (!SKM_CrowdFire.IsMainGun(outWeaponComp) || SKM_IsOrderedToSuppress() || !Replication.IsServer() || !SKM_Settings.Get().m_bVehicle)
			return;

		TurretControllerComponent turret = SKM_AimSpread.GetTurret(GetOwner());
		if (!turret)
			return;

		outWeaponComp = SKM_AmmoChoice.FindMachineGun(turret);
		outMuzzleId = -1;
		outMagazineComp = null;
		if (!outWeaponComp)
			return;

		outMuzzleId = 0;
		outMagazineComp = outWeaponComp.GetCurrentMagazine();
	}

	//------------------------------------------------------------------------------------------------
	// 命令された場所への制圧射撃は、本体のとおりに撃たせる
	protected bool SKM_IsOrderedToSuppress()
	{
		return m_Utility && SKM_IsOrderToSuppress(m_Utility.GetCurrentAction());
	}

	//------------------------------------------------------------------------------------------------
	// 分隊が自分で始める制圧射撃は、別のクラス (1.9.0.42、2027-01-01 に、本体のスクリプトで確かめた)
	static bool SKM_IsOrderToSuppress(AIActionBase action)
	{
		return SCR_AISuppressBehavior.Cast(action) && !SCR_AISuppressGroupClusterBehavior.Cast(action);
	}

	//------------------------------------------------------------------------------------------------
	//! \return 本体が選んだ武器の代わりに、今、使っている砲。なければ null
	BaseWeaponComponent SKM_GetReplacement()
	{
		return SKM_GetBetterGun(m_SelectedWeaponComp);
	}

	//------------------------------------------------------------------------------------------------
	//! \return 本体が選んだ砲の代わりに使う砲。なければ null
	protected BaseWeaponComponent SKM_GetBetterGun(BaseWeaponComponent plain)
	{
		if (!m_SKM_AmmoChoice || !plain)
			return null;

		return m_SKM_AmmoChoice.GetBetter(plain);
	}

	//------------------------------------------------------------------------------------------------
	// 本体の選び直しを延ばす。本体が、間隔を空けるために「変化なし」で戻る道を通るので、目標も武器も、撃つ行動も、そのまま残る
	// (1.9.0.42、2026-12-30 に、本体のスクリプトと専用サーバーで確かめた)
	protected void SKM_PostponeWhileReloading()
	{
		float nowMs = GetGame().GetWorld().GetWorldTime();
		if (nowMs < m_fNextWeaponTargetEvaluation_ms)
			return;

		if (m_SKM_ReloadHold)
			m_SKM_ReloadHold.Release();

		if (!m_SelectedTarget || !m_AIInfo.HasUnitState(EUnitState.IN_TURRET))
			return;

		// 別の銃座に移った直後は、選んでいる砲が、前の席のもの。本体に、今の席の武器を選ばせる
		if (m_CompartmentAccess.GetCompartment() != m_WeaponEvaluationCompartment)
			return;

		if (!Replication.IsServer() || !SKM_Settings.Get().m_bVehicle)
			return;

		if (m_Utility && SKM_ReloadHold.HasActionForGap(m_Utility))
			return;

		if (!m_SKM_ReloadHold)
			m_SKM_ReloadHold = new SKM_ReloadHold();

		if (!m_SKM_ReloadHold.ShouldKeep(nowMs, m_SelectedTarget, m_SelectedWeaponComp, m_iSelectedMuzzle, m_CompartmentAccess.GetCompartment(), m_WeaponTargetSelector))
			return;

		m_fNextWeaponTargetEvaluation_ms = nowMs + SKM_ReloadHold.POSTPONE_MS;
		SKM_TrackHeldTarget();
	}

	//------------------------------------------------------------------------------------------------
	// 本体は、選び直しのときに、敵が見えなくなったのに気づき、その時の実際の位置を、隠れた場所として覚える。延ばしている間に
	// 気づかせないと、装填が済んだ時の、見ていない位置を覚えて、そこを撃つ (1.9.0.42、2026-12-30)。ここでは、最後に見た位置を覚える
	protected void SKM_TrackHeldTarget()
	{
		bool visible = IsTargetVisible(m_SelectedTarget);
		if (visible == m_SelectedTargetVisible)
			return;

		m_SelectedTargetVisible = visible;
		if (!visible)
			m_SelectedTargetDestinationPos = m_SelectedTarget.GetLastSeenPosition();
	}

	//------------------------------------------------------------------------------------------------
	bool SKM_IsWaitingForReload()
	{
		if (!m_SKM_ReloadHold || !m_SKM_ReloadHold.IsWaiting(GetGame().GetWorld().GetWorldTime(), m_CompartmentAccess.GetCompartment()))
			return false;

		// 待っているのは、本体が選んだ砲の装填。弾の入った別の砲を使うなら、待たずに撃てる
		return !SKM_GetReplacement();
	}

	//------------------------------------------------------------------------------------------------
	//! \return 固まっている歩兵を主砲で撃つときの、弾の爆発の範囲 (m)。そうでなければ 0
	float SKM_GetCrowdRange()
	{
		if (!m_SKM_AmmoChoice)
			return 0;

		return m_SKM_AmmoChoice.GetCrowdRange();
	}

	//------------------------------------------------------------------------------------------------
	//! \return 固まっている歩兵を主砲で撃っていなければ、null
	SKM_CrowdAim SKM_GetCrowdAim()
	{
		if (SKM_GetCrowdRange() <= 0)
			return null;

		return m_SKM_AmmoChoice.GetCrowdAim();
	}

	//------------------------------------------------------------------------------------------------
	bool SKM_IsUnsafeToFire()
	{
		return m_SKM_AmmoChoice && m_SKM_AmmoChoice.IsUnsafe();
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
	bool SKM_UsesOwnBush()
	{
		return m_SKM_OwnBush && m_SKM_OwnBush.IsInUse();
	}

	//------------------------------------------------------------------------------------------------
	//! 見直したことがなければ、null
	SKM_OwnBushSight SKM_GetOwnBush()
	{
		return m_SKM_OwnBush;
	}
}
