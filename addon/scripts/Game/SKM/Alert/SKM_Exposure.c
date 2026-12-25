//! 分隊が、敵に位置を知られたか (露呈) を、本体から拾った出来事で決める。
//! 敵が、こちらを見たかどうかは、読まない。敵の側の知覚を読むと、この分隊が実際には知りえないことを使うことになる。
//! 分隊が「見つかった」と知れるのは、撃たれたときと、自分から撃って、音で位置を知らせたとき
class SKM_Exposure
{
	//------------------------------------------------------------------------------------------------
	//! 分隊が、敵から撃たれた
	static void OnShotAt(notnull SCR_AIGroupUtilityComponent utility, float nowMs)
	{
		vector pos;
		if (GetPos(utility, pos))
			utility.SKM_GetState().Expose(SKM_EExposeReason.SHOT_AT, pos, nowMs);
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士が、撃つ行動を取っている。その武器の音で位置を知られる距離の中に、分隊が知っている敵か、その兵士が狙っている敵がいれば、露呈する
	//! \param action 兵士が取っている、撃つ行動
	static void OnFiring(notnull SCR_AIGroupUtilityComponent utility, SCR_ChimeraAIAgent shooter, float nowMs, AIActionBase action)
	{
		if (!shooter)
			return;

		// 音が出るのは、撃つ兵士の位置。分隊の位置から測ると、広がった分隊では、兵士と敵の距離と、ずれる
		IEntity soldier = shooter.GetControlledEntity();
		if (!soldier)
			return;

		// 兵士が見た敵を、分隊が知るのは、約2秒おきの、知覚の取り込みのとき (SCR_AIGroupUtilityComponent の
		// PERCEPTION_UPDATE_TIMER_MS ごとに、SCR_AIGroupPerception の更新が呼ばれ、敵のまとまりも、そこで作り直される。
		// 1.9.0.37、2026-12-04 に、本体のスクリプトで確かめた)。兵士が見つけた直後の敵は、まだ、分隊の知っている敵に入っていない。
		// 分隊の側だけを見ると、見つけてすぐに撃って倒した場合に、露呈しない。撃つ兵士は、自分が狙っている相手を知っている
		// NOTE: 同じクラスの static メソッドを、クラス名を付けて呼んでいる。クラス名を付けずに呼ぶと、modded class の
		// static override が、呼ばれなかった (1.9.0.37、2026-12-04 に、専用サーバーで確かめた)
		float enemyM = Math.Min(SKM_Exposure.GetNearestKnownEnemyM(utility, soldier.GetOrigin()), SKM_Exposure.GetOwnTargetM(soldier.GetOrigin(), action));
		if (enemyM < float.MAX)
			utility.SKM_GetState().NoteFiringEnemy(enemyM);

		if (enemyM > GetExposingRangeM(shooter))
			return;

		vector pos;
		if (GetPos(utility, pos))
			utility.SKM_GetState().Expose(SKM_EExposeReason.FIRED, pos, nowMs);
	}

	//------------------------------------------------------------------------------------------------
	//! 撃つ行動が狙っている相手までの距離。その兵士が、相手を最後に見た位置で測る。相手を持たない行動 (制圧射撃) では、とても大きい値。
	//! 制圧射撃は、敵のいそうな場所を撃つ行動で、狙う相手の兵士を持たない。
	//! 車両に乗っている敵と、航空機も、数える。本体は、この2つを、分隊の知っている敵に入れないが (SCR_AIGroupPerception.UpdateTargetsFromMembers。
	//! 1.9.0.37、2026-12-04 に読んで確かめた)、それは、分隊の戦い方の都合。撃たれた相手は、撃たれた方向を知る
	static float GetOwnTargetM(vector from, AIActionBase action)
	{
		SCR_AIAttackBehavior attack = SCR_AIAttackBehavior.Cast(action);
		if (!attack || !attack.m_Target || !attack.m_Target.m_Value)
			return float.MAX;

		// 倒れた相手と、無力化された相手は、数えない (分隊の側の GetNearestKnownEnemyM と、そろえる)。音を聞く者が、いない。
		// 本体は、相手が倒れても、狙う相手を選び直すまで、攻撃の行動を残す。その間に、2秒おきの見直しが、ここを通る。
		// 味方に変わった相手も、数えない。見るものは、本体が、前の相手がどうなったかを見るときと、同じ
		// (SCR_AITargetReaction.ReportPreviousTarget。1.9.0.37、2026-12-04 に読んで確かめた)
		if (!SKM_Exposure.IsLiveTarget(attack.m_Target.m_Value))
			return float.MAX;

		return vector.Distance(from, attack.m_Target.m_Value.GetLastSeenPosition());
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士が知っている相手が、まだ脅威になる敵か
	static bool IsLiveTarget(BaseTarget target)
	{
		if (!target || !target.GetTargetEntity() || target.GetTargetCategory() == ETargetCategory.FRIENDLY || target.IsDisarmed())
			return false;

		DamageManagerComponent damage = target.GetDamageManagerComponent();
		return !damage || !damage.IsDestroyed();
	}

	//------------------------------------------------------------------------------------------------
	//! 露呈した位置と、そこから離れた距離を測るときの、分隊の位置。兵士の位置の平均。兵士がいなければ、false。
	//! 分隊長の位置 (SKM_AlertEvents.GetSquadPos) は、使わない。分隊長が倒れて交代すると、位置が、新しい分隊長の所へ飛び、
	//! 動いていない分隊が「露呈した位置から離れた」ことになる
	static bool GetPos(notnull SCR_AIGroupUtilityComponent utility, out vector pos)
	{
		if (!utility.m_Owner)
			return false;

		// 兵士のいない分隊では、本体は、位置の平均を、原点で返す (SKM_AlertEvents.GetSquadPos と同じ扱い)
		pos = utility.m_Owner.GetCenterOfMass();
		return pos != vector.Zero;
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士が、今持っている武器を撃つと、位置を知られる距離
	static float GetExposingRangeM(notnull SCR_ChimeraAIAgent shooter)
	{
		if (!shooter.m_UtilityComponent || !shooter.m_UtilityComponent.m_CombatComponent)
			return SKM_AlertTuning.s_fExposeSmallArmsM;

		SCR_AICombatComponent combat = shooter.m_UtilityComponent.m_CombatComponent;
		BaseWeaponComponent weapon = combat.GetCurrentWeapon();
		if (weapon)
		{
			BaseMuzzleComponent muzzle = weapon.GetCurrentMuzzle();
			if (muzzle && muzzle.IsMuzzleSuppressed())
				return SKM_AlertTuning.s_fExposeSuppressedM;
		}

		// 引数の true は、今のマズルで、種類を読み替える指定。小銃の、銃身下のてき弾発射機を選んでいる間は、てき弾発射機になる
		EWeaponType type = combat.GetCurrentWeaponType(true);
		if (type == EWeaponType.WT_MACHINEGUN || type == EWeaponType.WT_ROCKETLAUNCHER || type == EWeaponType.WT_GRENADELAUNCHER || type == EWeaponType.WT_AUTOCANNON)
			return SKM_AlertTuning.s_fExposeHeavyM;

		return SKM_AlertTuning.s_fExposeSmallArmsM;
	}

	//------------------------------------------------------------------------------------------------
	//! まだ脅威になる敵か。武器をなくした敵も、本体と同じく、倒した敵として扱う (SCR_AITargetClusterState.ProcessTargets)
	static bool IsLiveEnemy(SCR_AITargetInfo target)
	{
		return target && target.m_eCategory != EAITargetInfoCategory.DESTROYED && target.m_eCategory != EAITargetInfoCategory.DISARMED;
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊が知っている、生きている敵のうち、from にいちばん近いものまでの距離。知っている敵がいなければ、とても大きい値。
	//! 見失った敵は、最後に知った位置で、数える。分隊は、まだ、そこに敵がいると考えている。
	//! 本体が、敵のまとまりごとに持つ最短距離 (SCR_AITargetClusterState.m_fDistMin) は、使わない。倒れた敵と、
	//! 無力化された敵までの距離も、含んでいる (1.9.0.37、2026-12-03 に、本体のスクリプトで確かめた)
	static float GetNearestKnownEnemyM(notnull SCR_AIGroupUtilityComponent utility, vector from)
	{
		float nearest = float.MAX;
		if (!utility.m_Perception)
			return nearest;

		foreach (SCR_AIGroupTargetCluster cluster : utility.m_Perception.m_aTargetClusters)
		{
			if (!cluster)
				continue;

			foreach (SCR_AITargetInfo target : cluster.m_aTargets)
			{
				if (!IsLiveEnemy(target))
					continue;

				float distance = vector.Distance(from, target.m_vWorldPos);
				if (distance < nearest)
					nearest = distance;
			}
		}

		return nearest;
	}
}
