//! 本体が、銃が向かないとして、銃座から降ろそうとしたかと、兵士の目標が変わったかを、テストの記録に控える。
//! 降ろし方と、目標の選び方そのものは、変えない。手りゅう弾のケースの分隊にだけ、選べる武器の種類を絞る。
//! 銃座を移るケースの砲手には、移り終わるまで、選び直しをさせない
modded class SCR_AICombatComponent
{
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
		// 移る途中に選び直すと、前の席の砲を手放してしまい、移った先で手放すかを見られない
		SKMT_ReloadCase reloadCase = SKMT_ReloadCase.Cast(SKMT_Runner.GetCurrentCase());
		if (reloadCase && reloadCase.IsMovingSeat(this))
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
