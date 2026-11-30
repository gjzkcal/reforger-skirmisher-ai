// Skirmisher AI の自動テスト (ローカル専用。公開しない)。
// 起動パラメータ -skmtSuite があるときだけ動く。結果は "SKMT," で始まる行でログに出し、tools/test.sh が読む。
class SKMT_Log
{
	//------------------------------------------------------------------------------------------------
	static void Line(string text)
	{
		Print("SKMT," + text, LogLevel.NORMAL);
	}
}

class SKMT_Runner
{
	static const ResourceName GROUP_US = "{84E5BBAB25EA23E5}Prefabs/Groups/BLUFOR/Group_US_FireTeam.et";

	protected static ref SKMT_Runner s_Instance;

	protected ref array<string> m_aCases = {};
	protected int m_iIndex = -1;
	protected ref array<IEntity> m_aSpawned = {};
	protected SCR_AIGroup m_Group;

	//------------------------------------------------------------------------------------------------
	static void Start()
	{
		s_Instance = new SKMT_Runner();
		s_Instance.Begin();
	}

	//------------------------------------------------------------------------------------------------
	static void CloseGame()
	{
		GetGame().RequestClose();
	}

	//------------------------------------------------------------------------------------------------
	protected void Begin()
	{
		// AI の処理はサーバーでだけ動かす方針。クライアントで分隊を出すと、サーバーと食い違う
		if (!Replication.IsServer())
		{
			SKMT_Log.Line("SKIP,not server");
			return;
		}

		string suite;
		System.GetCLIParam("skmtSuite", suite);
		if (suite.IsEmpty() || suite == "ALL")
			suite = "SETTINGS+STATE";

		suite.Split("+", m_aCases, true);
		SKMT_Log.Line(string.Format("BEGIN,cases=%1,server=%2", m_aCases.Count(), Replication.IsServer()));
		Next();
	}

	//------------------------------------------------------------------------------------------------
	protected void Next()
	{
		Cleanup();
		m_iIndex++;
		if (m_iIndex >= m_aCases.Count())
		{
			SKMT_Log.Line("END");
			if (System.IsCLIParam("skmtAutoExit"))
				GetGame().GetCallqueue().CallLater(CloseGame, 3000);

			return;
		}

		string name = m_aCases[m_iIndex];
		SKMT_Log.Line("CASE," + name);
		if (name == "SETTINGS")
			CaseSettings();
		else if (name == "STATE")
			CaseState();
		else
			Fail("unknown case");
	}

	//------------------------------------------------------------------------------------------------
	protected void Finish()
	{
		SKMT_Log.Line("FINISH," + m_aCases[m_iIndex]);
		GetGame().GetCallqueue().CallLater(Next, 1000);
	}

	//------------------------------------------------------------------------------------------------
	//! ケースを失敗として終える。tools/test.sh が FAIL の行を見て、全体を失敗にする
	protected void Fail(string reason)
	{
		SKMT_Log.Line(string.Format("FAIL,%1,%2", m_aCases[m_iIndex], reason));
		Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected void Cleanup()
	{
		if (m_Group)
		{
			array<AIAgent> agents = {};
			m_Group.GetAgents(agents);
			foreach (AIAgent agent : agents)
			{
				IEntity ent = agent.GetControlledEntity();
				if (ent)
					SCR_EntityHelper.DeleteEntityAndChildren(ent);
			}
		}

		foreach (IEntity e : m_aSpawned)
		{
			if (e)
				SCR_EntityHelper.DeleteEntityAndChildren(e);
		}

		m_aSpawned.Clear();
		m_Group = null;
	}

	//------------------------------------------------------------------------------------------------
	//! ケースで物を出す場所。起動パラメータ -skmtSite=x,z があればそこ、なければカメラの位置
	// 専用サーバーは画面を描かないので、カメラの位置に頼れない。位置が取れなければ、陸の上の決まった場所を使う
	// (専用サーバーでカメラの位置が何になるかは、確かめていない。原点になると見ている。原点は海の中)
	protected vector GetSite()
	{
		vector pos;
		string p;
		if (System.GetCLIParam("skmtSite", p) && !p.IsEmpty())
		{
			array<string> parts = {};
			p.Split(",", parts, true);
			if (parts.Count() >= 2)
				pos = Vector(parts[0].ToFloat(), 0, parts[1].ToFloat());
		}

		if (pos.Length() < 1)
		{
			vector cam[4];
			GetGame().GetWorld().GetCurrentCamera(cam);
			pos = cam[3];
		}

		// Arland の飛行場の近くの道路の上 (2026-11-29 に、分隊が歩けることを確かめた場所)
		if (pos.Length() < 1)
			pos = Vector(2751, 0, 1304);

		pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
		return pos;
	}

	//------------------------------------------------------------------------------------------------
	// 設定の読み込み。値をそのまま出し、期待との比較は tools/test.sh がする
	protected void CaseSettings()
	{
		SKM_Settings s = SKM_Settings.Get();
		SKMT_Log.Line("SETTINGS," + s.ToLogString());
		Finish();
	}

	//------------------------------------------------------------------------------------------------
	// 分隊ごとの状態の入れ物。分隊を1つ出し、状態が取れて、最初は平時で露呈していないことを見る
	protected void CaseState()
	{
		vector pos = GetSite();

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(params.Transform);
		params.Transform[3] = pos;
		IEntity ent = GetGame().SpawnEntityPrefab(Resource.Load(GROUP_US), GetGame().GetWorld(), params);
		if (ent)
			m_aSpawned.Insert(ent);

		m_Group = SCR_AIGroup.Cast(ent);
		if (!m_Group)
		{
			Fail("no group");
			return;
		}

		// 分隊の兵士が出そろうのを待つ
		GetGame().GetCallqueue().CallLater(CheckState, 6000);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckState()
	{
		if (!m_Group)
		{
			Fail("group gone");
			return;
		}

		SCR_AIGroupUtilityComponent utility = SCR_AIGroupUtilityComponent.Cast(m_Group.FindComponent(SCR_AIGroupUtilityComponent));
		if (!utility)
		{
			Fail("no utility component");
			return;
		}

		SKM_SquadState state = utility.SKM_GetState();
		if (!state)
		{
			Fail("no state");
			return;
		}

		bool same = state == utility.SKM_GetState();
		SKMT_Log.Line(string.Format("STATE,agents=%1,same=%2,stage=%3,exposed=%4", m_Group.GetAgentsCount(), same, state.GetStage(), state.IsExposed()));
		if (!same)
			Fail("state is recreated on every call");
		else if (state.GetStage() != SKM_EAlertStage.CALM || state.IsExposed())
			Fail("a new squad must start calm and unexposed");
		else
			Finish();
	}
}

modded class ArmaReforgerScripted
{
	//------------------------------------------------------------------------------------------------
	override bool OnGameStart()
	{
		bool result = super.OnGameStart();
		if (!System.IsCLIParam("skmtSuite"))
			return result;

		int delay = 20000;
		string p;
		if (System.GetCLIParam("skmtDelay", p) && !p.IsEmpty())
			delay = p.ToInt();

		GetCallqueue().CallLater(SKMT_Runner.Start, delay);
		return result;
	}
}
