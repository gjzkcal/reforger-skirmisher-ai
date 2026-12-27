//! 木が 0.1秒ごとに終わって、始まり直す行動。向かってくる車両を避ける、本体の行動の木を使う
class SKMT_ShortBehavior : SCR_AIMoveFromDangerBehavior
{
	// 制圧射撃より先に選ばれる値
	protected static const float WANTED = 200;

	protected bool m_bWanted = true;

	//------------------------------------------------------------------------------------------------
	void SKMT_ShortBehavior(SCR_AIUtilityComponent utility, SCR_AIActivityBase groupActivity, vector dangerPos, IEntity dangerEntity)
	{
		m_sBehaviorTree = "{2488649728730886}AI/BehaviorTrees/Chimera/Soldier/MoveFromDanger_Vehicle.bt";
		SetPriority(WANTED);
		m_bUseCombatMove = false;
	}

	//------------------------------------------------------------------------------------------------
	void Toggle()
	{
		m_bWanted = !m_bWanted;
	}

	//------------------------------------------------------------------------------------------------
	bool IsWanted()
	{
		return m_bWanted;
	}

	//------------------------------------------------------------------------------------------------
	override float CustomEvaluate()
	{
		if (m_bWanted)
			return WANTED;

		return 0;
	}
}

//! 本体の不具合の避け方 (Hooks/SCR_AIGetSuppressBehaviorParameters.c) が、働いているか。
//! 短い行動と制圧射撃を、何度も切り替えさせて、不具合の起きる重なりを作る。避け方を外すと、診断版のサーバーが、例外で止まる。
//! 避けた後に、短い行動へ替わるのを待たずに、制圧射撃を始め直すかも見る
class SKMT_SuppressReturnCase : SKMT_Case
{
	protected static const int COLLECT_MS = 6000;
	protected static const int WATCH_MS = 60000;
	protected static const int STEP_MS = 100;
	protected static const int WANTED_AVOIDED = 5;
	// 避けてから始め直すまでは、長くて 0.2秒だった (2026-12-27)
	protected static const int RESTART_LIMIT_MS = 500;
	// 撃つ場所までの向き。真東などには置かない (FindLandPoint)
	protected static const vector AIM_OFFSET = "64 1 48";
	protected static const float AIM_DISTANCE_M = 80;

	protected ref array<SCR_ChimeraAIAgent> m_aSoldiers = {};
	protected ref array<ref SKMT_ShortBehavior> m_aShort = {};
	// 制圧射撃の行動は、撃つ場所の記録を、弱い参照で持つ。ここで持たないと、すぐ終わる
	protected ref array<ref SCR_AITargetClusterState> m_aClusters = {};
	protected ref array<int> m_aTurnAtMs = {};
	// 避けてから、まだ制圧射撃を始め直していない兵士の、避けた時刻。なければ -1
	protected ref array<int> m_aAvoidedAtMs = {};
	protected int m_iElapsedMs;
	protected int m_iAvoided;
	protected int m_iStarted;
	protected int m_iLongestRestartMs;
	protected bool m_bSettingsSaved;
	protected bool m_bSavedVehicle;
	protected bool m_bSavedVoice;
	protected bool m_bSavedMovement;
	protected bool m_bSavedEngagement;

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		// 本体の不具合なので、Mod の動きを混ぜずに見る
		SKM_Settings settings = SKM_Settings.Get();
		m_bSavedVehicle = settings.m_bVehicle;
		m_bSavedVoice = settings.m_bVoice;
		m_bSavedMovement = settings.m_bMovement;
		m_bSavedEngagement = settings.m_bEngagement;
		m_bSettingsSaved = true;
		settings.m_bVehicle = false;
		settings.m_bVoice = false;
		settings.m_bMovement = false;
		settings.m_bEngagement = false;

		m_Group = SCR_AIGroup.Cast(SpawnAt(GROUP_US, GetSite()));
		if (!m_Group)
		{
			Fail("no group");
			return;
		}

		m_Queue.CallLater(Start, COLLECT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void Start()
	{
		KeepAwake(m_Group);
		array<AIAgent> agents = {};
		if (m_Group)
			m_Group.GetAgents(agents);

		foreach (AIAgent agent : agents)
		{
			SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(agent);
			if (!soldier || !soldier.GetControlledEntity())
				continue;

			SCR_AITargetClusterState cluster = new SCR_AITargetClusterState(null);
			vector center = soldier.GetControlledEntity().GetOrigin() + AIM_OFFSET;
			cluster.m_vBBMin = center - "2 1 2";
			cluster.m_vBBMax = center + "2 1 2";
			cluster.m_fDistMin = AIM_DISTANCE_M;
			cluster.m_iCountIdentified = 1;
			cluster.m_iCountAlive = 1;
			m_aClusters.Insert(cluster);
			soldier.m_UtilityComponent.m_CombatComponent.SetGroupSuppressClusterState(cluster);

			SKMT_ShortBehavior short = new SKMT_ShortBehavior(soldier.m_UtilityComponent, null, vector.Zero, null);
			soldier.m_UtilityComponent.AddAction(short);
			m_aSoldiers.Insert(soldier);
			m_aShort.Insert(short);
			m_aTurnAtMs.Insert(NextTurn());
			m_aAvoidedAtMs.Insert(-1);
		}

		if (m_aSoldiers.IsEmpty())
		{
			Fail("no soldiers");
			return;
		}

		m_Queue.CallLater(Watch, STEP_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	protected int NextTurn()
	{
		// 重なりは、切り替えの時機しだいなので、間隔をそろえない
		return m_iElapsedMs + Math.RandomInt(1200, 2000);
	}

	//------------------------------------------------------------------------------------------------
	override void OnSuppressTreeStarted(notnull AIAgent soldier, SCR_AIActionBase executed, bool ready)
	{
		int index = m_aSoldiers.Find(SCR_ChimeraAIAgent.Cast(soldier));
		if (index < 0)
			return;

		if (ready)
		{
			m_iStarted++;
			if (m_aAvoidedAtMs[index] >= 0)
				m_iLongestRestartMs = Math.Max(m_iLongestRestartMs, m_iElapsedMs - m_aAvoidedAtMs[index]);

			m_aAvoidedAtMs[index] = -1;
			return;
		}

		m_iAvoided++;
		if (m_aAvoidedAtMs[index] < 0)
			m_aAvoidedAtMs[index] = m_iElapsedMs;
	}

	//------------------------------------------------------------------------------------------------
	protected void Watch()
	{
		m_iElapsedMs += STEP_MS;
		bool waiting;
		foreach (int i, SCR_ChimeraAIAgent soldier : m_aSoldiers)
		{
			if (!soldier)
			{
				Fail("a soldier is gone");
				return;
			}

			bool avoided = m_aAvoidedAtMs[i] >= 0;
			if (avoided)
				waiting = true;

			if (m_iElapsedMs < m_aTurnAtMs[i])
				continue;

			// 始め直す前に、短い行動へ替えない。替えると、始め直しに失敗していても、次の番の始まりで、始めたように見える
			if (avoided && !m_aShort[i].IsWanted())
			{
				if (m_iElapsedMs - m_aAvoidedAtMs[i] <= RESTART_LIMIT_MS)
					continue;

				Report();
				Fail("a soldier did not start suppressing again after the avoided start");
				return;
			}

			// 短い行動の番の間に避けた分は、制圧射撃の番になってから数える
			if (avoided)
				m_aAvoidedAtMs[i] = m_iElapsedMs;

			m_aShort[i].Toggle();
			m_aTurnAtMs[i] = NextTurn();
		}

		if (waiting || (m_iAvoided < WANTED_AVOIDED && m_iElapsedMs < WATCH_MS))
			return;

		Report();
		if (m_iStarted == 0)
		{
			Fail("nobody started suppressing");
			return;
		}

		if (m_iAvoided == 0)
			SKMT_Log.Line("UNTESTED," + m_sName + ",the suppressing tree never started before the executed action was updated");

		Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected void Report()
	{
		SKMT_Log.Line(string.Format("SUPPRESSRETURN,avoided=%1,started=%2,longestRestartMs=%3,ms=%4", m_iAvoided, m_iStarted, m_iLongestRestartMs, m_iElapsedMs));
	}

	//------------------------------------------------------------------------------------------------
	override void Cleanup()
	{
		if (m_bSettingsSaved)
		{
			SKM_Settings settings = SKM_Settings.Get();
			settings.m_bVehicle = m_bSavedVehicle;
			settings.m_bVoice = m_bSavedVoice;
			settings.m_bMovement = m_bSavedMovement;
			settings.m_bEngagement = m_bSavedEngagement;
		}

		super.Cleanup();
	}
}
