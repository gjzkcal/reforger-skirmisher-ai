//! AI どうしを、決めた場所で戦わせて、Game Master のカメラで眺める。戦闘が終わると、片付けて、次の場面に移る。
//! Mod の本体 (addon/) に依存しない。Mod を入れない起動でも、同じ場面を見て比べられるようにするため
class SKMD_Battle
{
	protected static const ResourceName GROUP_US = "{84E5BBAB25EA23E5}Prefabs/Groups/BLUFOR/Group_US_FireTeam.et";
	protected static const ResourceName GROUP_USSR = "{30ED11AA4F0D41E5}Prefabs/Groups/OPFOR/Group_USSR_FireGroup.et";
	protected static const ResourceName GUN_TRUCK = "{0B4DEA8078B78A9B}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469_PKM.et";
	protected static const ResourceName WP_MOVE = "{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et";
	protected static const ResourceName WP_DEFEND = "{93291E72AC23930F}Prefabs/AI/Waypoints/AIWaypoint_Defend.et";
	protected static const ResourceName WP_GETIN = "{B049D4C74FBC0C4D}Prefabs/AI/Waypoints/AIWaypoint_GetInNearest.et";
	protected static const string MOD_ID = "6B2E8D41A7C35F90";

	protected static const int SCENES = 3;
	// 本体は、兵士を少しずつ出す。4人の分隊で、6秒あれば出そろう (2026-11-30)
	protected static const int SPAWN_WAIT_S = 8;
	// 3人が乗り終わるまで。自動テストの乗車の待ち時間と同じ
	protected static const int BOARD_WAIT_S = 45;
	protected static const int ROUND_LIMIT_S = 600;
	protected static const int RESULT_SHOW_S = 20;
	// 敵を見失って、両方が止まったままになるのを避けるため、行き先のなくなった分隊に、相手の近くへの移動を出し直す
	protected static const int ORDER_CHECK_S = 15;
	protected static const int CAMERA_LIMIT_S = 60;
	// 320 m 離れた両軍が、どちらも画面に入る距離。120 m と 80 m では、出会い頭の場面で、手前の分隊が画面の外だった (1920x1200、2026-12-28)
	protected static const float CAMERA_SIDE_M = 150;
	protected static const float CAMERA_HEIGHT_M = 100;
	protected static const float SQUAD_SPACING_M = 35;
	protected static const float CREW_MOVE_M = 50;
	// 歩兵を前に置き、車両が、最初に撃たれる相手にならないようにする
	protected static const float GUARD_AHEAD_M = 80;
	protected static const int CREW_ORDER_DELAY_S = 2;

	protected static ref SKMD_Battle s_Instance;

	protected ref array<SCR_AIGroup> m_aAttackers = {};
	protected ref array<SCR_AIGroup> m_aDefenders = {};
	protected ref array<IEntity> m_aSpawned = {};
	// 倒れた兵士は、分隊から外れる。片付けるときに、分隊からはたどれない
	protected ref array<IEntity> m_aBodies = {};
	protected ref SKMD_Site m_Site;
	protected IEntity m_Truck;
	protected SCR_AIGroup m_Crew;
	protected SCR_AIGroup m_Guards;
	protected SKMD_EScene m_eScene;
	protected int m_iRound;
	protected int m_iOnlyScene = -1;
	protected int m_iWaitedS;
	protected int m_iFightS;
	protected int m_iFirstLossS;
	protected bool m_bModLoaded;
	protected int m_iContactS;

	//------------------------------------------------------------------------------------------------
	static void Start()
	{
		s_Instance = new SKMD_Battle();
		s_Instance.Begin();
	}

	//------------------------------------------------------------------------------------------------
	//! ゲームが終わった後に、残った予約が、次のワールドで分隊を出さないようにする
	static void Stop()
	{
		if (!s_Instance)
			return;

		ScriptCallQueue queue = GetGame().GetCallqueue();
		queue.Remove(s_Instance.WaitCamera);
		queue.Remove(s_Instance.NextRound);
		queue.Remove(s_Instance.BoardTruck);
		queue.Remove(s_Instance.BreakTruck);
		queue.Remove(s_Instance.StartFight);
		queue.Remove(s_Instance.Watch);
		s_Instance = null;
	}

	//------------------------------------------------------------------------------------------------
	protected static void Line(string text)
	{
		Print("SKMD," + text, LogLevel.NORMAL);
	}

	//------------------------------------------------------------------------------------------------
	protected void Begin()
	{
		array<string> addons = {};
		GameProject.GetLoadedAddons(addons);
		m_bModLoaded = addons.Contains(MOD_ID);

		string p;
		if (System.GetCLIParam("skmdScene", p) && p.ToInt() >= 1 && p.ToInt() <= SCENES)
			m_iOnlyScene = p.ToInt() - 1;

		Line(string.Format("BEGIN,mod=%1,only=%2", m_bModLoaded, m_iOnlyScene));
		WaitCamera();
	}

	//------------------------------------------------------------------------------------------------
	//! Game Master の画面が開くまで待つ。専用サーバーには、カメラがない
	protected void WaitCamera()
	{
		if (!System.IsConsoleApp() && !SCR_CameraEditorComponent.GetCameraInstance() && m_iWaitedS < CAMERA_LIMIT_S)
		{
			m_iWaitedS++;
			GetGame().GetCallqueue().CallLater(WaitCamera, 1000);
			return;
		}

		NextRound();
	}

	//------------------------------------------------------------------------------------------------
	protected void NextRound()
	{
		Cleanup();
		int lap = m_iRound / SCENES;
		m_eScene = m_iRound % SCENES;
		if (m_iOnlyScene >= 0)
		{
			m_eScene = m_iOnlyScene;
			lap = m_iRound;
		}

		array<ref SKMD_Site> sites = {};
		SKMD_Sites.Get(m_eScene, sites);
		m_Site = sites[lap % sites.Count()];
		m_iRound++;
		m_iFightS = 0;
		m_iFirstLossS = -1;
		m_iContactS = -1;
		Line(string.Format("ROUND,%1,scene=%2,center=%3", m_iRound, typename.EnumToString(SKMD_EScene, m_eScene), m_Site.m_vCenter));
		PlaceCamera();

		if (m_eScene == SKMD_EScene.GUN_TRUCK)
		{
			// 銃の向けられる範囲は、車両の前の側だけ。範囲の外に敵がいると、本体は、銃手を銃座から降ろす
			m_Truck = SpawnAt(GUN_TRUCK, m_Site.At(0.5), -m_Site.m_vForward);
			m_Crew = SpawnSquad(m_aDefenders, GROUP_USSR, m_Site.At(0.5, 6));
			ShowHint("準備中です。<br/>ソ連軍が車両に乗ります。", SPAWN_WAIT_S + BOARD_WAIT_S);
			GetGame().GetCallqueue().CallLater(BoardTruck, SPAWN_WAIT_S * 1000);
			return;
		}

		SpawnSquad(m_aAttackers, GROUP_US, m_Site.At(-0.5, -SQUAD_SPACING_M * 0.5));
		SpawnSquad(m_aAttackers, GROUP_US, m_Site.At(-0.5, SQUAD_SPACING_M * 0.5));
		SpawnSquad(m_aDefenders, GROUP_USSR, m_Site.At(0.5));
		if (m_eScene == SKMD_EScene.MEET)
			SpawnSquad(m_aDefenders, GROUP_USSR, m_Site.At(0.5, SQUAD_SPACING_M));

		GetGame().GetCallqueue().CallLater(StartFight, SPAWN_WAIT_S * 1000);
	}

	//------------------------------------------------------------------------------------------------
	protected void BoardTruck()
	{
		KeepAwake();
		Order(m_Crew, WP_GETIN, m_Site.At(0.5));
		GetGame().GetCallqueue().CallLater(BreakTruck, BOARD_WAIT_S * 1000);
	}

	//------------------------------------------------------------------------------------------------
	//! 車両を動けなくして、残りの分隊を出す
	protected void BreakTruck()
	{
		SCR_DamageManagerComponent damage;
		if (m_Truck)
			damage = SCR_DamageManagerComponent.GetDamageManager(m_Truck);

		if (damage)
		{
			array<HitZone> hitZones = {};
			damage.GetAllHitZones(hitZones);
			foreach (HitZone hitZone : hitZones)
			{
				if (SCR_EngineHitZone.Cast(hitZone))
					hitZone.SetHealthScaled(0);
			}
		}

		m_Guards = SpawnSquad(m_aDefenders, GROUP_USSR, m_Site.At(0.5 - GUARD_AHEAD_M / m_Site.m_fLengthM));
		SpawnSquad(m_aAttackers, GROUP_US, m_Site.At(-0.5, -SQUAD_SPACING_M * 0.5));
		SpawnSquad(m_aAttackers, GROUP_US, m_Site.At(-0.5, SQUAD_SPACING_M * 0.5));
		GetGame().GetCallqueue().CallLater(StartFight, SPAWN_WAIT_S * 1000);
	}

	//------------------------------------------------------------------------------------------------
	protected void StartFight()
	{
		KeepAwake();
		foreach (SCR_AIGroup attacker : m_aAttackers)
		{
			Order(attacker, WP_MOVE, m_Site.At(0.5));
		}

		foreach (SCR_AIGroup defender : m_aDefenders)
		{
			if (m_eScene == SKMD_EScene.MEET)
				Order(defender, WP_MOVE, m_Site.At(-0.5));
			else if (m_eScene == SKMD_EScene.ATTACK)
				Order(defender, WP_DEFEND, m_Site.At(0.5));
			else if (defender && defender == m_Guards)
				Order(defender, WP_DEFEND, defender.GetOrigin());
		}

		if (m_eScene == SKMD_EScene.ATTACK)
			ShowHint("米軍2分隊が、ソ連軍1分隊の守る<br/>建物へ向かいます。<br/>道路を避け、隠れる場所をたどって<br/>進むかを見ます。", 25);
		else if (m_eScene == SKMD_EScene.MEET)
			ShowHint("2分隊ずつが、向かい合って進みます。<br/>見つかる前は静かか、物陰に入ってから<br/>撃つかを見ます。", 25);
		else
			ShowHint("ソ連軍の車両は、動けません。<br/>前の歩兵が撃ち合いを始めると、<br/>車両の分隊に移動を命じます。<br/>銃手が残って撃つかを見ます。", 25);

		GetGame().GetCallqueue().CallLater(Watch, 1000, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void Watch()
	{
		m_iFightS++;
		int attackers = CountFit(m_aAttackers);
		int defenders = CountFit(m_aDefenders);
		int all = (m_aAttackers.Count() + m_aDefenders.Count()) * 4;
		if (m_iFirstLossS < 0 && attackers + defenders < all)
			m_iFirstLossS = m_iFightS;

		if (m_iFightS % ORDER_CHECK_S == 0)
		{
			Line(string.Format("STATE,t=%1,attackers=%2,defenders=%3,nearest=%4,gunner=%5", m_iFightS, attackers, defenders, NearestM(), HasGunner()));
			KeepMoving();
		}

		// 動けない車両から乗組員が降りるのは、分隊が移動を組み立てるとき。命令がないと、全員が乗ったまま撃ち合う
		if (m_Crew && m_iContactS < 0 && HeardDanger(m_Crew))
			m_iContactS = m_iFightS;

		if (m_iContactS >= 0 && m_iFightS == m_iContactS + CREW_ORDER_DELAY_S)
		{
			Line(string.Format("CREW_ORDERED,t=%1,nearest=%2,crewKnows=%3,gunner=%4", m_iFightS, NearestM(), KnowsEnemy(m_Crew), HasGunner()));
			Order(m_Crew, WP_MOVE, m_Site.At(0.5, CREW_MOVE_M));
		}

		if (attackers > 0 && defenders > 0 && m_iFightS < ROUND_LIMIT_S)
			return;

		GetGame().GetCallqueue().Remove(Watch);
		Line(string.Format("RESULT,scene=%1,mod=%2,t=%3,firstLoss=%4,attackers=%5,defenders=%6", typename.EnumToString(SKMD_EScene, m_eScene), m_bModLoaded, m_iFightS, m_iFirstLossS, attackers, defenders));
		string text = "時間切れです。";
		if (attackers == 0 && defenders == 0)
			text = "相打ちです。";
		else if (defenders == 0)
			text = "米軍の勝ちです。";
		else if (attackers == 0)
			text = "ソ連軍の勝ちです。";

		text = string.Format("%1 (%2秒)<br/>残り: 米軍%3人、ソ連軍%4人", text, m_iFightS, attackers, defenders);

		string p;
		if (System.GetCLIParam("skmdRounds", p) && m_iRound >= p.ToInt())
		{
			ShowHint(text, RESULT_SHOW_S);
			Line("END");
			return;
		}

		ShowHint(string.Format("%1<br/>%2秒後に、次の場面に移ります。", text, RESULT_SHOW_S), RESULT_SHOW_S);
		GetGame().GetCallqueue().CallLater(NextRound, RESULT_SHOW_S * 1000);
	}

	//------------------------------------------------------------------------------------------------
	protected bool KnowsEnemy(SCR_AIGroup group)
	{
		if (!group)
			return false;

		SCR_AIGroupUtilityComponent utility = SCR_AIGroupUtilityComponent.Cast(group.FindComponent(SCR_AIGroupUtilityComponent));
		return utility && utility.m_Perception && !utility.m_Perception.m_aTargets.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	//! 銃声などで、危険を感じている兵士がいるか
	protected bool HeardDanger(notnull SCR_AIGroup group)
	{
		array<AIAgent> agents = {};
		group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(agent);
			if (soldier && soldier.m_UtilityComponent && soldier.m_UtilityComponent.m_ThreatSystem.GetState() != EAIThreatState.SAFE)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 車両の銃座に、意識のある兵士がいるか
	protected bool HasGunner()
	{
		if (!m_Crew)
			return false;

		array<IEntity> soldiers = {};
		GetFit({m_Crew}, soldiers);
		foreach (IEntity soldier : soldiers)
		{
			ChimeraCharacter character = ChimeraCharacter.Cast(soldier);
			if (character && character.IsInVehicle() && TurretCompartmentSlot.Cast(character.GetCompartmentAccessComponent().GetCompartment()))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 命令を終えた攻める側の分隊を、いちばん近い相手の所へ向かわせる。出会い頭の場面では、両方が攻める側
	protected void KeepMoving()
	{
		array<SCR_AIGroup> movers = {};
		movers.InsertAll(m_aAttackers);
		if (m_eScene == SKMD_EScene.MEET)
			movers.InsertAll(m_aDefenders);

		foreach (SCR_AIGroup group : movers)
		{
			if (!group || group.GetCurrentWaypoint())
				continue;

			array<SCR_AIGroup> targets = m_aDefenders;
			if (m_aDefenders.Contains(group))
				targets = m_aAttackers;

			// 分隊のエンティティの位置は、移動の命令がない間、兵士に付いて行かない
			IEntity enemy = NearestSoldier(group.GetCenterOfMass(), targets);
			if (enemy)
				Order(group, WP_MOVE, enemy.GetOrigin());
		}
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity NearestSoldier(vector from, notnull array<SCR_AIGroup> groups)
	{
		IEntity nearest;
		float nearestM = float.MAX;
		array<IEntity> soldiers = {};
		GetFit(groups, soldiers);
		foreach (IEntity soldier : soldiers)
		{
			float distance = vector.Distance(from, soldier.GetOrigin());
			if (distance < nearestM)
			{
				nearestM = distance;
				nearest = soldier;
			}
		}

		return nearest;
	}

	//------------------------------------------------------------------------------------------------
	//! どちらかに、戦える兵士がいなければ、-1
	protected int NearestM()
	{
		float nearestM = float.MAX;
		array<IEntity> soldiers = {};
		GetFit(m_aAttackers, soldiers);
		foreach (IEntity soldier : soldiers)
		{
			IEntity enemy = NearestSoldier(soldier.GetOrigin(), m_aDefenders);
			if (enemy)
				nearestM = Math.Min(nearestM, vector.Distance(soldier.GetOrigin(), enemy.GetOrigin()));
		}

		if (nearestM == float.MAX)
			return -1;

		return nearestM;
	}

	//------------------------------------------------------------------------------------------------
	//! 生きていて、意識のある兵士
	protected void GetFit(notnull array<SCR_AIGroup> groups, notnull array<IEntity> soldiers)
	{
		foreach (SCR_AIGroup group : groups)
		{
			if (!group)
				continue;

			array<AIAgent> agents = {};
			group.GetAgents(agents);
			foreach (AIAgent agent : agents)
			{
				IEntity body = agent.GetControlledEntity();
				if (!body)
					continue;

				if (!m_aBodies.Contains(body))
					m_aBodies.Insert(body);

				if (SCR_AIDamageHandling.IsAlive(body) && SCR_AIDamageHandling.IsConscious(body))
					soldiers.Insert(body);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected int CountFit(notnull array<SCR_AIGroup> groups)
	{
		array<IEntity> soldiers = {};
		GetFit(groups, soldiers);
		return soldiers.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! カメラを離しても、兵士を休ませない
	protected void KeepAwake()
	{
		array<SCR_AIGroup> groups = {};
		groups.InsertAll(m_aAttackers);
		groups.InsertAll(m_aDefenders);
		foreach (SCR_AIGroup group : groups)
		{
			if (!group)
				continue;

			array<AIAgent> agents = {};
			group.GetAgents(agents);
			foreach (AIAgent agent : agents)
			{
				agent.PreventMaxLOD();
				agent.SetPermanentLOD(0);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 前の命令を外して、新しい命令を渡す。機関銃付きの車両は3席で、4人目が乗れないので、乗車の命令は終わらない。
	//! 残したまま足すと、新しい命令が始まらない
	protected void Order(SCR_AIGroup group, ResourceName waypoint, vector pos)
	{
		AIWaypoint wp = AIWaypoint.Cast(SpawnAt(waypoint, pos));
		if (!group || !wp)
			return;

		array<AIWaypoint> pending = {};
		group.GetWaypoints(pending);
		foreach (AIWaypoint old : pending)
		{
			group.RemoveWaypoint(old);
		}

		group.AddWaypoint(wp);
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_AIGroup SpawnSquad(notnull array<SCR_AIGroup> side, ResourceName res, vector pos)
	{
		SCR_AIGroup group = SCR_AIGroup.Cast(SpawnAt(res, pos));
		if (group)
			side.Insert(group);

		return group;
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity SpawnAt(ResourceName res, vector pos, vector forward = vector.Forward)
	{
		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.DirectionAndUpMatrix(forward, vector.Up, params.Transform);
		params.Transform[3] = pos;
		IEntity ent = GetGame().SpawnEntityPrefab(Resource.Load(res), GetGame().GetWorld(), params);
		if (ent)
			m_aSpawned.Insert(ent);

		return ent;
	}

	//------------------------------------------------------------------------------------------------
	protected void Cleanup()
	{
		// 分隊に残っている兵士も、控えに入れてから消す
		CountFit(m_aAttackers);
		CountFit(m_aDefenders);
		foreach (IEntity body : m_aBodies)
		{
			if (body)
				SCR_EntityHelper.DeleteEntityAndChildren(body);
		}

		foreach (IEntity ent : m_aSpawned)
		{
			if (ent)
				SCR_EntityHelper.DeleteEntityAndChildren(ent);
		}

		m_aBodies.Clear();
		m_aSpawned.Clear();
		m_aAttackers.Clear();
		m_aDefenders.Clear();
		m_Truck = null;
		m_Crew = null;
		m_Guards = null;
	}

	//------------------------------------------------------------------------------------------------
	//! 戦う場所の真横の上から、中心を見下ろす。その後は、いつもの操作で動かせる
	protected void PlaceCamera()
	{
		SCR_ManualCamera camera = SCR_CameraEditorComponent.GetCameraInstance();
		if (!camera)
			return;

		vector pos = m_Site.At(0, CAMERA_SIDE_M);
		pos[1] = Math.Max(pos[1], m_Site.m_vCenter[1]) + CAMERA_HEIGHT_M;
		vector transform[4];
		Math3D.DirectionAndUpMatrix((m_Site.m_vCenter - pos).Normalized(), vector.Up, transform);
		transform[3] = pos;
		camera.SetWorldTransform(transform);
		camera.SetDirty(true);
	}

	//------------------------------------------------------------------------------------------------
	//! 日本語の文は、途中で折り返されず、右端で切れる。1行が 20 文字ほどになるよう、<br/> で改行した文を渡す
	protected void ShowHint(string text, float seconds)
	{
		string title = "Mod なし";
		if (m_bModLoaded)
			title = "Skirmisher AI あり";

		SCR_HintManagerComponent.ShowCustomHint(text, title, seconds);
	}
}
