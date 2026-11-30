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
	static const ResourceName WP_MOVE = "{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et";

	static const float MOVE_DISTANCE_M = 60;
	static const float MOVE_MIN_M = 15;
	static const int MOVE_WAIT_MS = 25000;

	protected static ref SKMT_Runner s_Instance;

	protected ref array<string> m_aCases = {};
	protected int m_iIndex = -1;
	protected ref array<IEntity> m_aSpawned = {};
	protected SCR_AIGroup m_Group;
	protected vector m_vMoveStart;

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
			suite = "SETTINGS+STATE+MOVE";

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
		else if (name == "MOVE")
			CaseMove();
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
		string source = "cli";
		bool found;
		string p;
		if (System.GetCLIParam("skmtSite", p) && !p.IsEmpty())
		{
			array<string> parts = {};
			p.Split(",", parts, true);
			if (parts.Count() == 2)
			{
				pos = Vector(parts[0].ToFloat(), 0, parts[1].ToFloat());
				// 数字でない値は、ToFloat が 0 を返すので、原点 (海の中) になる。数字かどうかを調べる代わりに、
				// 陸の上かどうかで見る。海の上の座標を渡した場合も、同じ扱いで弾ける
				found = IsOnLand(pos);
			}

			if (!found)
				SKMT_Log.Line("SITE,ignored -skmtSite (expected x,z on land): " + p);
		}

		if (!found)
		{
			vector cam[4];
			GetGame().GetWorld().GetCurrentCamera(cam);
			pos = cam[3];
			source = "camera";
			// 専用サーバーでは、カメラの位置の水平の成分が、原点 (0, 0) になる。高さには値が入るので、
			// 長さでは見分けられない。原点は海の中 (地面が海面より下) なので、陸の上かどうかで見分ける
			// (2026-11-30。長さで見分けていたときは、分隊を海の底に出していた)
			found = IsOnLand(pos);
		}

		if (!found)
		{
			// NOTE: 座標の決め打ちは、ワールドが更新されると使えなくなるので、ふだんは避ける。
			// ここは、カメラも指定もないとき (専用サーバー) の最後の手段。Arland の飛行場の近くの道路の上で、
			// 分隊が歩けることを 2026-11-29 に確かめた。別のワールドで流すときは、-skmtSite で渡す
			pos = Vector(2751, 0, 1304);
			source = "fallback";
		}

		pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
		SKMT_Log.Line(string.Format("SITE,source=%1,pos=%2", source, pos));
		return pos;
	}

	//------------------------------------------------------------------------------------------------
	//! 地面が、海面より上にあるか
	protected bool IsOnLand(vector pos)
	{
		return GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]) > 1;
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity SpawnAt(ResourceName res, vector pos)
	{
		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(params.Transform);
		params.Transform[3] = pos;
		IEntity ent = GetGame().SpawnEntityPrefab(Resource.Load(res), GetGame().GetWorld(), params);
		if (ent)
			m_aSpawned.Insert(ent);

		return ent;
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
		m_Group = SCR_AIGroup.Cast(SpawnAt(GROUP_US, GetSite()));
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

	//------------------------------------------------------------------------------------------------
	// 分隊が、実際に歩くか。プレイヤーもカメラもない専用サーバーでは、AI が休止して動かない恐れがある
	protected void CaseMove()
	{
		m_Group = SCR_AIGroup.Cast(SpawnAt(GROUP_US, GetSite()));
		if (!m_Group)
		{
			Fail("no group");
			return;
		}

		GetGame().GetCallqueue().CallLater(StartMove, 6000);
	}

	//------------------------------------------------------------------------------------------------
	protected void StartMove()
	{
		IEntity leader;
		if (m_Group)
			leader = m_Group.GetLeaderEntity();

		if (!leader)
		{
			Fail("no leader");
			return;
		}

		// 休止していないかを見るために、手を加える前の LOD を出しておく
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		string lods;
		foreach (AIAgent agent : agents)
		{
			lods += agent.GetLOD().ToString() + " ";
			agent.PreventMaxLOD();
			agent.SetPermanentLOD(0);
		}

		m_vMoveStart = leader.GetOrigin();
		// 陸の上にある方向を選ぶ (海に向かわせると、着けない)
		array<vector> dirs = {Vector(1, 0, 0), Vector(-1, 0, 0), Vector(0, 0, 1), Vector(0, 0, -1)};
		vector target;
		bool found;
		foreach (vector dir : dirs)
		{
			target = m_vMoveStart + dir * MOVE_DISTANCE_M;
			target[1] = GetGame().GetWorld().GetSurfaceY(target[0], target[2]);
			if (target[1] > 1)
			{
				found = true;
				break;
			}
		}

		AIWaypoint wp;
		if (found)
			wp = AIWaypoint.Cast(SpawnAt(WP_MOVE, target));

		if (!wp)
		{
			Fail("no waypoint");
			return;
		}

		wp.SetCompletionRadius(5);
		m_Group.AddWaypoint(wp);
		SKMT_Log.Line(string.Format("MOVESTART,agents=%1,lodBefore=%2,from=%3,to=%4", agents.Count(), lods, m_vMoveStart, target));
		GetGame().GetCallqueue().CallLater(CheckMove, MOVE_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckMove()
	{
		IEntity leader;
		if (m_Group)
			leader = m_Group.GetLeaderEntity();

		if (!leader)
		{
			Fail("leader gone");
			return;
		}

		float moved = vector.DistanceXZ(m_vMoveStart, leader.GetOrigin());
		SKMT_Log.Line(string.Format("MOVE,moved=%1,seconds=%2", moved, MOVE_WAIT_MS / 1000));
		if (moved < MOVE_MIN_M)
			Fail("the squad did not move");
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
