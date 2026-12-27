//! 本体の不具合で、診断版のサーバーが止まるのを避ける。
//! 兵士の Behavior Tree は、ほかの行動から制圧射撃に戻るとき、実行中の行動を更新する前に、制圧射撃の木を始めることがある。
//! このノードは、実行中の行動が制圧射撃でなくても成功を返すので、撃つ場所が空のまま進み、後のノードが NodeError を出す。
//! ここで失敗を返すと、木は、次の更新で始め直す (1.9.0.42、2026-12-27)。
//! Mod の本体に入れないのは、配布版のサーバーは、エラーの行を出すだけで、止まらないため
modded class SCR_AIGetSuppressBehaviorParameters
{
	//------------------------------------------------------------------------------------------------
	override ENodeResult EOnTaskSimulate(AIAgent owner, float dt)
	{
		SCR_AIActionBase action = GetExecutedAction();
		// 実行中の行動がなければ、本体も失敗を返す
		if (!action)
			return super.EOnTaskSimulate(owner, dt);

		bool ready = SCR_AISuppressBehavior.Cast(action) != null;
		SKMT_Case current = SKMT_Runner.GetCurrentCase();
		if (current)
			current.OnSuppressTreeStarted(owner, action, ready);

		if (!ready)
			return ENodeResult.FAIL;

		return super.EOnTaskSimulate(owner, dt);
	}
}
