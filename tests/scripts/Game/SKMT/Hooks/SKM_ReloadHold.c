//! 本体の機関砲を、1発ごとに装填する砲に見せる。本体の車両には、自動装填の戦車砲がないため。目標を保たせた回数も、ケースに伝える
modded class SKM_ReloadHold
{
	//------------------------------------------------------------------------------------------------
	override bool ShouldKeep(float nowMs, notnull BaseTarget target, BaseWeaponComponent weapon, int muzzleId, BaseCompartmentSlot seat, notnull AIWeaponTargetSelector selector)
	{
		bool keep = super.ShouldKeep(nowMs, target, weapon, muzzleId, seat, selector);
		SKMT_ReloadCase reloadCase = SKMT_ReloadCase.Cast(SKMT_Runner.GetCurrentCase());
		if (reloadCase)
			reloadCase.NoteAnswer(weapon, keep);

		return keep;
	}

	//------------------------------------------------------------------------------------------------
	//! 角度を見せかけていないケースでは、本物の値
	float SKMT_GetElevation(BaseCompartmentSlot seat)
	{
		return GetElevation(seat);
	}

	//------------------------------------------------------------------------------------------------
	override protected float GetElevation(BaseCompartmentSlot seat)
	{
		SKMT_ReloadCase reloadCase = SKMT_ReloadCase.Cast(SKMT_Runner.GetCurrentCase());
		if (reloadCase && reloadCase.PretendsSwing())
			return reloadCase.SwingDeg();

		return super.GetElevation(seat);
	}

	//------------------------------------------------------------------------------------------------
	override protected int GetCapacity(notnull BaseMuzzleComponent muzzle)
	{
		SKMT_ReloadCase reloadCase = SKMT_ReloadCase.Cast(SKMT_Runner.GetCurrentCase());
		if (reloadCase && reloadCase.PretendsSingleShot())
			return 1;

		return super.GetCapacity(muzzle);
	}
}
