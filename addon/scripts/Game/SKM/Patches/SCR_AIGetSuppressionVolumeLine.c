//! 見えない敵のいるあたりを、どこからどこまで撃つかを決める処理。固まっている歩兵を主砲で撃つときは、1点を狙わせる
modded class SCR_AIGetSuppressionVolumeLine
{
	//------------------------------------------------------------------------------------------------
	// 本体は、線の始まりに砲を向けてから撃つので、1発ずつ撃つ主砲の弾は、始まりの点に飛ぶ。始まりも終わりも、同じ点にする
	override ENodeResult EOnTaskSimulate(AIAgent owner, float dt)
	{
		ENodeResult result = super.EOnTaskSimulate(owner, dt);
		vector spot;
		if (result != ENodeResult.SUCCESS || !SKM_IsAtTarget() || !SKM_FindSpot(owner.GetControlledEntity(), spot))
			return result;

		SetVariableOut(START_OUT_POS_PORT, spot);
		SetVariableOut(END_OUT_POS_PORT, spot);
		return result;
	}

	//------------------------------------------------------------------------------------------------
	// 命令された場所や、敵のいるあたりを撃つ制圧射撃も、このノードを使う。そこへの射撃は、変えない
	protected bool SKM_IsAtTarget()
	{
		SCR_AISuppressionVolumeBase volume;
		GetVariableIn(SUPPRESSION_VOLUME_PORT, volume);
		return SCR_AISuppressionVolumeBaseTargetBox.Cast(volume) != null;
	}

	//------------------------------------------------------------------------------------------------
	protected bool SKM_FindSpot(notnull IEntity shooter, out vector outSpot)
	{
		SCR_AICombatComponent combat = SCR_AICombatComponent.Cast(shooter.FindComponent(SCR_AICombatComponent));
		if (!combat || !combat.SKM_GetCrowdAim() || !combat.GetCurrentTarget())
			return false;

		return combat.SKM_GetCrowdAim().FindHiddenSpot(shooter, combat.GetCurrentTarget(), combat.SKM_GetCrowdRange(), outSpot);
	}
}
