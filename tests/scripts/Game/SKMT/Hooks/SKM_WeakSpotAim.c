//! 選んだ場所を、ケースに伝える。弾が見えない間や、弾倉が替わった後の動きを見るケースでは、弾を隠すか替える
modded class SKM_WeakSpotAim
{
	//------------------------------------------------------------------------------------------------
	override bool Find(notnull IEntity shooter, BaseTarget target, notnull AimPoint point, float spread, out vector outPos)
	{
		SKMT_WeakSpotCase spotCase = SKMT_WeakSpotCase.Cast(SKMT_Runner.GetCurrentCase());
		// 別の相手や武器から、替わってきたところに見せる
		if (spotCase && spotCase.TakesNewTarget(shooter))
			m_Target = null;

		if (spotCase && spotCase.TakesNewWeapon(shooter))
			m_Weapon = null;

		bool moved = super.Find(shooter, target, point, spread, outPos);
		if (spotCase)
			spotCase.NoteAim(shooter, target, point, spread, moved, outPos, m_sAmmo);

		return moved;
	}

	//------------------------------------------------------------------------------------------------
	override protected ResourceName GetAmmo(notnull TurretControllerComponent turret)
	{
		SKMT_WeakSpotCase spotCase = SKMT_WeakSpotCase.Cast(SKMT_Runner.GetCurrentCase());
		if (spotCase && spotCase.HidesAmmo())
			return ResourceName.Empty;

		if (spotCase && spotCase.GetLentAmmo() != ResourceName.Empty)
			return spotCase.GetLentAmmo();

		return super.GetAmmo(turret);
	}

	//------------------------------------------------------------------------------------------------
	override protected BaseMagazineComponent GetMagazine(notnull TurretControllerComponent turret)
	{
		SKMT_WeakSpotCase spotCase = SKMT_WeakSpotCase.Cast(SKMT_Runner.GetCurrentCase());
		if (spotCase && spotCase.SwapsMagazine())
			return null;

		// 見ている間に、本当に弾倉を撃ち切って替わると、同じ弾倉のつもりの段階が崩れる
		if (spotCase && spotCase.KeepsMagazine())
			return m_Magazine;

		return super.GetMagazine(turret);
	}
}
