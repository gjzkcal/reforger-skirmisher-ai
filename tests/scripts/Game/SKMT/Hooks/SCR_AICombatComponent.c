//! 本体が、銃が向かないとして、銃座から降ろそうとしたかと、兵士の目標が変わったかを、テストの記録に控える。
//! 降ろし方と、目標の選び方そのものは、変えない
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
	// 目標が変わったことは、本体の反応 (SCR_AITargetReaction_SelectedTargetChanged) でも拾えるが、そのクラスは設定から作られるので、
	// 書き換えると、作られなくなるおそれがある (enforce-script-pitfalls.md)。それを呼ぶ前の、このメソッドで拾う
	override void EvaluateWeaponAndTarget(out bool outWeaponEvent, out bool outSelectedTargetChanged,
		out BaseTarget outPrevTarget, out BaseTarget outCurrentTarget,
		out bool outRetreatTargetChanged, out bool outCompartmentChanged)
	{
		super.EvaluateWeaponAndTarget(outWeaponEvent, outSelectedTargetChanged, outPrevTarget, outCurrentTarget, outRetreatTargetChanged, outCompartmentChanged);
		if (!outSelectedTargetChanged)
			return;

		SKMT_GunnerEnemyCase gunnerCase = SKMT_GunnerEnemyCase.Cast(SKMT_Runner.GetCurrentCase());
		if (gunnerCase)
			gunnerCase.NoteGunnerTargetChanged(GetAiAgent(), outCurrentTarget);
	}
}
