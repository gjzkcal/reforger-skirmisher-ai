//! ケースの基になるクラス。ケースは、自分の状態と、予約 (m_Queue) を持ち、Begin で始め、Finish か Fail で終える。
//! 物を出す、場所を決める、敵を歩かせる、などの、ケースの種類をまたいで使う道具も、ここに置く
class SKMT_Case
{
	static const ResourceName GROUP_US = "{84E5BBAB25EA23E5}Prefabs/Groups/BLUFOR/Group_US_FireTeam.et";
	static const ResourceName GROUP_USSR = "{30ED11AA4F0D41E5}Prefabs/Groups/OPFOR/Group_USSR_FireGroup.et";
	static const ResourceName WP_MOVE = "{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et";

	// 本体が「危険」と見る距離 (200 m。SCR_AIVehicleCombatActivity) の内側から、敵を車両へ歩かせる。
	// 立ち止まった敵を 80 m と 120 m に置いたときは、60秒たっても、互いに認識しないことが多かった (2026-11-30)
	static const float CONTACT_DISTANCE_M = 150;
	// 敵の兵士が出そろうのを待ってから、歩かせる
	static const int ENEMY_MOVE_AT_S = 10;
	static const int CONTACT_STEP_S = 5;
	static const float MOVE_DISTANCE_M = 60;
	static const float MOVE_MIN_M = 15;

	// 警戒以上の段階で、この Mod が指定する隊形
	static const string AVOID_FORMATION = "StaggeredColumn";

	protected string m_sName;
	// ケースの予約は、ゲームのキューではなく、ここに積む。ケースが終わったら進めず、ケースと一緒に捨てる。
	// ゲームのキューに積むと、途中で失敗したケースの予約が、次のケースの最中に動く
	protected ref ScriptCallQueue m_Queue = new ScriptCallQueue();
	protected bool m_bEnded;

	protected ref array<IEntity> m_aSpawned = {};
	protected SCR_AIGroup m_Group;
	protected SCR_AIGroup m_EnemyGroup;
	// 敵の分隊を出したか。出した後に全員が倒れると m_EnemyGroup は null になるので、出したかどうかは、別に持つ
	protected bool m_bEnemySpawned;
	protected SCR_AIGroup m_ThirdGroup;
	protected int m_iWatchedS;
	protected ref array<int> m_aSavedHoldMs = {};
	protected int m_iSavedLinesPerFrame;
	// 届いてはいけないきっかけの記録 (RememberReceived)。段階のケースと、声と露呈のケースが使う
	protected ref array<SKM_EAlertReason> m_aStageReceived = {};

	//------------------------------------------------------------------------------------------------
	void Begin(string name)
	{
		m_sName = name;
		Run();
	}

	//------------------------------------------------------------------------------------------------
	//! ケースの中身。ケースのクラスで書き換える
	protected void Run()
	{
		Fail("no case body");
	}

	//------------------------------------------------------------------------------------------------
	void TickQueue(float timeslice)
	{
		if (!m_bEnded)
			m_Queue.Tick(timeslice);
	}

	//------------------------------------------------------------------------------------------------
	//! 終わった後に、ほかの経路からもう一度呼ばれても、2度目は何もしない。2度目を通すと、次のケースを飛ばす
	protected void Finish()
	{
		if (m_bEnded)
			return;

		m_bEnded = true;
		SKMT_Log.Line("FINISH," + m_sName);
		SKMT_Runner.OnCaseEnded();
	}

	//------------------------------------------------------------------------------------------------
	//! ケースを失敗として終える。tools/test.sh が FAIL の行を見て、全体を失敗にする
	protected void Fail(string reason)
	{
		SKMT_Log.Line(string.Format("FAIL,%1,%2", m_sName, reason));
		// 終わった後に届いた失敗も、行は出す。黙って捨てると、tools/test.sh が合格にする。Finish は、2度目を通さない
		Finish();
	}

	//------------------------------------------------------------------------------------------------
	bool IsEnded()
	{
		return m_bEnded;
	}

	//------------------------------------------------------------------------------------------------
	//! フックが、この兵士をプレイヤーと答えるかを尋ねる。専用サーバーには、プレイヤーがいないため
	bool ActsAsPlayer(notnull IEntity entity)
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! フックが、この分隊を、プレイヤーの分隊と答えるかを尋ねる
	bool ActsAsPlayerSquad(notnull SCR_AIGroup group)
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! フックが、この Mod が兵士の武器の構えを変えたときに呼ぶ。本体が変えたときは、呼ばれない
	void OnWeaponSetByMod(notnull SCR_ChimeraAIAgent soldier, bool raised)
	{
	}

	//------------------------------------------------------------------------------------------------
	//! 下りている武器を見て、この Mod が、構えさせた印を消した
	void OnMarkClearedByMod(notnull SCR_ChimeraAIAgent soldier)
	{
	}

	//------------------------------------------------------------------------------------------------
	//! フックが、この Mod が移動を組み立て直させたときに呼ぶ
	void OnMoveRestartedByMod(notnull SCR_AIGroup group)
	{
	}

	//------------------------------------------------------------------------------------------------
	//! フックが、区切った移動で、断られた場所の割り当てを、呼び直す前に呼ぶ
	void OnTakingAgain(notnull SCR_AIGroup group)
	{
	}

	//------------------------------------------------------------------------------------------------
	//! フックが、この Mod が、兵士を、個別の移動の途中で止まったと見たときに呼ぶ
	void OnSoldierBlocked(notnull SCR_ChimeraAIAgent soldier)
	{
	}

	//------------------------------------------------------------------------------------------------
	//! フックが、この Mod が、止まった兵士に、回り道を渡したときに呼ぶ
	void OnSoldierDetoured(notnull SCR_ChimeraAIAgent soldier)
	{
	}

	//------------------------------------------------------------------------------------------------
	//! フックが、兵士の制圧射撃の木が始まるたびに呼ぶ
	//! \param executed その時点の、実行中の行動
	//! \param ready 実行中の行動が、制圧射撃に替わっているか。替わっていなければ、フックが、木を始め直させる
	void OnSuppressTreeStarted(notnull AIAgent soldier, SCR_AIActionBase executed, bool ready)
	{
		// フックが、本体の動きに手を加えた回を、記録から分かるようにする
		if (!ready)
			SKMT_Log.Line(string.Format("SUPPRESSAVOIDED,%1,executed=%2", m_sName, executed));
	}

	//------------------------------------------------------------------------------------------------
	//! 次のケースに移る前に、ランナーが呼ぶ。ケースのクラスで書き換えるときは、super を呼ぶ
	void Cleanup()
	{
		DeleteSoldiers(m_Group);
		DeleteSoldiers(m_EnemyGroup);
		DeleteSoldiers(m_ThirdGroup);
		RestoreHoldTimes();
		ResumeSearch();
		foreach (IEntity e : m_aSpawned)
		{
			if (e)
				SCR_EntityHelper.DeleteEntityAndChildren(e);
		}

		m_aSpawned.Clear();
		m_Group = null;
		m_EnemyGroup = null;
		m_ThirdGroup = null;
	}

	//------------------------------------------------------------------------------------------------
	protected void DeleteSoldiers(SCR_AIGroup group)
	{
		if (!group)
			return;

		array<AIAgent> agents = {};
		group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			IEntity ent = agent.GetControlledEntity();
			if (ent)
				SCR_EntityHelper.DeleteEntityAndChildren(ent);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士を、車両の運転席に、すぐに座らせる
	protected bool SeatDriver(notnull IEntity vehicle, IEntity soldier)
	{
		ChimeraCharacter body = ChimeraCharacter.Cast(soldier);
		BaseCompartmentManagerComponent seats = BaseCompartmentManagerComponent.Cast(vehicle.FindComponent(BaseCompartmentManagerComponent));
		if (!body || !seats)
			return false;

		array<BaseCompartmentSlot> slots = {};
		seats.GetCompartments(slots);
		foreach (BaseCompartmentSlot slot : slots)
		{
			if (PilotCompartmentSlot.Cast(slot))
				return body.GetCompartmentAccessComponent().GetInVehicle(vehicle, slot, true, -1, ECloseDoorAfterActions.INVALID, false);
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void KeepAwake(SCR_AIGroup group)
	{
		if (!group)
			return;

		array<AIAgent> agents = {};
		group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			agent.PreventMaxLOD();
			agent.SetPermanentLOD(0);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! start から distance だけ離れた、陸の上の点を探す (海に向かわせると、着けない)
	//! \param opposite 最初に見る向きを、北東ではなく、南西にする
	protected bool FindLandPoint(vector start, float distance, out vector point, bool opposite = false)
	{
		// 東西南北に、ぴったりは置かない。本体の制圧射撃の処理 (SCR_AISuppressionVolumeBox.GetOutsideEdgePos) が、
		// 相手への向きの z が 0 のときに、ゼロ除算の例外を出す。診断版のサーバーは、そこで止まったままになる
		// (1.9.0.37、2026-11-30。敵を真東の 40 m に置いて踏んだ)
		array<vector> dirs = {Vector(0.8, 0, 0.6), Vector(-0.8, 0, -0.6), Vector(-0.6, 0, 0.8), Vector(0.6, 0, -0.8)};
		if (opposite)
			dirs.SwapItems(0, 1);

		foreach (vector dir : dirs)
		{
			point = start + dir * distance;
			point[1] = GetGame().GetWorld().GetSurfaceY(point[0], point[2]);
			if (point[1] > 1)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! ケースで物を出す場所。起動パラメータ -skmtSite=x,z があればそこ、なければカメラの位置
	// 専用サーバーは画面を描かないので、カメラの位置に頼れない。位置が取れなければ、陸の上の決まった場所を使う
	// (専用サーバーでは、カメラの位置の水平の成分が原点になる。原点は海の中)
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
	protected vector OnGround(vector pos)
	{
		pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
		return pos;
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
	protected SCR_AIGroupUtilityComponent GetUtility(SCR_AIGroup group)
	{
		if (!group)
			return null;

		return SCR_AIGroupUtilityComponent.Cast(group.FindComponent(SCR_AIGroupUtilityComponent));
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊の移動が、いま使っている隊形の名前
	protected string FormationName()
	{
		AIGroupMovementComponent movement = AIGroupMovementComponent.Cast(m_Group.FindComponent(AIGroupMovementComponent));
		if (!movement || !movement.GetFormationDefinition(0))
			return "-";

		return movement.GetFormationDefinition(0).GetName();
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_ChimeraAIAgent LastSoldier(notnull SCR_AIGroup group)
	{
		array<AIAgent> agents = {};
		group.GetAgents(agents);
		if (agents.IsEmpty())
			return null;

		return SCR_ChimeraAIAgent.Cast(agents[agents.Count() - 1]);
	}

	//------------------------------------------------------------------------------------------------
	//! 敵の分隊がいれば、target へ歩かせる
	//! 歩かせられなかった回も、ケースは続ける。敵は出した位置に残って撃ち合うので、見られることはあるが、近づく場面は見ていないことを、記録に残す
	protected void SendEnemyTo(vector target)
	{
		if (!m_EnemyGroup)
		{
			SKMT_Log.Line(string.Format("ENEMYNOTSENT,t=%1,reason=no enemy group", m_iWatchedS));
			return;
		}

		AIWaypoint wp = AIWaypoint.Cast(SpawnAt(WP_MOVE, target));
		if (!wp)
		{
			SKMT_Log.Line(string.Format("ENEMYNOTSENT,t=%1,reason=no waypoint", m_iWatchedS));
			return;
		}

		m_EnemyGroup.AddWaypoint(wp);
	}

	//------------------------------------------------------------------------------------------------
	//! 離れた所に敵の分隊を出す。見張りの処理が、少し後に、こちらへ歩かせる。失敗したら、ケースを失敗で終えて false を返す
	protected bool SpawnApproachingEnemy(vector origin, bool holdFire)
	{
		vector enemyPos;
		if (FindLandPoint(origin, CONTACT_DISTANCE_M, enemyPos))
			m_EnemyGroup = SCR_AIGroup.Cast(SpawnAt(GROUP_US, enemyPos));

		SCR_AIGroupUtilityComponent enemyUtility = GetUtility(m_EnemyGroup);
		if (!enemyUtility)
		{
			Fail("no enemy group");
			return false;
		}

		m_bEnemySpawned = true;
		if (holdFire)
			enemyUtility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 車両のケースと、敵のいる銃手のケースで、敵を出す距離。-skmtContact で変えられる
	protected static float ContactDistanceM()
	{
		string p;
		if (System.GetCLIParam("skmtContact", p) && p.ToFloat() > 0)
			return p.ToFloat();

		return CONTACT_DISTANCE_M;
	}

	//------------------------------------------------------------------------------------------------
	//! 敵の分隊の、生きている兵士のうち、from にいちばん近い者までの距離。いなければ、とても大きい値
	float NearestEnemySoldierM(vector from)
	{
		float nearest = float.MAX;
		if (!m_EnemyGroup)
			return nearest;

		array<AIAgent> agents = {};
		m_EnemyGroup.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			IEntity soldier = agent.GetControlledEntity();
			if (!soldier || !SCR_AIDamageHandling.IsAlive(soldier))
				continue;

			float distance = vector.Distance(from, soldier.GetOrigin());
			if (distance < nearest)
				nearest = distance;
		}

		return nearest;
	}

	//------------------------------------------------------------------------------------------------
	//! 隠れる場所の検索を、呼んだその場で終わらせる。結果の使い回しや割り当てだけを見るケースで使う。
	//! 数フレームに分けて進む検索は、HIDE_SPLIT と、分隊を動かすケースで見る
	protected void SearchAtOnce()
	{
		LimitSearch(int.MAX);
	}

	//------------------------------------------------------------------------------------------------
	//! 隠れる場所の検索を、進ませない。多くの分隊が同時に探し、順番を長く待つのと、同じ形にする
	void PauseSearch()
	{
		LimitSearch(0);
	}

	//------------------------------------------------------------------------------------------------
	//! 隠れる場所の検索で、1フレームに引く線の上限を変える。元に戻すのは ResumeSearch
	protected void LimitSearch(int lines)
	{
		// 続けて変えたときに、変えた後の値を、元の値として控えない
		if (m_iSavedLinesPerFrame == 0)
			m_iSavedLinesPerFrame = SKM_HidingSpotSearch.s_iLinesPerFrame;

		SKM_HidingSpotSearch.s_iLinesPerFrame = lines;
	}

	//------------------------------------------------------------------------------------------------
	protected void ResumeSearch()
	{
		if (m_iSavedLinesPerFrame > 0)
			SKM_HidingSpotSearch.s_iLinesPerFrame = m_iSavedLinesPerFrame;

		m_iSavedLinesPerFrame = 0;
	}

	//------------------------------------------------------------------------------------------------
	protected void SaveHoldTimes()
	{
		m_aSavedHoldMs = {SKM_AlertTuning.s_iEngagedHoldMs, SKM_AlertTuning.s_iContactNearHoldMs, SKM_AlertTuning.s_iWaryHoldMs};
	}

	//------------------------------------------------------------------------------------------------
	protected void RestoreHoldTimes()
	{
		if (m_aSavedHoldMs.Count() != 3)
			return;

		SKM_AlertTuning.s_iEngagedHoldMs = m_aSavedHoldMs[0];
		SKM_AlertTuning.s_iContactNearHoldMs = m_aSavedHoldMs[1];
		SKM_AlertTuning.s_iWaryHoldMs = m_aSavedHoldMs[2];
		m_aSavedHoldMs.Clear();
	}

	//------------------------------------------------------------------------------------------------
	// 届いてはいけないきっかけは、移り変わりの記録では見ない。今の段階以下のきっかけは、段階を変えないので、記録に残らない。
	// 分隊が全滅すると、状態ごと消えるので、見るたびに、こちらに写しておく
	protected void RememberReceived(notnull SKM_SquadState state)
	{
		array<SKM_EAlertReason> reasons = {SKM_EAlertReason.GUNSHOT_FAR, SKM_EAlertReason.GUNSHOT_NEAR, SKM_EAlertReason.ENEMY_FOUND, SKM_EAlertReason.SHOT_AT, SKM_EAlertReason.FIRING, SKM_EAlertReason.SHOUT_HEARD, SKM_EAlertReason.HEADING_TO_FIGHT, SKM_EAlertReason.NEAR_FIGHT};
		foreach (SKM_EAlertReason reason : reasons)
		{
			if (state.HasReceived(reason) && !m_aStageReceived.Contains(reason))
				m_aStageReceived.Insert(reason);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool Received(SKM_EAlertReason reason)
	{
		return m_aStageReceived.Contains(reason);
	}

	//------------------------------------------------------------------------------------------------
	protected bool HistoryHas(notnull array<string> history, string part)
	{
		foreach (string entry : history)
		{
			if (entry.Contains(part))
				return true;
		}

		return false;
	}
}
