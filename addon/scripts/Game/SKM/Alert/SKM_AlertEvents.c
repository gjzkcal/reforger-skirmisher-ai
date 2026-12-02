//! 本体から拾った出来事を、分隊の警戒の段階の、きっかけに直す。
//! 本体のクラスの書き換え (Patches/) は、出来事をここへ渡すだけにして、どの段階に上げるかは、ここで決める
class SKM_AlertEvents
{
	//------------------------------------------------------------------------------------------------
	//! 敵の銃声が、分隊に届いた
	//! \param endangering 弾が兵士のすぐ近くを通ったか、ごく近くで撃たれたか、敵の手りゅう弾が近くに落ちた
	static void OnGunshot(SCR_AIGroupUtilityComponent utility, vector worldPos, bool endangering)
	{
		if (!utility || !Replication.IsServer())
			return;

		if (endangering)
		{
			utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT);
			return;
		}

		// 本体は、距離を分隊に渡さないので、音の位置と、聞いた兵士の位置から出す。銃声を分隊に伝えるのは、分隊長の兵士
		vector listenerPos;
		if (!GetListenerPos(utility, listenerPos))
			return;

		if (vector.DistanceXZ(listenerPos, worldPos) <= SKM_AlertTuning.s_fNearGunshotM)
			utility.SKM_Stimulate(SKM_EAlertStage.CONTACT_NEAR, SKM_EAlertReason.GUNSHOT_NEAR);
		else
			utility.SKM_Stimulate(SKM_EAlertStage.WARY, SKM_EAlertReason.GUNSHOT_FAR);
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士が、敵から撃たれた (至近弾、敵からの被弾)
	static void OnShotAt(AIAgent agent)
	{
		SCR_AIGroupUtilityComponent utility = FindSquadOf(agent);
		if (utility)
			utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT);
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士が、攻撃の行動を選んだ。撃ってよい分隊なら、撃ち始めた、と見る
	static void OnAttackSelected(AIAgent agent)
	{
		SCR_AIGroupUtilityComponent utility = FindSquadOf(agent);
		if (utility && SKM_SquadAlertSensors.MayFire(utility))
			utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.FIRING);
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊が、知らなかった敵を、新しく知った
	static void OnEnemyFound(SCR_AIGroupUtilityComponent utility)
	{
		if (utility && Replication.IsServer())
			utility.SKM_Stimulate(SKM_EAlertStage.CONTACT_NEAR, SKM_EAlertReason.ENEMY_FOUND);
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士の分隊。分隊に入っていない兵士と、準備の済んでいない分隊では、null。
	//! AI の処理はサーバーでだけ動かす方針なので、サーバーでなければ、null
	protected static SCR_AIGroupUtilityComponent FindSquadOf(AIAgent agent)
	{
		if (!agent || !Replication.IsServer())
			return null;

		SCR_AIGroup group = SCR_AIGroup.Cast(agent.GetParentGroup());
		if (!group)
			return null;

		return group.GetGroupUtilityComponent();
	}

	//------------------------------------------------------------------------------------------------
	protected static bool GetListenerPos(notnull SCR_AIGroupUtilityComponent utility, out vector pos)
	{
		if (!utility.m_Owner)
			return false;

		IEntity leader = utility.m_Owner.GetLeaderEntity();
		if (leader)
			pos = leader.GetOrigin();
		else
			pos = utility.m_Owner.GetCenterOfMass();

		return true;
	}
}
