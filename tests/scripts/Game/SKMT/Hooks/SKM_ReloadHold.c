//! 本体の機関砲を、1発ごとに装填する砲に見せる。本体の車両には、自動装填の戦車砲がないため。目標を保たせた回数も、ケースに伝える
modded class SKM_ReloadHold
{
	//------------------------------------------------------------------------------------------------
	override bool ShouldKeep(float nowMs, notnull BaseTarget target, BaseWeaponComponent weapon, int muzzleId, notnull AIWeaponTargetSelector selector)
	{
		bool keep = super.ShouldKeep(nowMs, target, weapon, muzzleId, selector);
		SKMT_ReloadCase reloadCase = SKMT_ReloadCase.Cast(SKMT_Runner.GetCurrentCase());
		if (reloadCase)
			reloadCase.NoteAnswer(weapon, keep);

		return keep;
	}

	//------------------------------------------------------------------------------------------------
	override protected bool IsSingleShotCannon(notnull BaseWeaponComponent weapon, notnull BaseMuzzleComponent muzzle)
	{
		SKMT_ReloadCase reloadCase = SKMT_ReloadCase.Cast(SKMT_Runner.GetCurrentCase());
		if (reloadCase && reloadCase.PretendsSingleShot())
			return weapon.GetWeaponType() == EWeaponType.WT_AUTOCANNON;

		return super.IsSingleShotCannon(weapon, muzzle);
	}
}
