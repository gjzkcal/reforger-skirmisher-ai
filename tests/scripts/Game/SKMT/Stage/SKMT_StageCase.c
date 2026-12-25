//! STAGE_* のケースを、すべてこのクラスで流す。ケースの違いは m_sName で分ける
class SKMT_StageCase : SKMT_Case
{
	static const ResourceName WP_DEFEND = "{93291E72AC23930F}Prefabs/AI/Waypoints/AIWaypoint_Defend.et";
	static const ResourceName WP_CYCLE = "{35BD6541CBB8AC08}Prefabs/AI/Waypoints/AIWaypoint_Cycle.et";

	// 段階を保つ時間を、テストの間だけ、この値に縮める
	static const int STAGE_TEST_HOLD_MS = 6000;
	// 保つ時間を過ぎてから、下がるまでに許す遅れ。段階の更新は2秒おきなので、その分と、呼び出しの時刻のずれの分
	static const int STAGE_DECAY_SLACK_MS = 4000;
	// STAGE_KEEP で、きっかけを与え続ける時間
	static const int STAGE_KEEP_UNTIL_S = 20;
	// 味方に伝わるケースで、別の分隊を交戦にする時点。見ている分隊が、分隊の一覧に入るのを、待ってから
	static const int SHARE_AT_S = 10;
	static const float SHOUT_NEAR_M = 60;
	static const float SHOUT_FAR_M = 150;
	// 戦闘の場所の広さ (300 m) の、少し外。見ている分隊が、歩いて、その中に入るのを見る
	static const float FIGHT_DISTANCE_M = 360;
	// 分隊は、出した位置から、少し動く
	static const float DANGER_ERROR_M = 60;
	// 戦闘の場所の広さの、中。守っている場所の近くで、味方が戦う場合
	static const float FIGHT_NEAR_DEFENDED_M = 250;
	// STAGE_DESTINATION_PATROL の、巡回の2点の、分隊の最初の位置からの距離。どちらも、戦闘の場所 (250 m 先) から 300 m 以内に入る
	static const float PATROL_LEG_M = 40;
	// 巡回の点に、着いたと見る距離
	static const float PATROL_REACHED_M = 20;
	// STAGE_DESTINATION_AGAIN で、最初の命令を取り消す時点と、命令し直す時点。間に、段階が平時まで下がるのを待つ
	static const int REORDER_CANCEL_AT_S = 15;
	static const int REORDER_AT_S = 45;
	// STAGE_DESTINATION_LATE で、命令の後に、目的地で戦闘を起こす時点
	static const int LATE_FIGHT_AT_S = 20;

	protected int m_iStageLimitS;
	protected ref array<string> m_aStageHistory = {};
	protected ref array<float> m_aStageTimesMs = {};
	// 分隊が、敵のいそうな所として覚えた位置。覚えていなければ、原点
	protected vector m_vDanger;
	// 敵か、戦っている味方の、実際の位置
	protected vector m_vFight;
	protected bool m_bSharePrepared;
	protected vector m_vShareTarget;
	protected AIWaypoint m_ShareWp;
	protected bool m_bShareWpKept;
	protected vector m_vPatrolA;
	protected vector m_vPatrolB;
	protected bool m_bPatrolReachedA;
	protected bool m_bPatrolReachedB;

	//------------------------------------------------------------------------------------------------
	// 分隊の警戒の段階。分隊を1つ出し、ケースごとの状況を作って、段階の移り変わりの記録を、期待と比べる。
	// 記録には、上がった理由が入っている。段階の値だけを見ると、別の理由で上がっても、見分けられない
	override protected void Run()
	{
		m_Group = SCR_AIGroup.Cast(SpawnAt(GROUP_USSR, GetSite()));
		if (!m_Group)
		{
			Fail("no group");
			return;
		}

		m_Queue.CallLater(StartStage, 6000);
	}

	//------------------------------------------------------------------------------------------------
	protected void StartStage()
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility)
		{
			Fail("no utility component");
			return;
		}

		KeepAwake(m_Group);
		array<string> history = {};
		utility.SKM_GetState().GetHistory(history);
		if (utility.SKM_GetState().GetStage() != SKM_EAlertStage.CALM || !history.IsEmpty())
		{
			Fail("the squad did not start calm");
			return;
		}

		vector origin = m_Group.GetCenterOfMass();
		m_iStageLimitS = 90;
		if (m_sName == "STAGE_DECAY" || m_sName == "STAGE_DECAY_AT_FIGHT")
		{
			if (m_sName == "STAGE_DECAY_AT_FIGHT")
			{
				// 自分が戦った場所の近くに、目的地を持つ分隊。交戦すると、自分の位置が、戦闘の場所として記録され、
				// 目的地が、その中に入る。それでも、記録が残っている間じゅう上がり続けずに、ふつうに下がることを見る。
				// 目的地は、ケースの間に着かない距離にする。着くと、ウェイポイントがなくなり、何も見たことにならない
				vector farPos;
				AIWaypoint farWp;
				if (FindLandPoint(origin, 200, farPos))
					farWp = AIWaypoint.Cast(SpawnAt(WP_MOVE, farPos));

				if (!farWp)
				{
					Fail("no waypoint");
					return;
				}

				m_Group.AddWaypoint(farWp);
			}

			// 本番の値 (1分〜10分) では、待てない。保つ時間を縮めて、1段ずつ下がることと、順番を見る
			ShortenHoldTimes();
			utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT);
			m_iStageLimitS = 30;
		}
		else if (m_sName == "STAGE_KEEP")
		{
			// 同じ段階のきっかけが続く間は、下がらないことを見る。WatchStage が、STAGE_KEEP_UNTIL_S まで、5秒おきに、きっかけを与え続ける
			ShortenHoldTimes();
			utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT);
			m_iStageLimitS = 35;
		}
		else if (m_sName == "STAGE_ENEMY_FOUND")
		{
			// 双方に撃たせない。敵を見つけたことだけで、上がるのを見る
			utility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);
			if (!SpawnApproachingEnemy(origin, true))
				return;
		}
		else if (m_sName == "STAGE_FIRING")
		{
			// 敵にだけ、撃たせない。撃たれずに、自分から撃ち始めるのを見る
			if (!SpawnApproachingEnemy(origin, true))
				return;
		}
		else if (m_sName == "STAGE_SHOT_AT")
		{
			// こちらにだけ、撃たせない。撃ち始めずに、撃たれるのを見る
			utility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);
			if (!SpawnApproachingEnemy(origin, false))
				return;
		}
		else if (m_sName == "STAGE_GUNSHOT_FAR")
		{
			// 見ている分隊には、撃たせない。銃声で知った相手を、自分から撃ち始めると、銃声だけを見たことにならない
			utility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);
			if (!SpawnDistantFight(origin, 350))
				return;
		}
		else if (m_sName == "STAGE_GUNSHOT_NEAR")
		{
			utility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);
			if (!SpawnDistantFight(origin, 150))
				return;
		}
		else if (m_sName == "STAGE_SHOUT" || m_sName == "STAGE_SHOUT_FAR")
		{
			// 味方の分隊を、声の届く距離 (100 m) の中と外に出す。WatchStage が、少し後に、その分隊に「撃たれた」を与える。
			// 弾は飛ばさない。銃声や至近弾が届くと、叫び声だけを見たことにならない
			float distance = SHOUT_NEAR_M;
			if (m_sName == "STAGE_SHOUT_FAR")
				distance = SHOUT_FAR_M;

			vector shouterPos;
			if (FindLandPoint(origin, distance, shouterPos))
				m_ThirdGroup = SCR_AIGroup.Cast(SpawnAt(GROUP_USSR, shouterPos));

			if (!m_ThirdGroup)
			{
				Fail("no place for the shouting squad");
				return;
			}

			m_vFight = shouterPos;
			m_iStageLimitS = 20;
		}
		else if (m_sName == "STAGE_SHOUT_ENEMY")
		{
			// 敵の分隊を、声の届く距離の中に出して、「撃たれた」を与える。敵の叫び声では、上がらないことを見る。
			// 双方に撃たせない。敵の姿を見て、接敵間近に上がるのは、構わない
			utility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);
			vector enemyPos;
			if (FindLandPoint(origin, SHOUT_NEAR_M, enemyPos))
				m_EnemyGroup = SCR_AIGroup.Cast(SpawnAt(GROUP_US, enemyPos));

			SCR_AIGroupUtilityComponent enemyUtility = GetUtility(m_EnemyGroup);
			if (!enemyUtility)
			{
				Fail("no enemy group");
				return;
			}

			m_bEnemySpawned = true;
			enemyUtility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);
			m_iStageLimitS = 20;
		}
		else if (m_sName.StartsWith("STAGE_DESTINATION"))
		{
			// 離れた所に、味方の分隊を出す。WatchStage が、少し後に、その分隊に「撃たれた」を与えて、戦闘の場所を記録させ、
			// 見ている分隊に、移動を命じる。行き先は、戦闘の場所か、反対の側の、戦闘と関係のない場所
			float fightDistance = FIGHT_DISTANCE_M;
			if (m_sName == "STAGE_DESTINATION_ARRIVED" || m_sName == "STAGE_DESTINATION_PATROL")
				fightDistance = FIGHT_NEAR_DEFENDED_M;

			vector fightPos;
			if (FindLandPoint(origin, fightDistance, fightPos))
				m_ThirdGroup = SCR_AIGroup.Cast(SpawnAt(GROUP_USSR, fightPos));

			if (!m_ThirdGroup)
			{
				Fail("no place for the fighting squad");
				return;
			}

			m_vShareTarget = fightPos;
			m_vFight = fightPos;
			m_iStageLimitS = 150;
			if (m_sName == "STAGE_DESTINATION_OTHER")
			{
				m_vShareTarget = origin - (fightPos - origin);
				m_vShareTarget[1] = GetGame().GetWorld().GetSurfaceY(m_vShareTarget[0], m_vShareTarget[2]);
				if (m_vShareTarget[1] <= 1)
				{
					Fail("no place for the other destination");
					return;
				}

				m_iStageLimitS = 40;
			}

			if (m_sName == "STAGE_DESTINATION_ARRIVED")
			{
				// 自分の位置を守っている分隊。守っている場所は、戦闘の場所から 300 m 以内だが、もう着いているので、
				// 目的地として数えず、上がらないことを見る
				m_vShareTarget = origin;
				m_iStageLimitS = 30;
			}

			if (m_sName == "STAGE_DESTINATION_PATROL")
			{
				// 戦闘の場所の近くの2点を、巡回する分隊。2点のどちらも、戦闘の場所から 300 m 以内。
				// 最初に1回、警戒と接敵間近に上がり、下がった後は、巡回で点に着いたり、離れたりしても、上がり直さないことを見る。
				// 待てる時間で下がるように、保つ時間を縮める
				vector toFight = fightPos - origin;
				toFight[1] = 0;
				toFight.Normalize();
				m_vPatrolA = origin + toFight * PATROL_LEG_M;
				m_vPatrolB = origin - toFight * PATROL_LEG_M;
				m_vPatrolA[1] = GetGame().GetWorld().GetSurfaceY(m_vPatrolA[0], m_vPatrolA[2]);
				m_vPatrolB[1] = GetGame().GetWorld().GetSurfaceY(m_vPatrolB[0], m_vPatrolB[2]);
				if (m_vPatrolA[1] <= 1 || m_vPatrolB[1] <= 1)
				{
					Fail("no place for the patrol");
					return;
				}

				m_vShareTarget = m_vPatrolA;
				ShortenHoldTimes();
			}

			// 巡回の経路に、戦闘の場所が入っている場合と、命令の後で、目的地で戦闘が始まる場合。上がるのは、警戒まで見る
			if (m_sName == "STAGE_DESTINATION_CYCLE" || m_sName == "STAGE_DESTINATION_LATE")
				m_iStageLimitS = 40;

			if (m_sName == "STAGE_DESTINATION_AGAIN")
			{
				// 戦闘の場所へ向かう命令を取り消して、段階が平時まで下がった後で、同じ場所へ、命令し直す。
				// 戦闘の場所の記録は、その間、更新されない。記録が古いままでも、新しい命令で、もう一度、警戒に上がることを見る。
				// 待てる時間で下がるように、保つ時間を縮める
				ShortenHoldTimes();
				m_iStageLimitS = 70;
			}
		}
		else
		{
			Fail("unknown case");
			return;
		}

		m_Queue.CallLater(WatchStage, CONTACT_STEP_S * 1000);
	}

	//------------------------------------------------------------------------------------------------
	//! 本番の保つ時間 (1分〜10分) では、ケースの時間で下がるのを待てない。3つの段階をまとめて縮める。
	//! 元の値は、ケースの終わりに SKMT_Case が戻す
	protected void ShortenHoldTimes()
	{
		SaveHoldTimes();
		SKM_AlertTuning.s_iEngagedHoldMs = STAGE_TEST_HOLD_MS;
		SKM_AlertTuning.s_iContactNearHoldMs = STAGE_TEST_HOLD_MS;
		SKM_AlertTuning.s_iWaryHoldMs = STAGE_TEST_HOLD_MS;
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchStage()
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility)
		{
			// 全員が倒れると、分隊が消える。撃たれるケースでは、起きうる。最後に読んだ記録で、判定する
			EndStage();
			return;
		}

		m_iWatchedS += CONTACT_STEP_S;
		// 敵の兵士は、分隊を出してから少し後に出そろうので、毎回かける
		KeepAwake(m_EnemyGroup);
		KeepAwake(m_ThirdGroup);
		if (m_iWatchedS == SHARE_AT_S && IsShareCase())
			PrepareShare();

		if (m_sName == "STAGE_DESTINATION_PATROL")
		{
			// 巡回の2点に、どちらも着いたかを見る。着いていなければ、上がり直さなくても、何も見たことにならない
			vector patrolPos = m_Group.GetCenterOfMass();
			IEntity patrolLeader = m_Group.GetLeaderEntity();
			if (patrolLeader)
				patrolPos = patrolLeader.GetOrigin();

			if (vector.DistanceXZ(patrolPos, m_vPatrolA) <= PATROL_REACHED_M)
				m_bPatrolReachedA = true;

			if (m_bPatrolReachedA && vector.DistanceXZ(patrolPos, m_vPatrolB) <= PATROL_REACHED_M)
				m_bPatrolReachedB = true;

			SKMT_Log.Line(string.Format("PATROLWATCH,t=%1,toA=%2,toB=%3,stage=%4", m_iWatchedS, Math.Round(vector.DistanceXZ(patrolPos, m_vPatrolA)), Math.Round(vector.DistanceXZ(patrolPos, m_vPatrolB)), typename.EnumToString(SKM_EAlertStage, utility.SKM_GetState().GetStage())));
		}

		// 「上がらない」ことを見る目的地のケースは、命令が、最後まで分隊に残っていたかを見る。命令が入っていなかったり、
		// 外れていたりしたら、上がらなくても、何も見たことにならない
		if ((m_sName == "STAGE_DESTINATION_ARRIVED" || m_sName == "STAGE_DESTINATION_OTHER") && m_iWatchedS > SHARE_AT_S)
			m_bShareWpKept = ShareWpIsOnSquad();

		if (m_sName == "STAGE_DESTINATION_LATE" && m_iWatchedS == LATE_FIGHT_AT_S)
		{
			// 戦闘を起こす前に、目的地のきっかけが届いていたら、命令の後の戦闘で上がったことにならない。
			// 命令が分隊に入っていなければ、戦闘を起こしても、何も見たことにならない
			bool tooEarly = utility.SKM_GetState().HasReceived(SKM_EAlertReason.HEADING_TO_FIGHT);
			bool ordered = ShareWpIsOnSquad();
			MakeEngaged(m_ThirdGroup);
			if (tooEarly || !ordered)
				m_bSharePrepared = false;
		}

		if (m_sName == "STAGE_DESTINATION_AGAIN" && m_iWatchedS == REORDER_CANCEL_AT_S && m_ShareWp)
			m_Group.RemoveWaypoint(m_ShareWp);

		if (m_sName == "STAGE_DESTINATION_AGAIN" && m_iWatchedS == REORDER_AT_S)
		{
			// 命令し直す前に、平時まで下がっていなければ、2回目に上がったことを、記録から見分けられない
			AIWaypoint again = AIWaypoint.Cast(SpawnAt(WP_MOVE, m_vShareTarget));
			if (again && utility.SKM_GetState().GetStage() == SKM_EAlertStage.CALM)
				m_Group.AddWaypoint(again);
			else
				m_bSharePrepared = false;
		}

		// 敵を出さないケースもここを通る。敵が要るケースは、出せなければ、その時点で失敗にしているので、出したケースでだけ歩かせる。
		// 出した敵が全員倒れて分隊が消えた回は、SendEnemyTo が ENEMYNOTSENT の行を残す
		if (m_iWatchedS == ENEMY_MOVE_AT_S && m_bEnemySpawned && m_sName != "STAGE_GUNSHOT_FAR" && m_sName != "STAGE_GUNSHOT_NEAR" && !IsShareCase())
			SendEnemyTo(m_Group.GetCenterOfMass());

		if (m_sName == "STAGE_KEEP" && m_iWatchedS <= STAGE_KEEP_UNTIL_S)
			utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT);

		SKM_SquadState state = utility.SKM_GetState();

		int enemies;
		if (m_EnemyGroup)
			enemies = m_EnemyGroup.GetAgentsCount();

		SKMT_Log.Line(string.Format("STAGEWATCH,t=%1,stage=%2,reason=%3,agents=%4,enemies=%5", m_iWatchedS, typename.EnumToString(SKM_EAlertStage, state.GetStage()), typename.EnumToString(SKM_EAlertReason, state.GetLastReason()), m_Group.GetAgentsCount(), enemies));
		state.GetHistory(m_aStageHistory, m_aStageTimesMs);
		RememberReceived(state);
		vector danger;
		if (state.GetDangerPos(danger))
			m_vDanger = danger;

		// 撃ち合いのケースは、長く見るほど、分隊が全滅して、結果がばらつく。期待した記録が出たら、そこで終える
		// 目的地のケースは、歩く時間がばらつくので、同じく、期待した記録が出たら終える
		bool fightCase = m_sName == "STAGE_SHOT_AT" || m_sName == "STAGE_FIRING" || (m_sName.StartsWith("STAGE_DESTINATION") && m_sName != "STAGE_DESTINATION_OTHER" && m_sName != "STAGE_DESTINATION_ARRIVED" && m_sName != "STAGE_DESTINATION_PATROL");
		bool done = m_iWatchedS >= m_iStageLimitS;
		if (fightCase && !m_aStageHistory.IsEmpty() && JudgeStage(m_aStageHistory, m_aStageTimesMs).IsEmpty())
			done = true;

		if (!done)
		{
			m_Queue.CallLater(WatchStage, CONTACT_STEP_S * 1000);
			return;
		}

		EndStage();
	}

	//------------------------------------------------------------------------------------------------
	protected void EndStage()
	{
		string joined;
		foreach (int i, string entry : m_aStageHistory)
		{
			if (i > 0)
				joined += "|";

			joined += entry;
		}

		string received;
		foreach (int r, SKM_EAlertReason reason : m_aStageReceived)
		{
			if (r > 0)
				received += "|";

			received += typename.EnumToString(SKM_EAlertReason, reason);
		}

		// 分隊の一覧に、このケースで出した分隊のほかが、残っていないか。前のケースの分隊は、後始末で消してある。
		// 消えた分隊への参照が、一覧から外れていれば、残らない。数ではなく、どの分隊かで見る。数だけだと、このケースの分隊が
		// 1つ入りそこねて、前のケースの分隊が1つ残っていても、合ってしまう
		array<SCR_AIGroupUtilityComponent> registered = {};
		SKM_SquadRegistry.GetSquads(registered);
		int strangers;
		foreach (SCR_AIGroupUtilityComponent known : registered)
		{
			SCR_AIGroup owner = known.m_Owner;
			if (owner != m_Group && owner != m_EnemyGroup && owner != m_ThirdGroup)
				strangers++;
		}

		SKMT_Log.Line(string.Format("STAGE,case=%1,history=%2,received=%3,endedAt=%4,registered=%5", m_sName, joined, received, m_iWatchedS, registered.Count()));
		string problem = JudgeStage(m_aStageHistory, m_aStageTimesMs);
		if (problem.IsEmpty())
			problem = JudgeDanger();

		if (problem.IsEmpty() && strangers > 0)
			problem = "squads of earlier cases stayed in the squad registry";

		if (problem.IsEmpty())
			Finish();
		else
			Fail(problem);
	}

	//------------------------------------------------------------------------------------------------
	//! 敵のいそうな所として覚えた位置が、銃声や、味方の戦闘の位置に合うか。隠れる向きは、これで決まるが、段階の記録には出ない
	protected string JudgeDanger()
	{
		SKMT_Log.Line(string.Format("STAGEDANGER,case=%1,danger=%2,fight=%3", m_sName, m_vDanger, m_vFight));
		if (m_sName == "STAGE_DECAY_AT_FIGHT" && m_vDanger != vector.Zero)
			return "the squad took its own fight for the enemy";

		if (m_sName != "STAGE_GUNSHOT_NEAR" && m_sName != "STAGE_SHOUT" && m_sName != "STAGE_DESTINATION")
			return string.Empty;

		if (m_vDanger == vector.Zero || vector.DistanceXZ(m_vDanger, m_vFight) > DANGER_ERROR_M)
			return "the squad does not know where the danger is";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! 段階の記録を、ケースの期待と比べる。合っていれば空、違えば、その理由を返す
	protected string JudgeStage(notnull array<string> history, notnull array<float> timesMs)
	{
		if (IsShareCase())
			return JudgeShare(history);

		if (history.IsEmpty())
			return "the stage never changed";

		if (m_sName == "STAGE_KEEP")
		{
			if (history[0] != "CALM>ENGAGED:SHOT_AT")
				return "the squad did not start engaged";

			if (history.Count() < 2 || history[1] != "ENGAGED>CONTACT_NEAR:DECAY")
				return "the stage did not go down after the stimuli stopped";

			// 最後のきっかけは、始めてから STAGE_KEEP_UNTIL_S 秒後。そこから、保つ時間がたつまでは、下がってはいけない。
			// 呼び出しの時刻のずれの分だけ、少し緩めてある
			float minMs = STAGE_KEEP_UNTIL_S * 1000 + STAGE_TEST_HOLD_MS - 500;
			if (timesMs[1] - timesMs[0] < minMs)
				return "the stage went down while it was being stimulated";

			if (timesMs[1] - timesMs[0] > minMs + STAGE_DECAY_SLACK_MS)
				return "the stage stayed up too long after the stimuli stopped";

			return string.Empty;
		}

		if (m_sName == "STAGE_DECAY" || m_sName == "STAGE_DECAY_AT_FIGHT")
		{
			// 準備が効いたかを見る。目的地が、戦闘の場所に当たっていなければ、ふつうの STAGE_DECAY と同じで、何も足していない
			if (m_sName == "STAGE_DECAY_AT_FIGHT" && !(Received(SKM_EAlertReason.HEADING_TO_FIGHT) && Received(SKM_EAlertReason.NEAR_FIGHT)))
				return "the destination was not seen as a fight site";

			array<string> expected = {"CALM>ENGAGED:SHOT_AT", "ENGAGED>CONTACT_NEAR:DECAY", "CONTACT_NEAR>WARY:DECAY", "WARY>CALM:DECAY"};
			if (history.Count() != expected.Count())
				return "expected four changes";

			foreach (int i, string entry : expected)
			{
				if (history[i] != entry)
					return "unexpected change: " + history[i];
			}

			// 並びだけでなく、間隔も見る。保つ時間を待たずに下がる、1回で何段も下がる、という誤りは、並びには出ない
			for (int k = 1; k < timesMs.Count(); k++)
			{
				if (timesMs[k] - timesMs[k - 1] < STAGE_TEST_HOLD_MS)
					return "the stage went down before the hold time passed";

				if (timesMs[k] - timesMs[k - 1] > STAGE_TEST_HOLD_MS + STAGE_DECAY_SLACK_MS)
					return "the stage stayed up too long after the hold time passed";
			}

			return string.Empty;
		}

		if (m_sName == "STAGE_ENEMY_FOUND")
		{
			if (history[0] != "CALM>CONTACT_NEAR:ENEMY_FOUND")
				return "the first change is not ENEMY_FOUND";

			if (HistoryHas(history, ">ENGAGED:"))
				return "the squad became engaged although nobody may fire";

			return string.Empty;
		}

		if (m_sName == "STAGE_FIRING")
		{
			if (Received(SKM_EAlertReason.SHOT_AT))
				return "the squad was shot at although the enemy holds fire";

			if (!HistoryHas(history, ">ENGAGED:FIRING"))
				return "the squad did not become engaged by firing";

			return string.Empty;
		}

		if (m_sName == "STAGE_SHOT_AT")
		{
			if (Received(SKM_EAlertReason.FIRING))
				return "the squad fired although it holds fire";

			if (!HistoryHas(history, ">ENGAGED:SHOT_AT"))
				return "the squad did not become engaged by being shot at";

			return string.Empty;
		}

		if (m_sName == "STAGE_GUNSHOT_FAR")
		{
			if (history[0] != "CALM>WARY:GUNSHOT_FAR")
				return "the first change is not GUNSHOT_FAR";

			// 遠くの銃声だけなら、警戒より上がらない。上がったなら、敵が見えたか、弾が届いていて、遠くの銃声を見たことにならない。
			// 段階は、変わるたびに記録に残る (SKM_SquadState.SetStage) ので、警戒より上がったら、記録は2件以上になる
			if (history.Count() != 1)
				return "the stage went above wary";

			return string.Empty;
		}

		if (history[0] != "CALM>CONTACT_NEAR:GUNSHOT_NEAR")
			return "the first change is not GUNSHOT_NEAR";

		// 銃声のほかに、弾や、敵の姿が届いていたら、近くの銃声だけを見たことにならない
		if (Received(SKM_EAlertReason.SHOT_AT) || Received(SKM_EAlertReason.ENEMY_FOUND) || Received(SKM_EAlertReason.FIRING))
			return "something other than gunshots reached the squad";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! 別の分隊から伝わるきっかけ (叫び声、戦闘の場所) を見るケースか
	protected bool IsShareCase()
	{
		return m_sName.StartsWith("STAGE_SHOUT") || m_sName.StartsWith("STAGE_DESTINATION");
	}

	//------------------------------------------------------------------------------------------------
	//! 別の分隊に「撃たれた」を与える。目的地のケースでは、続けて、見ている分隊に移動を命じる
	protected void PrepareShare()
	{
		SCR_AIGroup source = m_ThirdGroup;
		if (m_sName == "STAGE_SHOUT_ENEMY")
			source = m_EnemyGroup;

		// 命令の後で戦闘が始まるケースは、ここでは、命令だけを出す。戦闘は、WatchStage が、後で起こす。
		// 準備が済んだ、とするのも、戦闘を起こして、それを確かめた後
		if (m_sName != "STAGE_DESTINATION_LATE")
			MakeEngaged(source);

		if (!m_sName.StartsWith("STAGE_DESTINATION"))
			return;

		ResourceName wpPrefab = WP_MOVE;
		if (m_sName == "STAGE_DESTINATION_ARRIVED")
			wpPrefab = WP_DEFEND;

		m_ShareWp = AIWaypoint.Cast(SpawnAt(wpPrefab, m_vShareTarget));
		if (!m_ShareWp)
		{
			m_bSharePrepared = false;
			return;
		}

		if (m_sName != "STAGE_DESTINATION_CYCLE" && m_sName != "STAGE_DESTINATION_PATROL")
		{
			m_Group.AddWaypoint(m_ShareWp);
			return;
		}

		// 本体のエディターと同じ組み方で、巡回にする。経路のウェイポイントを、周回のウェイポイントの中に入れて、
		// 分隊には、周回のウェイポイントだけを渡す
		vector backPos = m_Group.GetCenterOfMass();
		if (m_sName == "STAGE_DESTINATION_PATROL")
			backPos = m_vPatrolB;

		AIWaypoint back = AIWaypoint.Cast(SpawnAt(WP_MOVE, backPos));
		AIWaypointCycle cycle = AIWaypointCycle.Cast(SpawnAt(WP_CYCLE, m_Group.GetCenterOfMass()));
		if (!back || !cycle)
		{
			m_bSharePrepared = false;
			return;
		}

		array<AIWaypoint> route = {m_ShareWp, back};
		cycle.SetWaypoints(route);
		m_Group.AddWaypoint(cycle);
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊に「撃たれた」を与えて、交戦にする。準備が効いたかを、読んで確かめる。効いていなければ、伝わらなくても、何も見たことにならない。
	//! 「上がらないこと」を見るケースは、何も伝えようとしていなくても、同じ結果になる。そのため、交戦になったことだけでなく、
	//! 伝える処理が動く条件 (戦闘の場所が記録された、見ている分隊が、分隊の一覧に入っていて、休止していない) も見る
	protected void MakeEngaged(SCR_AIGroup group)
	{
		SCR_AIGroupUtilityComponent sourceUtility = GetUtility(group);
		m_bSharePrepared = false;
		if (!sourceUtility)
			return;

		sourceUtility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT);
		float nowMs = GetGame().GetWorld().GetWorldTime();
		m_bSharePrepared = sourceUtility.SKM_GetState().GetStage() == SKM_EAlertStage.ENGAGED && FightWasRecordedAt(sourceUtility, nowMs) && WatchedSquadListens(nowMs);
	}

	//------------------------------------------------------------------------------------------------
	//! その分隊の今の位置に、その陣営の戦闘の場所が、記録されているか。記録が1つでもあるか、では見ない。
	//! 別の分隊の記録があるだけでは、この分隊の「撃たれた」が、伝える処理まで届いたことにならない
	protected bool FightWasRecordedAt(notnull SCR_AIGroupUtilityComponent sourceUtility, float nowMs)
	{
		vector pos;
		if (!sourceUtility.m_Owner || !SKM_AlertEvents.GetSquadPos(sourceUtility, pos))
			return false;

		Faction faction = sourceUtility.m_Owner.GetFaction();
		if (!faction)
			return false;

		array<SKM_FightSite> sites = {};
		SKM_FightSites.FindNear(faction, pos, 5, nowMs, sites);
		return !sites.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	//! ケースが出した命令のウェイポイントが、今、見ている分隊に入っているか
	protected bool ShareWpIsOnSquad()
	{
		if (!m_Group || !m_ShareWp)
			return false;

		array<AIWaypoint> current = {};
		m_Group.GetWaypoints(current);
		return current.Contains(m_ShareWp);
	}

	//------------------------------------------------------------------------------------------------
	//! 見ている分隊が、叫び声を受け取れる状態か (分隊の一覧に入っていて、時間で下げる処理が、最近、動いている)
	protected bool WatchedSquadListens(float nowMs)
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility)
			return false;

		array<SCR_AIGroupUtilityComponent> registered = {};
		SKM_SquadRegistry.GetSquads(registered);
		return registered.Contains(utility) && utility.SKM_GetState().IsUpdatedRecently(nowMs);
	}

	//------------------------------------------------------------------------------------------------
	protected string JudgeShare(notnull array<string> history)
	{
		if (!m_bSharePrepared)
			return "the preparation did not take effect (the other squad engaged, the fight site recorded, the watched squad listening, the order given)";

		// 弾も、銃声も、飛ばしていない。届いていたら、別のきっかけで上がっても、見分けられない
		bool direct = Received(SKM_EAlertReason.GUNSHOT_FAR) || Received(SKM_EAlertReason.GUNSHOT_NEAR) || Received(SKM_EAlertReason.SHOT_AT) || Received(SKM_EAlertReason.FIRING);

		if (m_sName == "STAGE_SHOUT")
		{
			if (history.IsEmpty() || history[0] != "CALM>CONTACT_NEAR:SHOUT_HEARD")
				return "the shout did not raise the stage";

			if (direct || Received(SKM_EAlertReason.ENEMY_FOUND))
				return "something other than the shout reached the squad";

			return string.Empty;
		}

		if (m_sName == "STAGE_SHOUT_FAR")
		{
			if (!history.IsEmpty() || Received(SKM_EAlertReason.SHOUT_HEARD))
				return "the shout reached a squad out of range";

			return string.Empty;
		}

		if (m_sName == "STAGE_SHOUT_ENEMY")
		{
			if (Received(SKM_EAlertReason.SHOUT_HEARD))
				return "the shout of an enemy squad raised the stage";

			return string.Empty;
		}

		if (m_sName == "STAGE_DESTINATION_PATROL")
		{
			if (!m_bPatrolReachedA || !m_bPatrolReachedB)
				return "the patrol did not reach both points";

			int headings;
			int nears;
			foreach (string change : history)
			{
				if (change.EndsWith(":HEADING_TO_FIGHT"))
					headings++;

				if (change.EndsWith(":NEAR_FIGHT"))
					nears++;
			}

			// 最初の1回は、上がる。その後、記録も命令も変わっていないので、点に着いても、離れても、上がり直してはいけない
			if (headings + nears == 0 || !HistoryHas(history, ">CALM:DECAY"))
				return "the squad was not raised once and then calmed down";

			if (headings > 1 || nears > 1)
				return "the patrol was raised again although neither the fight record nor the order changed";

			if (direct || Received(SKM_EAlertReason.ENEMY_FOUND) || Received(SKM_EAlertReason.SHOUT_HEARD))
				return "something other than the destination raised the stage";

			return string.Empty;
		}

		if (m_sName == "STAGE_DESTINATION_ARRIVED")
		{
			if (!m_bShareWpKept)
				return "the defend order did not stay on the squad";

			if (!history.IsEmpty() || Received(SKM_EAlertReason.HEADING_TO_FIGHT) || Received(SKM_EAlertReason.NEAR_FIGHT))
				return "a squad that had already arrived was raised by a fight near its position";

			return string.Empty;
		}

		if (m_sName == "STAGE_DESTINATION_CYCLE" || m_sName == "STAGE_DESTINATION_LATE")
		{
			if (history.IsEmpty() || history[0] != "CALM>WARY:HEADING_TO_FIGHT")
				return "the squad did not become wary although its route leads to the fight";

			if (direct || Received(SKM_EAlertReason.ENEMY_FOUND) || Received(SKM_EAlertReason.SHOUT_HEARD))
				return "something other than the destination raised the stage";

			return string.Empty;
		}

		if (m_sName == "STAGE_DESTINATION_AGAIN")
		{
			// 平時から、目的地で警戒に上がった回数。1回目は最初の命令、2回目は、平時まで下がった後の、命令し直し
			int raised;
			foreach (string entry : history)
			{
				if (entry == "CALM>WARY:HEADING_TO_FIGHT")
					raised++;
			}

			if (raised < 2)
				return "the squad did not become wary again when ordered to the same fight";

			if (direct || Received(SKM_EAlertReason.ENEMY_FOUND) || Received(SKM_EAlertReason.SHOUT_HEARD))
				return "something other than the destination raised the stage";

			return string.Empty;
		}

		if (m_sName == "STAGE_DESTINATION")
		{
			if (history.IsEmpty() || history[0] != "CALM>WARY:HEADING_TO_FIGHT")
				return "the squad did not become wary when ordered to the fight";

			if (!HistoryHas(history, "WARY>CONTACT_NEAR:NEAR_FIGHT"))
				return "the stage did not rise when the squad came near the fight";

			if (direct || Received(SKM_EAlertReason.ENEMY_FOUND) || Received(SKM_EAlertReason.SHOUT_HEARD))
				return "something other than the destination raised the stage";

			return string.Empty;
		}

		if (!m_bShareWpKept)
			return "the order to the other destination did not stay on the squad";

		if (!history.IsEmpty() || Received(SKM_EAlertReason.HEADING_TO_FIGHT) || Received(SKM_EAlertReason.NEAR_FIGHT))
			return "the stage rose although the destination is away from the fight";

		return string.Empty;
	}


	//------------------------------------------------------------------------------------------------
	//! 離れた所で、敵の分隊と、味方の別の分隊に、撃ち合いをさせる。見ている分隊には、銃声だけが届く。
	//! 味方の分隊を、敵より遠い側に置く。敵の弾が、見ている分隊とは逆の向きに飛ぶようにするため
	protected bool SpawnDistantFight(vector origin, float distance)
	{
		array<vector> dirs = {Vector(0.8, 0, 0.6), Vector(-0.8, 0, -0.6), Vector(-0.6, 0, 0.8), Vector(0.6, 0, -0.8)};
		foreach (vector dir : dirs)
		{
			vector enemyPos = origin + dir * distance;
			vector friendPos = origin + dir * (distance + 40);
			enemyPos[1] = GetGame().GetWorld().GetSurfaceY(enemyPos[0], enemyPos[2]);
			friendPos[1] = GetGame().GetWorld().GetSurfaceY(friendPos[0], friendPos[2]);
			if (enemyPos[1] <= 1 || friendPos[1] <= 1)
				continue;

			m_EnemyGroup = SCR_AIGroup.Cast(SpawnAt(GROUP_US, enemyPos));
			m_ThirdGroup = SCR_AIGroup.Cast(SpawnAt(GROUP_USSR, friendPos));
			m_vFight = enemyPos;
			break;
		}

		if (!m_EnemyGroup || !m_ThirdGroup)
		{
			Fail("no place for the distant fight");
			return false;
		}

		return true;
	}
}
