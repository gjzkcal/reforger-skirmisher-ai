//! 1発ごとに自動で装填する砲の砲手に、装填の間も、撃っていた装甲車両を狙わせ続ける。砲手1人に1つ
// 本体は、残弾が 0 で、換えの弾倉も持ち物にない砲を、撃てない武器とみる。自動装填の弾は持ち物に入らないので、
// 1発撃つたびに、砲手は目標を捨てて退避の行動に替わり、装填が済んでから、目標を選び直して狙い直す。
// 本体の車両には、こうした砲がない。Mod の戦車では、撃つ間隔が 1.5秒ほど延びていた (1.9.0.42、2026-12-30)
class SKM_ReloadHold
{
	//! 本体の選び直しを、1回に延ばす長さ。目標を失ったときや装填が済んだときに、遅れずに本体に戻す
	static const float POSTPONE_MS = 250;
	// 自動装填は、確かめた戦車で約8秒。弾が尽きた砲は、残弾 0 のまま戻らず、装填中と見分けられないので、時間で諦める
	protected static const float LIMIT_MS = 15000;
	// 弾が入ってから、砲が動き始めるまでに 0.1秒ほどかかる。止まったままの砲を、戻り終えたと見ない
	protected static const float SETTLE_MIN_MS = 300;
	// 狙いに戻るのは、確かめた戦車で 1.5秒まで。揺れる車両の上では、砲が止まって見えないので、時間で切り上げる
	protected static const float SETTLE_LIMIT_MS = 2000;
	protected static const float SETTLE_SAMPLE_MS = 100;
	// 戻る間は、毎秒 9度ほどで動く (1.9.0.42、2026-12-30)
	protected static const float SETTLED_DEG_PER_S = 2;

	protected float m_fEmptySinceMs = -1;
	protected BaseMagazineComponent m_EmptyMagazine;
	protected BaseMuzzleComponent m_EmptyMuzzle;
	protected BaseMuzzleComponent m_HeldMuzzle;
	protected BaseCompartmentSlot m_KeptSeat;
	protected float m_fLoadedMs = -1;
	protected float m_fSampleMs = -1;
	protected float m_fSampleDeg;

	//------------------------------------------------------------------------------------------------
	bool ShouldKeep(float nowMs, notnull BaseTarget target, BaseWeaponComponent weapon, int muzzleId, BaseCompartmentSlot seat, notnull AIWeaponTargetSelector selector)
	{
		BaseMuzzleComponent muzzle = GetMuzzle(weapon, muzzleId);
		if (!muzzle || IsLoaded(muzzle))
		{
			NoteLoaded(nowMs, muzzle);
			return false;
		}

		// 装填が済んですぐに撃つと、残弾のある間に呼ばれないことがある。弾倉が替わっていれば、次の装填として数え直す
		BaseMagazineComponent magazine = muzzle.GetMagazine();
		if (m_fEmptySinceMs < 0 || (magazine && magazine != m_EmptyMagazine))
		{
			m_fEmptySinceMs = nowMs;
			m_EmptyMagazine = magazine;
			m_EmptyMuzzle = muzzle;
			m_fLoadedMs = -1;
		}

		m_KeptSeat = null;
		if (nowMs - m_fEmptySinceMs >= LIMIT_MS || !IsSingleShotCannon(weapon, muzzle) || !NeedsCannon(target) || HasSpare(muzzle, selector))
			return false;

		m_HeldMuzzle = muzzle;
		m_KeptSeat = seat;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	// 装甲車両を撃つ行動は、シナリオの乗り降りの命令や、気絶が近い自分の手当てより優先される。本体では、撃つたびに途切れるので、
	// 装填の間に、これらが始まる。続けさせると、始まらなくなる (1.9.0.42、2026-12-30 に、本体のスクリプトで確かめた)
	static bool HasActionForGap(notnull SCR_AIUtilityComponent utility)
	{
		if (utility.FindActionOfType(SCR_AIGetOutVehicle))
			return true;

		// 銃座から降ろされた兵士が戻る行動も、同じ種類で、優先度だけが低い
		array<ref AIActionBase> getIns = {};
		utility.FindActionsOfType(SCR_AIGetInVehicle, getIns);
		foreach (AIActionBase getIn : getIns)
		{
			if (getIn.GetPriority() >= SCR_AIActionBase.PRIORITY_BEHAVIOR_GET_IN_VEHICLE)
				return true;
		}

		SCR_AIHealBehavior heal = SCR_AIHealBehavior.Cast(utility.FindActionOfType(SCR_AIHealBehavior));
		return heal && heal.CustomEvaluate() >= SCR_AIActionBase.PRIORITY_BEHAVIOR_HEAL_HIGH_PRIORITY;
	}

	//------------------------------------------------------------------------------------------------
	void Release()
	{
		m_HeldMuzzle = null;
	}

	//------------------------------------------------------------------------------------------------
	//! 目標を保っていて、まだ弾が入っていないか、砲が狙いに戻りきっていないか。戻れば、次の選び直しを待たずに、撃ってよい
	bool IsWaiting(float nowMs, BaseCompartmentSlot seat)
	{
		// 弾倉の実体が替わらない砲では、ShouldKeep が残弾を見る前に撃つと、次の装填を数え直せない。装甲車両を撃つ行動は、撃つ前に必ずここを通る
		// (1.9.0.42、2026-12-30)
		if (m_EmptyMuzzle && IsLoaded(m_EmptyMuzzle))
			NoteLoaded(nowMs, m_EmptyMuzzle);

		// 降りた兵士や、別の銃座へ移った砲手は、離れた砲の装填を待たない
		if (!m_KeptSeat || seat != m_KeptSeat)
		{
			m_KeptSeat = null;
			return false;
		}

		if (m_HeldMuzzle && !IsLoaded(m_HeldMuzzle))
			return true;

		return IsReturning(nowMs, seat);
	}

	//------------------------------------------------------------------------------------------------
	protected void NoteLoaded(float nowMs, BaseMuzzleComponent muzzle)
	{
		if (muzzle != m_EmptyMuzzle)
			m_fLoadedMs = -1;
		else if (m_fEmptySinceMs >= 0)
		{
			m_fLoadedMs = nowMs;
			m_fSampleMs = -1;
		}

		m_fEmptySinceMs = -1;
	}

	//------------------------------------------------------------------------------------------------
	// 自動装填の戦車は、装填の間、砲を、車体に対して決まった角度へ動かす。目標を保った砲手は、狙いに戻る途中でも撃ち、車体が
	// 傾いていると、大きく外れた。本体の砲手は、弾が入ってから2秒ほどかけて狙うので、起きない (1.9.0.42、2026-12-30)。
	// 狙いとの差では決めない。本体は、わざと狙いをずらすので、戻り終えても差が残る
	protected bool IsReturning(float nowMs, BaseCompartmentSlot seat)
	{
		if (m_fLoadedMs < 0)
			return false;

		if (nowMs - m_fLoadedMs >= SETTLE_LIMIT_MS)
		{
			m_fLoadedMs = -1;
			return false;
		}

		if (m_fSampleMs >= 0 && nowMs - m_fSampleMs < SETTLE_SAMPLE_MS)
			return true;

		float deg = GetElevation(seat);
		bool still = m_fSampleMs >= 0 && Math.AbsFloat(deg - m_fSampleDeg) * 1000 <= SETTLED_DEG_PER_S * (nowMs - m_fSampleMs);
		m_fSampleMs = nowMs;
		m_fSampleDeg = deg;
		if (!still || nowMs - m_fLoadedMs < SETTLE_MIN_MS)
			return true;

		m_fLoadedMs = -1;
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 砲塔が回っても変わらない、車体に対する砲の上下の角度
	protected float GetElevation(BaseCompartmentSlot seat)
	{
		if (!seat)
			return 0;

		TurretControllerComponent turret = TurretControllerComponent.Cast(seat.GetController());
		vector muzzle[4];
		if (!turret || !turret.GetWeaponManager() || !turret.GetWeaponManager().GetCurrentMuzzleTransform(muzzle))
			return 0;

		return Math.Asin(Math.Clamp(vector.Dot(muzzle[2], seat.GetOwner().GetTransformAxis(1)), -1, 1)) * Math.RAD2DEG;
	}

	//------------------------------------------------------------------------------------------------
	// 薬室に送られた弾が、残弾に入らない砲だと、装填が済んでも、空に見えるおそれがある。確かめた戦車では、起きていない (1.9.0.42、2026-12-30)
	protected bool IsLoaded(notnull BaseMuzzleComponent muzzle)
	{
		return muzzle.GetAmmoCount() > 0 || (muzzle.IsChamberingPossible() && muzzle.IsCurrentBarrelChambered());
	}

	//------------------------------------------------------------------------------------------------
	protected BaseMuzzleComponent GetMuzzle(BaseWeaponComponent weapon, int muzzleId)
	{
		if (!weapon)
			return null;

		array<BaseMuzzleComponent> muzzles = {};
		weapon.GetMuzzlesList(muzzles);
		if (!muzzles.IsIndexValid(muzzleId))
			return null;

		return muzzles[muzzleId];
	}

	//------------------------------------------------------------------------------------------------
	// 弾帯の機関砲と、砲塔に付いたミサイルは、空になると、すぐには戻らない。ほかの武器に替えさせる。戦車砲も、種類は機関砲と同じ
	protected bool IsSingleShotCannon(notnull BaseWeaponComponent weapon, notnull BaseMuzzleComponent muzzle)
	{
		return weapon.GetWeaponType() == EWeaponType.WT_AUTOCANNON && GetCapacity(muzzle) == 1;
	}

	//------------------------------------------------------------------------------------------------
	protected int GetCapacity(notnull BaseMuzzleComponent muzzle)
	{
		return muzzle.GetMaxAmmoCount();
	}

	//------------------------------------------------------------------------------------------------
	//! 機関銃では倒せない相手か。歩兵やトラックなら、装填の間は、本体のとおり、機関銃に替えるほうがよい
	protected bool NeedsCannon(notnull BaseTarget target)
	{
		EAIUnitType type = target.GetUnitType();
		if (type != EAIUnitType.UnitType_VehicleMedium && type != EAIUnitType.UnitType_VehicleHeavy)
			return false;

		// 乗員が降りるか倒れるかして、空になった車両は、敵ではなくなる
		if (target.GetTargetCategory() != ETargetCategory.ENEMY)
			return false;

		DamageManagerComponent health = target.GetDamageManagerComponent();
		return target.GetTargetEntity() && !target.IsDisarmed() && !(health && health.GetState() == EDamageState.DESTROYED);
	}

	//------------------------------------------------------------------------------------------------
	// 換えの弾倉がある砲は、本体が選び直すときに、装填を始めさせる。止めると、装填されなくなる
	protected bool HasSpare(notnull BaseMuzzleComponent muzzle, notnull AIWeaponTargetSelector selector)
	{
		BaseMagazineWell well = muzzle.GetMagazineWell();
		return well && selector.GetMagazineCount(well.Type(), true) > 0;
	}
}
