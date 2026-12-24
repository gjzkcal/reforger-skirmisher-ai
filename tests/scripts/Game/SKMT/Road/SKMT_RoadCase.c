//! 兵士1人の、道路のそばにいた回数と、武器を構えていた回数
class SKMT_RoadTally
{
	int m_iSamples;
	int m_iOnRoad;
	int m_iRaised;
}

//! 分隊に、道路に沿っても、道路を外れても行ける場所への移動を命じて、道路のそばにいた割合を測る。
//! ROAD_CALM: 平時。ROAD_WARY: 警戒で出発する。ROAD_RISE: 平時で出発し、途中で警戒に上がる。
//! ROAD_STRAIGHT: 警戒で、まっすぐな道路の先へ出発する。最短の道筋を選ぶだけの兵士は、道路を歩く。
//! ROAD_FALL: 警戒で出発し、途中で平時に戻る。ROAD_CALMED: 一度警戒に上がり、平時に戻ってから出発する。
//! ROAD_SETTLED: 警戒で移動を終え、移動の行動が終わった後に、平時に戻る
class SKMT_RoadCase : SKMT_Case
{
	static const int SPAWN_WAIT_MS = 6000;
	static const int SAMPLE_MS = 1000;
	static const int CASE_MAX_S = 170;
	static const float ARRIVE_M = 10;
	static const float COMPLETION_M = 8;
	// 目的地を選ぶ距離と、道路から外れているとみなす距離
	static const float ROUTE_MIN_M = 150;
	static const float ROUTE_MAX_M = 230;
	static const float OFF_ROAD_M = 12;
	static const float DETOUR_MAX = 1.5;
	static const float OFF_ROAD_SHARE_MIN = 0.5;
	// 道路の端から、これより近ければ「道路のそば」。隊形の、道の両側に分かれた兵士も数えるため、端より広く取る
	static const float ROADSIDE_M = 3;
	static const int CHANGE_AT_S = 20;
	// 途中で切り替えるケースで、出発した後と、切り替えた後の、道路から離れ、構えを変えるまでの間は、数えない。
	// 出発点が道路の上なので、数えると、避ける兵士でも、切り替える前の割合が 0.42 になった (2026-12-22)
	static const int CHANGE_SETTLE_S = 8;
	static const int CALMED_HOLD_MS = 6000;
	static const int CALMED_WAIT_MS = 14000;
	static const int SETTLE_WAIT_MS = 8000;
	static const int LOWER_WATCH_MS = 500;
	static const int LOWER_EXTRA_MS = 20000;
	// まっすぐな道路の先を選ぶときの、直線の距離の下限と、道路の上を通る割合
	static const float STRAIGHT_MIN_M = 100;
	static const float ON_ROAD_SHARE_MIN = 0.9;
	static const float CALM_ROAD_MIN = 0.5;
	// くさび形の隊形の、いちばん外の1人は、本体のままでも、道路の端から離れて歩く (2026-12-22、0〜0.11)
	static const int CALM_OUTER_SOLDIERS = 1;
	// 途中で平時に戻った分隊では、戻った後に、少なくともこの人数が道路を歩く。2026-12-22 に流した回は、どれも2人が 1.0 だった
	static const int FALL_ROAD_SOLDIERS = 2;
	static const int SQUAD_SOLDIERS = 4;
	// 避けない兵士は、いちばん外の1人を除いて、0.9 を超える (2026-12-22)
	static const float AVOID_ROAD_MAX = 0.5;
	static const float AVOID_RAISED_MIN = 0.7;
	static const float CALM_RAISED_MAX = 0.2;
	static const string VANILLA_FORMATION = "Wedge";

	protected RoadNetworkManager m_Roads;
	protected vector m_vFrom;
	protected vector m_vTo;
	protected AIWaypoint m_Waypoint;
	// 組み立て直しの後も、次のウェイポイントが、順番どおりに残っているのを見る。ケースは、最初の目的地に着いたら終わる
	protected AIWaypoint m_NextWaypoint;
	protected bool m_bChanged;
	protected bool m_bAvoidedBeforeCalm;
	protected bool m_bWaypointKept = true;
	protected bool m_bWasWary;
	// 出発の時点で、この Mod ではなく、本体が構えさせていた兵士。本体は、待機の間に構えさせることがあり、隊形の移動では下ろさない。
	// 機能を切った回でも、6回のうち5回で、1人が構えたまま歩いた (1.9.0.37、2026-12-22)
	protected ref array<AIAgent> m_aRaisedByGame = {};
	protected string m_sFormationOnArrival;
	protected int m_iRaisedByModOnArrival;
	// 平時に戻す直前に構えさせて、まだ下りたのを見ていない兵士
	protected ref array<SCR_ChimeraAIAgent> m_aToLower = {};
	protected int m_iLowerExtraMs;
	protected int m_iRaisedAtCalm;
	protected ref array<SCR_ChimeraAIAgent> m_aLoweredByMod = {};
	protected ref map<AIAgent, ref SKMT_RoadTally> m_mTallies = new map<AIAgent, ref SKMT_RoadTally>();
	protected ref map<AIAgent, ref SKMT_RoadTally> m_mBeforeTallies = new map<AIAgent, ref SKMT_RoadTally>();
	protected float m_fSpreadSumM;
	protected int m_iSpreadSamples;

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		ChimeraAIWorld aiWorld = ChimeraAIWorld.Cast(GetGame().GetAIWorld());
		if (aiWorld)
			m_Roads = aiWorld.GetRoadNetworkManager();

		m_vFrom = GetSite();
		if (!m_Roads || !PickDestination())
		{
			Fail("no route near the site");
			return;
		}

		m_Group = SCR_AIGroup.Cast(SpawnAt(GROUP_US, m_vFrom));
		if (!m_Group)
		{
			Fail("no group");
			return;
		}

		m_Queue.CallLater(Prepare, SPAWN_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void Prepare()
	{
		KeepAwake(m_Group);
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility)
		{
			Fail("no utility");
			return;
		}

		if (m_sName == "ROAD_CALMED")
		{
			SaveHoldTimes();
			SKM_AlertTuning.s_iWaryHoldMs = CALMED_HOLD_MS;
			MakeWary(utility);
			m_Queue.CallLater(NoteAvoided, CALMED_HOLD_MS - 1000);
			m_Queue.CallLater(Go, CALMED_WAIT_MS);
			return;
		}

		if (m_sName == "ROAD_WARY" || m_sName == "ROAD_STRAIGHT" || m_sName == "ROAD_FALL" || m_sName == "ROAD_SETTLED")
			MakeWary(utility);

		// 段階の変化は、2秒おきに見直される。出発の前に、行き渡らせる
		m_Queue.CallLater(Go, 3000);
	}

	//------------------------------------------------------------------------------------------------
	protected void MakeWary(notnull SCR_AIGroupUtilityComponent utility)
	{
		utility.SKM_Stimulate(SKM_EAlertStage.WARY, SKM_EAlertReason.GUNSHOT_FAR);
	}

	//------------------------------------------------------------------------------------------------
	protected void NoteAvoided()
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		m_bAvoidedBeforeCalm = utility && utility.SKM_GetMovement().AvoidsRoads();
		m_bWasWary = utility && IsWary(utility);
	}

	//------------------------------------------------------------------------------------------------
	protected void Go()
	{
		m_Waypoint = AIWaypoint.Cast(SpawnAt(WP_MOVE, m_vTo));
		m_NextWaypoint = AIWaypoint.Cast(SpawnAt(WP_MOVE, m_vFrom));
		if (!m_Group || !m_Waypoint || !m_NextWaypoint)
		{
			Fail("no group or waypoint");
			return;
		}

		LogSoldiers();
		m_Waypoint.SetCompletionRadius(COMPLETION_M);
		m_Group.AddWaypoint(m_Waypoint);
		// 着いた後も見続けるケースでは、次の目的地へ歩き出させない
		if (m_sName != "ROAD_SETTLED")
			m_Group.AddWaypoint(m_NextWaypoint);

		m_Queue.CallLater(Sample, SAMPLE_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	// 構えたままの兵士がいたときに、この Mod が構えさせたのか、本体の待機の動作が構えさせたのかを、見分けるための記録
	protected void LogSoldiers()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (int i, AIAgent agent : agents)
		{
			SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(agent);
			ChimeraCharacter body = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (!soldier || !soldier.m_UtilityComponent || !body)
				continue;

			bool raised = body.GetCharacterController().IsWeaponRaised();
			if (m_iWatchedS == 0 && raised && !soldier.m_SKM_bRaisedWeapon)
				m_aRaisedByGame.Insert(agent);

			SKMT_Log.Line(string.Format("ROADSOLDIER,%1,t=%2,i=%3,raised=%4,byMod=%5,action=%6", m_sName, m_iWatchedS, i, raised, soldier.m_SKM_bRaisedWeapon, soldier.m_UtilityComponent.GetCurrentAction()));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Sample()
	{
		m_iWatchedS++;
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility)
		{
			Fail("squad gone");
			return;
		}

		if (ChangesMidway() && !m_bChanged && m_iWatchedS >= CHANGE_AT_S)
		{
			m_bChanged = true;
			m_bWasWary = IsWary(utility);
			if (m_sName == "ROAD_RISE")
			{
				MakeWary(utility);
			}
			else
			{
				// 保つ時間を0にすると、次の見直しで、1段下がる
				SaveHoldTimes();
				SKM_AlertTuning.s_iWaryHoldMs = 0;
			}
		}

		vector leaderPos;
		IEntity leader = m_Group.GetLeaderEntity();
		if (leader)
			leaderPos = leader.GetOrigin();

		bool arrived = leader && vector.DistanceXZ(leaderPos, m_vTo) < ARRIVE_M;
		if (!arrived)
		{
			array<AIWaypoint> waypoints = {};
			m_Group.GetWaypoints(waypoints);
			if (waypoints.Find(m_Waypoint) != 0 || (m_sName != "ROAD_SETTLED" && waypoints.Find(m_NextWaypoint) != 1))
				m_bWaypointKept = false;
		}

		Count(leaderPos);
		if (m_iWatchedS == 10)
			LogSoldiers();

		if (m_iWatchedS % 5 == 0)
			SKMT_Log.Line(string.Format("ROADPOS,%1,t=%2,x=%3,z=%4,road=%5,stage=%6,action=%7", m_sName, m_iWatchedS, leaderPos[0], leaderPos[2], RoadEdgeM(leaderPos), utility.SKM_GetState().GetStage(), utility.GetCurrentAction()));

		if (arrived && m_sName == "ROAD_SETTLED")
			Settle(utility);
		else if (arrived || m_iWatchedS >= CASE_MAX_S)
			Judge(arrived, utility);
	}

	//------------------------------------------------------------------------------------------------
	// 着いた後に平時に戻すと、移動の行動はもう始まらないので、本体は隊形を書き直さない
	protected void Settle(notnull SCR_AIGroupUtilityComponent utility)
	{
		m_Queue.Remove(Sample);
		m_bWasWary = IsWary(utility);
		m_sFormationOnArrival = FormationName();
		m_iRaisedByModOnArrival = CountSoldiers(true);
		m_Queue.CallLater(CalmDown, SETTLE_WAIT_MS);
		m_Queue.CallLater(JudgeSettled, SETTLE_WAIT_MS * 2);
	}

	//------------------------------------------------------------------------------------------------
	protected void CalmDown()
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		// 移動が続いていると、本体が、移動の組み立て直しで隊形を書く。この Mod が書き戻したのかを、見分けられない
		if (!utility || IsMoving(utility))
		{
			Fail("squad gone or still moving before calming down");
			return;
		}

		RaiseMarkedSoldiers();
		m_Queue.CallLater(WatchLowering, LOWER_WATCH_MS, true);
		SaveHoldTimes();
		SKM_AlertTuning.s_iWaryHoldMs = 0;
	}

	//------------------------------------------------------------------------------------------------
	override void OnWeaponSetByMod(notnull SCR_ChimeraAIAgent soldier, bool raised)
	{
		if (!raised && !m_aLoweredByMod.Contains(soldier))
			m_aLoweredByMod.Insert(soldier);
	}

	//------------------------------------------------------------------------------------------------
	// 下りたのを見るのは 0.5秒おきなので、その前に印が消えると、判定の時刻に、下りていない兵士として残る
	override void OnMarkClearedByMod(notnull SCR_ChimeraAIAgent soldier)
	{
		m_aToLower.RemoveItem(soldier);
	}

	//------------------------------------------------------------------------------------------------
	// 着いた兵士の武器は、本体の待機の動作が下ろしていることがある。この Mod が下ろすのを見るために、構えた状態から始める
	protected void RaiseMarkedSoldiers()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(agent);
			ChimeraCharacter body = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (!soldier || !soldier.m_SKM_bRaisedWeapon || !body)
				continue;

			body.GetCharacterController().SetWeaponRaised(true);
			m_aToLower.Insert(soldier);
		}

		m_iRaisedAtCalm = m_aToLower.Count();
	}

	//------------------------------------------------------------------------------------------------
	// 終わりの時点だけを見ないのは、下りた後に、本体が待機の間にまた構えさせることがあるため
	protected void WatchLowering()
	{
		// 段階が下がるまでは、この Mod は下ろさない。構える動作の途中を、下りたと数えないためでもある
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility || IsWary(utility))
			return;

		for (int i = m_aToLower.Count() - 1; i >= 0; i--)
		{
			SCR_ChimeraAIAgent soldier = m_aToLower[i];
			ChimeraCharacter body;
			if (soldier)
				body = ChimeraCharacter.Cast(soldier.GetControlledEntity());

			if (!body || body.GetCharacterController().IsWeaponRaised())
				continue;

			// この Mod が見直す前に、本体の待機の動作が下ろした兵士は、もう一度構えさせる
			if (!m_aLoweredByMod.Contains(soldier) && soldier.m_SKM_bRaisedWeapon)
				body.GetCharacterController().SetWeaponRaised(true);
			else
				m_aToLower.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsMoving(notnull SCR_AIGroupUtilityComponent utility)
	{
		AIActionBase activity = utility.GetCurrentAction();
		return activity && activity.IsInherited(SCR_AIMoveActivity) && activity.GetActionState() == EAIActionState.RUNNING;
	}

	//------------------------------------------------------------------------------------------------
	protected void JudgeSettled()
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility)
		{
			Fail("squad gone");
			return;
		}

		int raisedByMod = CountSoldiers(true);
		// 印は、武器が下りているのを、次の見直し (2秒おき) で見るまで残る。本体が先に下ろして、構え直させた兵士では、
		// さらに遅れるので、決まった時刻で判定すると、まれに、消える前に当たる (2026-12-24)
		if (raisedByMod > 0 && m_iLowerExtraMs < LOWER_EXTRA_MS)
		{
			m_iLowerExtraMs += LOWER_WATCH_MS;
			m_Queue.CallLater(JudgeSettled, LOWER_WATCH_MS);
			return;
		}

		bool enabled = SKM_Settings.Get().m_bMovement;
		string formation = FormationName();
		bool moving = IsMoving(utility);
		int avoiding = CountSoldiers(false);
		string squadFormation = "-";
		AIFormationComponent formationComponent = AIFormationComponent.Cast(m_Group.FindComponent(AIFormationComponent));
		if (formationComponent && formationComponent.GetFormation())
			squadFormation = formationComponent.GetFormation().GetName();

		SKMT_Log.Line(string.Format("ROADSETTLED,wasWary=%1,onArrival=%2,formation=%3,squadFormation=%4,wary=%5,moving=%6", m_bWasWary, m_sFormationOnArrival, formation, squadFormation, IsWary(utility), moving) + string.Format(",raisedOnArrival=%1,raisedByMod=%2,avoiding=%3,raisedAtCalm=%4,neverLowered=%5,enabled=%6,loweredByMod=%7,extraMs=%8", m_iRaisedByModOnArrival, raisedByMod, avoiding, m_iRaisedAtCalm, m_aToLower.Count(), enabled, m_aLoweredByMod.Count(), m_iLowerExtraMs));
		if (!m_bWasWary || IsWary(utility))
			Fail("unexpected stage");
		else if (moving)
			Fail("still moving");
		else if (enabled != (m_sFormationOnArrival == AVOID_FORMATION))
			Fail("wrong formation on arrival");
		else if (formation != VANILLA_FORMATION || squadFormation != VANILLA_FORMATION)
			Fail("the formation was not restored");
		else if (enabled != (m_iRaisedByModOnArrival > 0))
			Fail("wrong weapon marks on arrival");
		else if (enabled != (m_iRaisedAtCalm > 0))
			Fail("no weapon to lower when calming down");
		else if (raisedByMod > 0 || !m_aToLower.IsEmpty())
			Fail("a weapon raised by the mod was not lowered");
		// 本体が全員の武器を下ろした回は、この Mod が壊れていても、上の判定を通る
		else if (enabled && m_aLoweredByMod.IsEmpty())
			Fail("the mod never lowered a weapon");
		else if (avoiding > 0)
			Fail("a soldier still avoids roads");
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	//! この Mod が武器を構えさせている印 (raised が真) か、道路を避けさせている印 (偽) のある兵士の数
	protected int CountSoldiers(bool raised)
	{
		int count = 0;
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(agent);
			if (soldier && ((raised && soldier.m_SKM_bRaisedWeapon) || (!raised && soldier.m_SKM_bAvoidsRoads)))
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsWary(notnull SCR_AIGroupUtilityComponent utility)
	{
		return utility.SKM_GetState().GetStage() >= SKM_EAlertStage.WARY;
	}

	//------------------------------------------------------------------------------------------------
	protected bool ChangesMidway()
	{
		return m_sName == "ROAD_RISE" || m_sName == "ROAD_FALL";
	}

	//------------------------------------------------------------------------------------------------
	protected void Count(vector leaderPos)
	{
		bool before = ChangesMidway() && m_iWatchedS < CHANGE_AT_S;
		int countFromS = 0;
		if (before)
			countFromS = CHANGE_SETTLE_S;
		else if (ChangesMidway())
			countFromS = CHANGE_AT_S + CHANGE_SETTLE_S;

		if (m_iWatchedS < countFromS)
			return;

		float farthest = 0;
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			ChimeraCharacter soldier = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (!soldier)
				continue;

			SKMT_RoadTally tally = TallyOf(agent, before);
			tally.m_iSamples++;
			if (RoadEdgeM(soldier.GetOrigin()) <= RoadsideM())
				tally.m_iOnRoad++;

			CharacterControllerComponent controller = soldier.GetCharacterController();
			if (controller && controller.IsWeaponRaised())
				tally.m_iRaised++;

			farthest = Math.Max(farthest, vector.DistanceXZ(leaderPos, soldier.GetOrigin()));
		}

		m_fSpreadSumM += farthest;
		m_iSpreadSamples++;
	}

	//------------------------------------------------------------------------------------------------
	// まっすぐな道路の先へ行く分隊は、道路を避けても、すぐ脇を歩く。脇まで数えると、道路の上を歩く分隊と、見分けられない
	protected float RoadsideM()
	{
		if (m_sName == "ROAD_STRAIGHT")
			return 0;

		return ROADSIDE_M;
	}

	//------------------------------------------------------------------------------------------------
	protected SKMT_RoadTally TallyOf(notnull AIAgent agent, bool before)
	{
		map<AIAgent, ref SKMT_RoadTally> tallies = m_mTallies;
		if (before)
			tallies = m_mBeforeTallies;

		SKMT_RoadTally tally = tallies.Get(agent);
		if (!tally)
		{
			tally = new SKMT_RoadTally();
			tallies.Set(agent, tally);
		}

		return tally;
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士ごとの割合を、小さい順に並べて返す。分隊の平均だけでは、1人だけ効いていないのを、見落とす
	protected void GetShares(bool before, out notnull array<float> roads, out notnull array<float> raised)
	{
		map<AIAgent, ref SKMT_RoadTally> tallies = m_mTallies;
		if (before)
			tallies = m_mBeforeTallies;

		foreach (AIAgent agent, SKMT_RoadTally tally : tallies)
		{
			roads.Insert(Share(tally.m_iOnRoad, tally.m_iSamples));
			raised.Insert(Share(tally.m_iRaised, tally.m_iSamples));
		}

		roads.Sort();
		raised.Sort();
	}

	//------------------------------------------------------------------------------------------------
	protected float Average(notnull array<float> shares)
	{
		if (shares.IsEmpty())
			return -1;

		float sum = 0;
		foreach (float share : shares)
			sum += share;

		return sum / shares.Count();
	}

	//------------------------------------------------------------------------------------------------
	protected void Judge(bool arrived, notnull SCR_AIGroupUtilityComponent utility)
	{
		array<float> roads = {};
		array<float> raised = {};
		array<float> roadsBefore = {};
		array<float> raisedBefore = {};
		GetShares(false, roads, raised);
		GetShares(true, roadsBefore, raisedBefore);
		string formation = FormationName();
		float spreadM = 0;
		if (m_iSpreadSamples > 0)
			spreadM = m_fSpreadSumM / m_iSpreadSamples;

		string line = string.Format("ROAD,case=%1,road=%2,raised=%3,roadBefore=%4,raisedBefore=%5,seconds=%6,arrived=%7,wpKept=%8", m_sName, Average(roads), Average(raised), Average(roadsBefore), Average(raisedBefore), m_iWatchedS, arrived, m_bWaypointKept);
		line += string.Format(",spread=%1,avoids=%2,avoidedBeforeCalm=%3,formation=%4", spreadM, utility.SKM_GetMovement().AvoidsRoads(), m_bAvoidedBeforeCalm, formation);
		line += string.Format(",roads=%1,raiseds=%2,roadsBefore=%3,raisedsBefore=%4,enabled=%5,leaderRoad=%6", Joined(roads), Joined(raised), Joined(roadsBefore), Joined(raisedBefore), SKM_Settings.Get().m_bMovement, LeaderRoadShare());
		SKMT_Log.Line(line);

		if (!arrived)
		{
			Fail("did not arrive");
			return;
		}

		if (!m_bWaypointKept)
		{
			Fail("a waypoint was removed or reordered before arrival");
			return;
		}

		if (roads.Count() < SQUAD_SOLDIERS || (ChangesMidway() && roadsBefore.Count() < SQUAD_SOLDIERS))
		{
			Fail("not every soldier was measured");
			return;
		}

		// 設定で切った回は、段階が上がっても、本体の道筋のままになる
		bool enabled = SKM_Settings.Get().m_bMovement;
		bool endsWary = m_sName == "ROAD_WARY" || m_sName == "ROAD_STRAIGHT" || m_sName == "ROAD_RISE";
		bool expectAvoid = enabled && endsWary;

		// 段階が狙いどおりでないと、道筋が合っていても、何も確かめたことにならない
		if (IsWary(utility) != endsWary)
		{
			Fail("unexpected stage at the end");
			return;
		}

		bool calmsDown = m_sName == "ROAD_CALMED" || m_sName == "ROAD_FALL";
		if (calmsDown && !m_bWasWary)
		{
			Fail("never wary before calming down");
			return;
		}

		int expectAvoiding = 0;
		if (expectAvoid)
			expectAvoiding = SQUAD_SOLDIERS;

		if (utility.SKM_GetMovement().AvoidsRoads() != expectAvoid || CountSoldiers(false) != expectAvoiding)
		{
			Fail("unexpected route choice at the end");
			return;
		}

		if (enabled && m_sName == "ROAD_CALMED" && !m_bAvoidedBeforeCalm)
			Fail("never avoided roads before calming down");
		else if (m_sName == "ROAD_STRAIGHT")
			JudgeStraight(expectAvoid);
		else if (expectAvoid)
			JudgeAvoid(roads, raised, roadsBefore, formation);
		else
			JudgeCalm(roads, roadsBefore, raisedBefore, formation);
	}

	//------------------------------------------------------------------------------------------------
	// どの判定も、いちばん期待から外れた兵士1人で見る
	protected void JudgeAvoid(notnull array<float> roads, notnull array<float> raised, notnull array<float> roadsBefore, string formation)
	{
		if (roads[roads.Count() - 1] > AVOID_ROAD_MAX)
			Fail("a soldier stayed on the road");
		else if (raised[0] < AVOID_RAISED_MIN)
			Fail("a soldier kept the weapon lowered");
		else if (formation != AVOID_FORMATION)
			Fail("wrong formation");
		// 途中で上がるケースは、上がる前に道路を歩いていないと、道筋が変わったと言えない
		else if (m_sName == "ROAD_RISE" && !WalkedRoad(roadsBefore))
			Fail("a soldier left the road before the stage rose");
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	// 分隊長だけを見る。道筋を選ぶのは分隊長で、ほかの兵士は、分隊長に対する隊形の位置を歩く。まっすぐな道路では、
	// 分隊長が脇に出ると、後ろの兵士が道路の上に来るので、全員の割合は、避けても避けなくても 0.30 だった (2026-12-23)
	protected void JudgeStraight(bool expectAvoid)
	{
		float share = LeaderRoadShare();
		if (share < 0)
			Fail("the leader was not measured");
		else if (expectAvoid && share > AVOID_ROAD_MAX)
			Fail("the leader stayed on the road");
		else if (!expectAvoid && share < CALM_ROAD_MIN)
			Fail("the leader left the road");
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected float LeaderRoadShare()
	{
		SKMT_RoadTally tally = m_mTallies.Get(m_Group.GetLeaderAgent());
		if (!tally)
			return -1;

		return Share(tally.m_iOnRoad, tally.m_iSamples);
	}

	//------------------------------------------------------------------------------------------------
	protected void JudgeCalm(notnull array<float> roads, notnull array<float> roadsBefore, notnull array<float> raisedBefore, string formation)
	{
		// 途中で平時に戻った分隊は、道路から離れた所にいる。残りの道のりの初めは、道路に戻る途中なので、全員の割合は見ない
		bool fellFromWary = m_sName == "ROAD_FALL" && SKM_Settings.Get().m_bMovement;
		if (!fellFromWary && !WalkedRoad(roads))
			Fail("a soldier left the road");
		else if (fellFromWary && roadsBefore[roadsBefore.Count() - 1] > AVOID_ROAD_MAX)
			Fail("a soldier stayed on the road before the stage fell");
		else if (fellFromWary && roads[roads.Count() - FALL_ROAD_SOLDIERS] < CALM_ROAD_MIN)
			Fail("the squad did not return to the road");
		else if (fellFromWary && raisedBefore[0] < AVOID_RAISED_MIN)
			Fail("a soldier kept the weapon lowered before the stage fell");
		else if (!fellFromWary && m_aRaisedByGame.Count() >= SQUAD_SOLDIERS)
			Fail("every soldier had the weapon raised before leaving");
		else if (MostRaised(!fellFromWary) > CALM_RAISED_MAX)
			Fail("a soldier kept the weapon raised");
		else if (formation != VANILLA_FORMATION)
			Fail("the formation was not restored");
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected bool WalkedRoad(notnull array<float> roads)
	{
		return roads.IsIndexValid(CALM_OUTER_SOLDIERS) && roads[CALM_OUTER_SOLDIERS] >= CALM_ROAD_MIN;
	}

	//------------------------------------------------------------------------------------------------
	//! 武器を構えていた割合の、いちばん大きい兵士の値。
	//! 移動の途中で平時に戻った分隊では、本体が構えさせていた兵士も、この Mod が引き継いで下ろすので、外さない
	protected float MostRaised(bool skipRaisedByGame)
	{
		float most = 0;
		foreach (AIAgent agent, SKMT_RoadTally tally : m_mTallies)
		{
			if (!skipRaisedByGame || !m_aRaisedByGame.Contains(agent))
				most = Math.Max(most, Share(tally.m_iRaised, tally.m_iSamples));
		}

		return most;
	}

	//------------------------------------------------------------------------------------------------
	protected string Joined(notnull array<float> shares)
	{
		string joined;
		foreach (float share : shares)
			joined += share.ToString(4, 2) + " ";

		return joined;
	}

	//------------------------------------------------------------------------------------------------
	protected float Share(int part, int whole)
	{
		if (whole == 0)
			return -1;

		return part / (float)whole;
	}

	//------------------------------------------------------------------------------------------------
	//! 道路の端までの距離。道路の上では負の値。道路が見つからなければ、とても大きい値
	protected float RoadEdgeM(vector pos)
	{
		BaseRoad road;
		float distance = float.MAX;
		m_Roads.GetClosestRoad(pos, road, distance, true);
		if (!road)
			return float.MAX;

		return distance - road.GetWidth() / 2;
	}

	//------------------------------------------------------------------------------------------------
	//! 出発点と同じ道路の上で、まっすぐ結ぶと、半分以上が道路から外れる点のうち、道路に沿う遠回りが、最も小さい点を、目的地に選ぶ。
	//! まっすぐな道路の先を選ぶと、分隊長は道路の脇に出るが、分隊全体の割合は、避けても避けなくても変わらない (JudgeStraight)。
	//! 遠回りの大きい点を選ぶと、本体の動きでも、道路を外れて近道をする (2026-12-22)
	protected bool PickDestination()
	{
		BaseRoad road;
		float distance;
		m_Roads.GetClosestRoad(m_vFrom, road, distance, true);
		if (!road)
			return false;

		array<vector> points = {};
		road.GetPoints(points);
		int start = 0;
		for (int i = 1; i < points.Count(); i++)
		{
			if (vector.DistanceXZ(points[i], m_vFrom) < vector.DistanceXZ(points[start], m_vFrom))
				start = i;
		}

		if (m_sName == "ROAD_STRAIGHT")
			return PickStraight(points);

		float detour = DETOUR_MAX;
		TryDirection(points, start, 1, detour);
		TryDirection(points, start, -1, detour);
		SKMT_Log.Line(string.Format("ROADROUTE,from=%1,to=%2,detour=%3,straightOffRoad=%4", m_vFrom, m_vTo, detour, OffRoadShare(m_vTo)));
		return detour < DETOUR_MAX;
	}

	//------------------------------------------------------------------------------------------------
	//! まっすぐ結んでも、ほとんどが道路の上を通る点のうち、最も遠い点を選ぶ
	protected bool PickStraight(notnull array<vector> points)
	{
		float farthestM = STRAIGHT_MIN_M;
		foreach (vector point : points)
		{
			float straightM = vector.DistanceXZ(m_vFrom, point);
			if (straightM < farthestM || straightM > ROUTE_MAX_M || OnRoadShare(point) < ON_ROAD_SHARE_MIN)
				continue;

			farthestM = straightM;
			m_vTo = point;
			m_vTo[1] = GetGame().GetWorld().GetSurfaceY(m_vTo[0], m_vTo[2]);
		}

		SKMT_Log.Line(string.Format("ROADROUTE,from=%1,to=%2,straight=%3,onRoad=%4", m_vFrom, m_vTo, farthestM, OnRoadShare(m_vTo)));
		return m_vTo != vector.Zero;
	}

	//------------------------------------------------------------------------------------------------
	protected float OnRoadShare(vector to)
	{
		int on = 0;
		int count = 0;
		for (float t = 0.05; t < 1; t += 0.05)
		{
			vector pos = vector.Lerp(m_vFrom, to, t);
			pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
			if (RoadEdgeM(pos) <= 0)
				on++;

			count++;
		}

		return Share(on, count);
	}

	//------------------------------------------------------------------------------------------------
	protected void TryDirection(notnull array<vector> points, int start, int step, inout float bestDetour)
	{
		float alongM = 0;
		for (int i = start + step; i >= 0 && i < points.Count(); i += step)
		{
			alongM += vector.DistanceXZ(points[i], points[i - step]);
			float straightM = vector.DistanceXZ(m_vFrom, points[i]);
			if (straightM < ROUTE_MIN_M || straightM > ROUTE_MAX_M || alongM >= straightM * bestDetour || OffRoadShare(points[i]) < OFF_ROAD_SHARE_MIN)
				continue;

			bestDetour = alongM / straightM;
			m_vTo = points[i];
			m_vTo[1] = GetGame().GetWorld().GetSurfaceY(m_vTo[0], m_vTo[2]);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected float OffRoadShare(vector to)
	{
		int off = 0;
		int count = 0;
		for (float t = 0.1; t < 0.95; t += 0.05)
		{
			vector pos = vector.Lerp(m_vFrom, to, t);
			if (!IsOnLand(pos))
				return 0;

			pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
			if (RoadEdgeM(pos) > OFF_ROAD_M)
				off++;

			count++;
		}

		return Share(off, count);
	}
}
