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

	protected float m_fEmptySinceMs = -1;
	protected BaseMagazineComponent m_EmptyMagazine;
	protected BaseMuzzleComponent m_HeldMuzzle;

	//------------------------------------------------------------------------------------------------
	bool ShouldKeep(float nowMs, notnull BaseTarget target, BaseWeaponComponent weapon, int muzzleId, notnull AIWeaponTargetSelector selector)
	{
		BaseMuzzleComponent muzzle = GetMuzzle(weapon, muzzleId);
		if (!muzzle || muzzle.GetAmmoCount() > 0)
		{
			m_fEmptySinceMs = -1;
			return false;
		}

		// 装填が済んですぐに撃つと、残弾のある間に呼ばれないことがある。弾倉が替わっていれば、次の装填として数え直す
		BaseMagazineComponent magazine = muzzle.GetMagazine();
		if (m_fEmptySinceMs < 0 || (magazine && magazine != m_EmptyMagazine))
		{
			m_fEmptySinceMs = nowMs;
			m_EmptyMagazine = magazine;
		}

		if (nowMs - m_fEmptySinceMs >= LIMIT_MS || !IsSingleShotCannon(weapon, muzzle) || !NeedsCannon(target) || HasSpare(muzzle, selector))
			return false;

		m_HeldMuzzle = muzzle;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	void Release()
	{
		m_HeldMuzzle = null;
	}

	//------------------------------------------------------------------------------------------------
	//! 目標を保っていて、まだ弾が入っていないか。弾が入れば、次の選び直しを待たずに、撃ってよい
	bool IsWaiting()
	{
		return m_HeldMuzzle && m_HeldMuzzle.GetAmmoCount() == 0;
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
		return weapon.GetWeaponType() == EWeaponType.WT_AUTOCANNON && muzzle.GetMaxAmmoCount() == 1;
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
