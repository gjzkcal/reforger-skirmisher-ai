//! 本体の不具合で、診断版のゲームが止まるのを避ける。
//! 兵士の Behavior Tree は、ほかの行動から制圧射撃に戻るとき、実行中の行動を更新する前に、制圧射撃の木を始めることがある。
//! 本体のノードは、実行中の行動が制圧射撃でなくても成功を返すので、撃つ場所が空のまま進み、後のノードが NodeError を出す。
//! ここで失敗を返すと、木は、次の更新で始め直す (1.9.0.42、2026-12-27。tests/ の Hooks/ と同じ回避策)
modded class SCR_AIGetSuppressBehaviorParameters
{
	//------------------------------------------------------------------------------------------------
	override ENodeResult EOnTaskSimulate(AIAgent owner, float dt)
	{
		SCR_AIActionBase action = GetExecutedAction();
		if (action && !SCR_AISuppressBehavior.Cast(action))
			return ENodeResult.FAIL;

		return super.EOnTaskSimulate(owner, dt);
	}
}
