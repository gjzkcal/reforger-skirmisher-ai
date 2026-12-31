//! 本体が、銃が向かないとして、銃座から降ろそうとしたかと、兵士の目標が変わったかを、テストの記録に控える。
//! 降ろし方と、目標の選び方そのものは、変えない。手りゅう弾のケースの分隊にだけ、選べる武器の種類を絞る。
//! 装填のケースの砲手には、銃座を移り終わるまでと、弾を戻してから空にするまで、選び直しをさせない
modded class SCR_AICombatComponent
{
	//------------------------------------------------------------------------------------------------
	float SKMT_GetElevation()
	{
		return m_SKM_ReloadHold.SKMT_GetElevation(m_CompartmentAccess.GetCompartment());
	}

	//------------------------------------------------------------------------------------------------
	//! 空の砲を保った後に、席を離れるか、弾のある別の武器に替えたら、待たせないか。砲手を実際に動かすと、本体の行動の切り替わりに隠れて見えない
	//! \return 待たせ方が正しければ、空
	string SKMT_ProbeWaiting()
	{
		float nowMs = GetGame().GetWorld().GetWorldTime();
		BaseCompartmentSlot seat = m_CompartmentAccess.GetCompartment();
		SKM_ReloadHold left = new SKM_ReloadHold();
		if (!left.ShouldKeep(nowMs, m_SelectedTarget, m_SelectedWeaponComp, m_iSelectedMuzzle, seat, m_WeaponTargetSelector) || !left.IsWaiting(nowMs, seat))
			return "does not wait in the seat";

		if (left.IsWaiting(nowMs, null))
			return "waits after leaving the seat";

		BaseWeaponComponent loaded = SKMT_FindLoadedGun(TurretControllerComponent.Cast(seat.GetController()));
		if (!loaded)
			return "no loaded gun";

		SKM_ReloadHold changed = new SKM_ReloadHold();
		changed.ShouldKeep(nowMs, m_SelectedTarget, m_SelectedWeaponComp, m_iSelectedMuzzle, seat, m_WeaponTargetSelector);
		changed.Release();
		if (changed.ShouldKeep(nowMs, m_SelectedTarget, loaded, 0, seat, m_WeaponTargetSelector) || changed.IsWaiting(nowMs, seat))
			return "waits with a loaded gun";

		return SKMT_ProbeOtherGun(loaded);
	}

	//------------------------------------------------------------------------------------------------
	//! 本体が選んだ砲の装填中に、弾の入った別の砲を使うなら、待たせないか
	protected string SKMT_ProbeOtherGun(notnull BaseWeaponComponent loaded)
	{
		if (!SKM_IsWaitingForReload())
			return "does not wait without another gun";

		SKM_AmmoChoice saved = m_SKM_AmmoChoice;
		SKM_AmmoChoice forced = new SKM_AmmoChoice();
		forced.SKMT_Force(m_SelectedWeaponComp, loaded);
		m_SKM_AmmoChoice = forced;
		bool isWaiting = SKM_IsWaitingForReload();
		m_SKM_AmmoChoice = saved;
		if (isWaiting)
			return "waits although another gun is chosen";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! 本体がこの武器を選んだら、弾を選び直す準備をするか
	bool SKMT_StartsChoosing(notnull BaseWeaponComponent plain)
	{
		SKM_AmmoChoice savedChoice = m_SKM_AmmoChoice;
		BaseWeaponComponent savedWeapon = m_SelectedWeaponComp;
		m_SKM_AmmoChoice = null;
		m_SelectedWeaponComp = plain;
		SKM_UpdateAmmoChoice();
		bool started = m_SKM_AmmoChoice != null;
		m_SKM_AmmoChoice = savedChoice;
		m_SelectedWeaponComp = savedWeapon;
		return started;
	}

	//------------------------------------------------------------------------------------------------
	//! 本体が選んだ武器の代わりに、別の砲を選んだとき、行動に伝わる武器の種類
	EWeaponType SKMT_GetTypeWhenReplaced(notnull BaseWeaponComponent plain, notnull BaseWeaponComponent better)
	{
		SKM_AmmoChoice savedChoice = m_SKM_AmmoChoice;
		BaseWeaponComponent savedWeapon = m_SelectedWeaponComp;
		m_SKM_AmmoChoice = new SKM_AmmoChoice();
		m_SKM_AmmoChoice.SKMT_Force(plain, better);
		m_SelectedWeaponComp = plain;
		EWeaponType type = GetSelectedWeaponType();
		m_SKM_AmmoChoice = savedChoice;
		m_SelectedWeaponComp = savedWeapon;
		return type;
	}

	//------------------------------------------------------------------------------------------------
	BaseWeaponComponent SKMT_GetPlainGun()
	{
		return m_SelectedWeaponComp;
	}

	//------------------------------------------------------------------------------------------------
	protected BaseWeaponComponent SKMT_FindLoadedGun(notnull TurretControllerComponent turret)
	{
		array<BaseWeaponComponent> weapons = {};
		turret.GetWeaponManager().GetWeapons(weapons);
		foreach (BaseWeaponComponent weapon : weapons)
		{
			array<BaseMuzzleComponent> muzzles = {};
			weapon.GetMuzzlesList(muzzles);
			if (!muzzles.IsEmpty() && muzzles[0].GetAmmoCount() > 0)
				return weapon;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	override void TryAddDismountTurretActions(vector targetPos, bool addGetOut = true, bool addGetIn = true, float dangerLookPriority = 0)
	{
		// 本体は、降りる行動がもう積まれていると、何もせずに戻る。実際に積んだ回だけを数える
		if (!m_Utility)
		{
			super.TryAddDismountTurretActions(targetPos, addGetOut, addGetIn, dangerLookPriority);
			return;
		}

		bool hadGetOut = m_Utility.FindActionOfType(SCR_AIGetOutVehicle) != null;
		super.TryAddDismountTurretActions(targetPos, addGetOut, addGetIn, dangerLookPriority);
		if (!addGetOut || hadGetOut || m_Utility.FindActionOfType(SCR_AIGetOutVehicle) == null)
			return;

		SKMT_GunnerEnemyCase gunnerCase = SKMT_GunnerEnemyCase.Cast(SKMT_Runner.GetCurrentCase());
		if (gunnerCase)
			gunnerCase.NoteTurretDismount(GetAiAgent());
	}

	//------------------------------------------------------------------------------------------------
	//! 制圧射撃の武器は、下の選び方と別に決まる。手りゅう弾のケースの分隊には、制圧射撃そのものをさせない
	override void SetGroupSuppressClusterState(SCR_AITargetClusterState state)
	{
		SKMT_GrenadeCase grenadeCase = SKMT_GrenadeCase.Cast(SKMT_Runner.GetCurrentCase());
		if (grenadeCase && grenadeCase.LimitsWeapons(GetAiAgent()))
			state = null;

		super.SetGroupSuppressClusterState(state);
	}

	//------------------------------------------------------------------------------------------------
	// 目標が変わったことは、本体の反応 (SCR_AITargetReaction_SelectedTargetChanged) でも拾えるが、そのクラスは設定から作られるので、
	// 書き換えると、作られなくなるおそれがある (enforce-script-pitfalls.md)。それを呼ぶ前の、このメソッドで拾う
	override void EvaluateWeaponAndTarget(out bool outWeaponEvent, out bool outSelectedTargetChanged,
		out BaseTarget outPrevTarget, out BaseTarget outCurrentTarget,
		out bool outRetreatTargetChanged, out bool outCompartmentChanged)
	{
		// 移る途中に選び直すと、前の席の砲を手放してしまい、移った先で手放すかを見られない。弾を戻してから、また空にするまでの間に
		// 選び直すと、残弾を見る前に撃った場面にならない
		SKMT_ReloadCase reloadCase = SKMT_ReloadCase.Cast(SKMT_Runner.GetCurrentCase());
		if (reloadCase && (reloadCase.IsMovingSeat(this) || reloadCase.IsRefilled(this)))
			return;

		// 本体は、このメソッドの中では、破片手りゅう弾を投げさせないときだけ、除く種類の一覧を使う (SCR_AIGroupInfoComponent の書き換えで、いつもそうさせる)。
		// 一覧は、すべての兵士で1つなので、この兵士が選ぶ間だけ差し替える (1.9.0.42、2026-12-26 に、本体のスクリプトで確かめた)
		SKMT_GrenadeCase grenadeCase = SKMT_GrenadeCase.Cast(SKMT_Runner.GetCurrentCase());
		array<EWeaponType> vanillaBlacklist = s_aWeaponBlacklistFragGrenades;
		if (grenadeCase && grenadeCase.LimitsWeapons(GetAiAgent()))
			s_aWeaponBlacklistFragGrenades = grenadeCase.GetForbiddenWeapons();

		super.EvaluateWeaponAndTarget(outWeaponEvent, outSelectedTargetChanged, outPrevTarget, outCurrentTarget, outRetreatTargetChanged, outCompartmentChanged);
		s_aWeaponBlacklistFragGrenades = vanillaBlacklist;
		if (!outSelectedTargetChanged)
			return;

		SKMT_GunnerEnemyCase gunnerCase = SKMT_GunnerEnemyCase.Cast(SKMT_Runner.GetCurrentCase());
		if (gunnerCase)
			gunnerCase.NoteGunnerTargetChanged(GetAiAgent(), outCurrentTarget);
	}
}
