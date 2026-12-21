//! 車両のケース (VEHICLE_*)。車両に乗った分隊が、敵と出会ったときと、車体が燃えたときに、降りるかを見る。
//! 銃手のケース (SKMT_GunnerCase) も、乗車から接敵までのこの流れを通る
class SKMT_VehicleCase : SKMT_Case
{
	static const ResourceName WP_GETOUT = "{C40316EE26846CAB}Prefabs/AI/Waypoints/AIWaypoint_GetOut.et";
	static const ResourceName WP_GETIN = "{B049D4C74FBC0C4D}Prefabs/AI/Waypoints/AIWaypoint_GetInNearest.et";
	static const ResourceName VEHICLE_UNARMED = "{259EE7B78C51B624}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469.et";
	static const ResourceName VEHICLE_ARMED = "{0B4DEA8078B78A9B}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469_PKM.et";

	// 乗車のウェイポイントは、乗った後に 30秒留まってから終わる (AIWaypoint_GetInNearest の m_holdingTime)
	static const int BOARD_WAIT_MS = 45000;
	static const int CONTACT_WATCH_S = 90;
	static const int FIRE_WATCH_S = 40;

	protected IEntity m_Vehicle;
	protected int m_iBoarded;
	protected int m_iMinInVehicle;
	protected bool m_bEnemyHoldsFire;
	protected bool m_bSawEnemy;
	protected bool m_bPilotLeft;
	protected bool m_bShotEarlier;
	protected bool m_bOrderGetOut;
	protected bool m_bImmobile;
	protected bool m_bDriverWounded;
	protected SCR_EBurningState m_eFireState;
	protected vector m_vVehicleStart;

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		if (m_sName == "VEHICLE_UNARMED")
			CaseVehicle(VEHICLE_UNARMED);
		else if (m_sName == "VEHICLE_ARMED")
			CaseVehicle(VEHICLE_ARMED);
		else if (m_sName == "VEHICLE_SMOKE")
			CaseVehicle(VEHICLE_UNARMED, false, SCR_EBurningState.SMOKING_LIGHT);
		else if (m_sName == "VEHICLE_HEAVYSMOKE")
			CaseVehicle(VEHICLE_UNARMED, false, SCR_EBurningState.SMOKING_HEAVY);
		else if (m_sName == "VEHICLE_IGNITING")
			CaseVehicle(VEHICLE_UNARMED, false, SCR_EBurningState.SMOKING_IGNITING);
		else if (m_sName == "VEHICLE_UNARMED_UNSHOT")
			CaseVehicle(VEHICLE_UNARMED, true);
		else if (m_sName == "VEHICLE_GETOUT")
		{
			m_bOrderGetOut = true;
			CaseVehicle(VEHICLE_UNARMED, false, SCR_EBurningState.SMOKING_LIGHT);
		}
		else if (m_sName == "VEHICLE_DRIVER_WOUNDED")
		{
			m_bDriverWounded = true;
			CaseVehicle(VEHICLE_UNARMED, true);
		}
		else if (m_sName == "VEHICLE_IMMOBILE_UNSHOT")
		{
			m_bImmobile = true;
			CaseVehicle(VEHICLE_UNARMED, true);
		}
		else if (m_sName == "VEHICLE_SHOT_EARLIER")
			CaseVehicle(VEHICLE_UNARMED, true, SCR_EBurningState.NONE, true);
		else if (m_sName == "VEHICLE_ARMED_UNSHOT")
			CaseVehicle(VEHICLE_ARMED, true);
		else
			Fail("unknown case");
	}

	//------------------------------------------------------------------------------------------------
	// 車両に乗った分隊が、敵と出会ったときに、何人が車内に残るか。
	// 値を出すだけで、残った人数では失敗にしない。本体のままの動きと、この Mod の動きを、同じケースで比べるため
	// enemyHoldsFire: 敵に、撃たせない。「敵に気づいたが、まだ撃たれていない」場面を作る。
	// 撃たせると、気づくのとほぼ同時に撃たれるので、気づいただけで降りたのか、撃たれて降りたのかを、見分けられない
	// shotEarlier: 敵を出す前に、運ばれている歩兵の1人に、弾のダメージを与える。分隊が戦闘の行動を選んでいない間の被弾が、
	// 次の戦闘に引き継がれるかを見る。運転手ではなく歩兵にするのは、乗組員でない兵士の被弾も数えることを見るため
	// fireState: NONE 以外なら、敵を出す代わりに、車体をその火の段階にして、分隊に移動を命じる。
	// 本体が「使えない車両」から降ろす判定は、分隊が移動を組み立てるときに働く (SCR_AILeaveStaticVehicles)
	protected void CaseVehicle(ResourceName vehicleRes, bool enemyHoldsFire = false, SCR_EBurningState fireState = SCR_EBurningState.NONE, bool shotEarlier = false)
	{
		m_bEnemyHoldsFire = enemyHoldsFire;
		m_bShotEarlier = shotEarlier;
		m_eFireState = fireState;
		vector site = GetSite();
		m_Vehicle = SpawnAt(vehicleRes, site);
		if (!m_Vehicle)
		{
			Fail("no vehicle");
			return;
		}

		m_Group = SCR_AIGroup.Cast(SpawnAt(GROUP_USSR, site + Vector(6, 0, 0)));
		if (!m_Group)
		{
			Fail("no group");
			return;
		}

		m_Queue.CallLater(StartBoarding, 6000);
	}

	//------------------------------------------------------------------------------------------------
	protected void StartBoarding()
	{
		if (!m_Group || !m_Vehicle)
		{
			Fail("group or vehicle gone");
			return;
		}

		KeepAwake(m_Group);
		AIWaypoint wp = AIWaypoint.Cast(SpawnAt(WP_GETIN, m_Vehicle.GetOrigin()));
		if (!wp)
		{
			Fail("no waypoint");
			return;
		}

		m_Group.AddWaypoint(wp);
		m_Queue.CallLater(StartContact, BOARD_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void StartContact()
	{
		if (!m_Group || !m_Vehicle)
		{
			Fail("group or vehicle gone");
			return;
		}

		m_iBoarded = CountInVehicle();
		m_iMinInVehicle = m_iBoarded;
		m_iWatchedS = 0;
		m_bSawEnemy = false;
		m_bPilotLeft = false;
		SKMT_Log.Line(string.Format("BOARDED,agents=%1,in=%2", m_Group.GetAgentsCount(), m_iBoarded));
		if (m_iBoarded == 0)
		{
			Fail("nobody boarded");
			return;
		}

		// 運転手がいないまま進めると、運転席が空いていることを「運転手が降りた」と読んで、判定を誤る
		if (!DescribeSeats().Contains("pilot"))
		{
			Fail("no driver boarded");
			return;
		}

		if (StartOwnFlow())
			return;

		if (m_eFireState != SCR_EBurningState.NONE)
		{
			StartFire();
			return;
		}

		if (m_bImmobile && !BreakEngine())
		{
			Fail("the vehicle can still move");
			return;
		}

		if (m_bDriverWounded && !WoundDriver())
		{
			Fail("no driver to wound");
			return;
		}

		if (m_bShotEarlier && !ShootPassenger())
		{
			Fail("no passenger to shoot");
			return;
		}

		float distance = ContactDistanceM();
		TimeAndWeatherManagerEntity weather = ChimeraWorld.CastFrom(GetGame().GetWorld()).GetTimeAndWeatherManager();
		float hour = -1;
		if (weather)
			hour = weather.GetTimeOfTheDay();

		SKMT_Log.Line(string.Format("CONTACT,distance=%1,hour=%2", distance, hour));
		vector enemyPos;
		if (FindLandPoint(m_Vehicle.GetOrigin(), distance, enemyPos))
			m_EnemyGroup = SCR_AIGroup.Cast(SpawnAt(GROUP_US, enemyPos));

		if (!m_EnemyGroup)
		{
			Fail("no enemy group");
			return;
		}

		// 出した直後に指定する。後から指定すると、近くに出したときに、指定の前に撃ち始める
		if (m_bEnemyHoldsFire)
		{
			// 指定できないまま続けると、撃たせない前提の判定が、撃たれた回を見ることになる
			SCR_AIGroupUtilityComponent enemyUtility = GetUtility(m_EnemyGroup);
			if (!enemyUtility)
			{
				Fail("no enemy utility to hold fire");
				return;
			}

			enemyUtility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);
		}

		m_Queue.CallLater(WatchContact, CONTACT_STEP_S * 1000);
	}

	//------------------------------------------------------------------------------------------------
	//! 乗った後の流れを、サブクラスが引き取る入口。引き取ったら真を返し、この後の車両のケースの流れには進まない。
	//! 銃手のケースが、接敵の代わりに、銃手の判定の流れへ進むために使う
	protected bool StartOwnFlow()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士が乗っている席の種類。車両に乗っていなければ、空の文字列
	protected string SeatOf(AIAgent agent)
	{
		if (!agent)
			return string.Empty;

		ChimeraCharacter character = ChimeraCharacter.Cast(agent.GetControlledEntity());
		if (!character || !character.IsInVehicle())
			return string.Empty;

		CompartmentAccessComponent access = character.GetCompartmentAccessComponent();
		if (!access)
			return "cargo";

		BaseCompartmentSlot slot = access.GetCompartment();
		if (PilotCompartmentSlot.Cast(slot))
			return "pilot";

		if (TurretCompartmentSlot.Cast(slot))
			return "turret";

		return "cargo";
	}

	//------------------------------------------------------------------------------------------------
	//! ログに出す席の名前。車外を "out" と書き、それを数える所 (銃座にいなかった記録の数) もあるので、書き方をここで1つにそろえる
	protected string SeatLabel(AIAgent agent)
	{
		string seat = SeatOf(agent);
		if (seat == string.Empty)
			return "out";

		return seat;
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_EBurningState GetHullFire()
	{
		SCR_DamageManagerComponent damageManager = SCR_DamageManagerComponent.GetDamageManager(m_Vehicle);
		if (!damageManager)
			return SCR_EBurningState.NONE;

		SCR_FlammableHitZone hull = SCR_FlammableHitZone.Cast(damageManager.GetDefaultHitZone());
		if (!hull)
			return SCR_EBurningState.NONE;

		return hull.GetFireState();
	}

	//------------------------------------------------------------------------------------------------
	//! 車体を、その火の段階にする。できなければ、ケースを失敗で終えて、偽を返す
	protected bool SetHullFire(SCR_EBurningState fireState)
	{
		SCR_FlammableHitZone hull;
		SCR_DamageManagerComponent damageManager = SCR_DamageManagerComponent.GetDamageManager(m_Vehicle);
		if (damageManager)
			hull = SCR_FlammableHitZone.Cast(damageManager.GetDefaultHitZone());

		if (!hull)
		{
			Fail("no flammable hull");
			return false;
		}

		hull.SetFireState(fireState);
		if (hull.GetFireState() != fireState)
		{
			Fail("the fire state was not applied");
			return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void StartFire()
	{
		if (!SetHullFire(m_eFireState))
			return;

		m_vVehicleStart = m_Vehicle.GetOrigin();
		vector target;
		AIWaypoint wp;
		// 降車の命令のケースでは、移動の代わりに、シナリオが置くのと同じ、降車のウェイポイントを渡す
		if (m_bOrderGetOut)
			wp = AIWaypoint.Cast(SpawnAt(WP_GETOUT, m_vVehicleStart));
		else if (FindLandPoint(m_vVehicleStart, MOVE_DISTANCE_M, target))
			wp = AIWaypoint.Cast(SpawnAt(WP_MOVE, target));

		if (!wp)
		{
			Fail("no waypoint");
			return;
		}

		if (!m_bOrderGetOut)
			wp.SetCompletionRadius(5);

		m_Group.AddWaypoint(wp);
		m_Queue.CallLater(WatchFire, CONTACT_STEP_S * 1000);
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchFire()
	{
		if (!m_Group || !m_Vehicle)
		{
			Fail("group or vehicle gone");
			return;
		}

		m_iWatchedS += CONTACT_STEP_S;
		int inVehicle = CountInVehicle();
		if (inVehicle < m_iMinInVehicle)
			m_iMinInVehicle = inVehicle;

		SCR_EBurningState state = GetHullFire();

		float moved = vector.DistanceXZ(m_vVehicleStart, m_Vehicle.GetOrigin());
		SKMT_Log.Line(string.Format("VEHICLEFIREWATCH,t=%1,in=%2,agents=%3,fire=%4,vehicleMoved=%5", m_iWatchedS, inVehicle, m_Group.GetAgentsCount(), state, Math.Round(moved)));
		if (m_iWatchedS < FIRE_WATCH_S)
		{
			m_Queue.CallLater(WatchFire, CONTACT_STEP_S * 1000);
			return;
		}

		SKMT_Log.Line(string.Format("VEHICLEFIRE,case=%1,boarded=%2,inEnd=%3,inMin=%4,fireEnd=%5,vehicleMoved=%6", m_sName, m_iBoarded, inVehicle, m_iMinInVehicle, state, Math.Round(moved)));
		// 着火しかけからは、Mod が有効でも降りる。それより軽い煙では、有効なら全員が残り、無効 (本体のまま) なら全員が降りる
		// 降車の命令は、Mod が有効でも、車両の状態に関わらず、通す
		bool expectStay = SKM_Settings.Get().m_bVehicle && m_eFireState < SCR_EBurningState.SMOKING_IGNITING && !m_bOrderGetOut;
		// 段階の一致までは求めない。煙は、時間がたつと弱まる。見るのは、降りる基準 (着火しかけ) のどちら側にいるか
		bool wasBelow = m_eFireState < SCR_EBurningState.SMOKING_IGNITING;
		bool isBelow = state < SCR_EBurningState.SMOKING_IGNITING;
		if (state == SCR_EBurningState.NONE || wasBelow != isBelow)
			Fail("the fire state left the range that the case is about");
		else if (expectStay && m_iMinInVehicle < m_iBoarded)
			Fail("the squad left a vehicle that is only smoking");
		// 残っただけでは足りない。煙の出ている車両を、使い続けられることまで見る
		else if (expectStay && moved < MOVE_MIN_M)
			Fail("the squad stayed but the vehicle did not move");
		else if (!expectStay && inVehicle != 0)
			Fail("the squad stayed in a vehicle that it is expected to leave");
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchContact()
	{
		// 全員が倒れると、分隊のエンティティが消える。交戦の結果であって、テストの失敗ではない
		if (!m_Group || !m_Vehicle)
		{
			// sawEnemy は、5秒おきの記録でしか立たない。0 のまま全滅しても、気づく前だったとは言い切れないので、失敗にはしない
			SKMT_Log.Line(string.Format("VEHICLE,case=%1,boarded=%2,inEnd=0,inMin=%3,agentsEnd=0,endedAt=%4,sawEnemy=%5", m_sName, m_iBoarded, m_iMinInVehicle, m_iWatchedS, m_bSawEnemy));
			// 敵が撃たないケースでは、起きないはず。判定できないまま、通ったことにしない
			if (m_bEnemyHoldsFire)
				Fail("group or vehicle gone");
			else
				Finish();

			return;
		}

		// 敵の兵士は、分隊を出してから少し後に出そろうので、毎回かける (2回目からは、何も変わらない)
		KeepAwake(m_EnemyGroup);

		m_iWatchedS += CONTACT_STEP_S;
		// 敵に気づく前に、留めるかどうかの判断そのものを確かめる。降りたかどうかだけでは、降りた理由を見分けられない
		// (例: エンジンを壊す操作が「撃たれた」と記録されても、同じく降りる)。負傷の状態が付くのを待つため、最初の記録で見る
		if (m_iWatchedS == CONTACT_STEP_S && m_bEnemyHoldsFire && !CheckHoldDecision())
			return;

		if (m_iWatchedS == ENEMY_MOVE_AT_S)
			SendEnemyTo(m_Vehicle.GetOrigin());

		int inVehicle = CountInVehicle();
		if (inVehicle < m_iMinInVehicle)
			m_iMinInVehicle = inVehicle;

		int enemies;
		float enemyDistance = -1;
		if (m_EnemyGroup)
		{
			enemies = m_EnemyGroup.GetAgentsCount();
			IEntity enemyLeader = m_EnemyGroup.GetLeaderEntity();
			if (enemyLeader)
				enemyDistance = vector.DistanceXZ(enemyLeader.GetOrigin(), m_Vehicle.GetOrigin());
		}

		if (KnowsEnemy(m_Group))
			m_bSawEnemy = true;

		// 降りた理由を切り分けるために、本体が「車両が使えない」と見る2つの条件も出す
		SKMT_Log.Line(string.Format("VEHICLEWATCH,t=%1,in=%2,agents=%3,enemies=%4,onFire=%5,canMove=%6,sees=%7,seen=%8,dist=%9", m_iWatchedS, inVehicle, m_Group.GetAgentsCount(), enemies, SCR_AIVehicleUsability.VehicleIsOnFire(m_Vehicle), SCR_AIVehicleUsability.VehicleCanMove(m_Vehicle), KnowsEnemy(m_Group), KnowsEnemy(m_EnemyGroup), Math.Round(enemyDistance)));
		string seats = DescribeSeats();
		if (inVehicle > 0)
			SKMT_Log.Line("VEHICLESEATS," + seats);

		if (!seats.Contains("pilot"))
			m_bPilotLeft = true;

		if (m_iWatchedS < CONTACT_WATCH_S)
		{
			m_Queue.CallLater(WatchContact, CONTACT_STEP_S * 1000);
			return;
		}

		SKMT_Log.Line(string.Format("VEHICLE,case=%1,boarded=%2,inEnd=%3,inMin=%4,agentsEnd=%5", m_sName, m_iBoarded, inVehicle, m_iMinInVehicle, m_Group.GetAgentsCount()));
		if (!m_bSawEnemy)
		{
			Fail("the squad never noticed the enemy");
			return;
		}

		// 判定するのは、敵が撃たないケースだけ。撃たれるケースは、倒れる人数と時点がばらつくので、値を出すだけにする。
		// 本体のままの動き (車両の機能が無効) も判定する。本体の更新で動きが変わったことに、気づけるようにするため
		bool modOn = SKM_Settings.Get().m_bVehicle;
		// 運転手を負傷させたケースは、留める判断だけを見る (CheckHoldDecision)。負傷した兵士は、治療のために自分から降りることがあり、
		// 降りたかどうかでは、判断の結果を見分けられない
		bool unarmed = (m_sName == "VEHICLE_UNARMED_UNSHOT" || m_bShotEarlier || m_bImmobile) && !m_bDriverWounded;
		if (!m_bEnemyHoldsFire || !unarmed)
			Finish();
		// 人数ではなく、運転席で見る。運ばれている歩兵が残っていても、乗組員が降りていれば、失敗
		else if (modOn && m_bShotEarlier && !m_bPilotLeft)
			Fail("the driver stayed although the vehicle had been shot earlier");
		else if (modOn && m_bImmobile && !m_bPilotLeft)
			Fail("the driver stayed in an unarmed vehicle that cannot move");
		else if (modOn && m_bImmobile)
			Finish();
		else if (modOn && !m_bShotEarlier && m_bPilotLeft)
			Fail("the driver left an unarmed vehicle before being shot");
		else if (!modOn && m_iMinInVehicle != 0)
			Fail("vanilla is expected to empty an unarmed vehicle on contact");
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊が、敵のまとまりを1つでも知っているか。降車が起きないときに、交戦が始まっていないだけかを見分ける
	protected bool KnowsEnemy(SCR_AIGroup group)
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(group);
		return utility && utility.m_Perception && utility.m_Perception.m_MostDangerousCluster;
	}

	//------------------------------------------------------------------------------------------------
	//! 車内にいる兵士の、席の種類と、生死の状態。降りない兵士が、倒れているだけかを見分ける
	protected string DescribeSeats()
	{
		string text;
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			string seat = SeatOf(agent);
			if (seat == string.Empty)
				continue;

			string life = "?";
			CharacterControllerComponent controller = ChimeraCharacter.Cast(agent.GetControlledEntity()).GetCharacterController();
			if (controller)
				life = typename.EnumToString(ECharacterLifeState, controller.GetLifeState());

			text += seat + ":" + life + " ";
		}

		return text;
	}

	//------------------------------------------------------------------------------------------------
	//! この Mod が、今の車両の乗組員を留めると判断するかを、期待と比べる。合わなければ、ケースを失敗で終えて false を返す
	protected bool CheckHoldDecision()
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		SCR_AIGroupVehicle groupVehicle;
		if (utility && utility.m_VehicleMgr)
			groupVehicle = utility.m_VehicleMgr.FindVehicle(m_Vehicle);

		SCR_AIVehicleUsageComponent usage;
		if (groupVehicle)
			usage = groupVehicle.GetVehicleUsageComponent();

		if (!usage)
		{
			Fail("the vehicle is not registered to the squad");
			return false;
		}

		// 負傷のケースでは、運転手が運転席にいて、負傷の状態であることを、先に確かめる。
		// 治療のために降りた後だと、「運転手がいない」という別の理由で、留めない判断になり、負傷の判定を見たことにならない
		if (m_bDriverWounded && !IsWoundedAgent(groupVehicle.GetDriver()))
		{
			Fail("the driver is not seated and wounded when the decision is read");
			return false;
		}

		bool hold = SKM_VehicleCrewHold.ShouldHold(groupVehicle);
		bool shot = usage.SKM_WasShot();
		SKMT_Log.Line(string.Format("HOLDCHECK,shouldHold=%1,wasShot=%2", hold, shot));
		if (!SKM_Settings.Get().m_bVehicle)
		{
			if (hold)
			{
				Fail("holding although the vehicle feature is disabled");
				return false;
			}

			return true;
		}

		bool armed = groupVehicle.HasWeapon();
		bool expectHold = !armed && !m_bShotEarlier && !m_bImmobile && !m_bDriverWounded;
		// 撃たれた記録が立つのは、先に撃たれたケースだけ。エンジンを壊す操作や、出血で立つと、留めない理由を取り違える
		if (shot != m_bShotEarlier)
		{
			Fail("unexpected shot record");
			return false;
		}

		if (hold != expectHold)
		{
			Fail("unexpected hold decision");
			return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsWoundedAgent(IEntity soldier)
	{
		if (!soldier)
			return false;

		AIControlComponent control = AIControlComponent.Cast(soldier.FindComponent(AIControlComponent));
		if (!control)
			return false;

		SCR_ChimeraAIAgent agent = SCR_ChimeraAIAgent.Cast(control.GetControlAIAgent());
		return agent && agent.m_InfoComponent && agent.m_InfoComponent.HasUnitState(EUnitState.WOUNDED);
	}

	//------------------------------------------------------------------------------------------------
	//! 運転手に、出血を付ける。本体は、出血している AI の兵士を「負傷」の状態にする (SCR_AIInfoComponent.EvaluateWoundedState)
	protected bool WoundDriver()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			ChimeraCharacter character = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (!character || !character.IsInVehicle())
				continue;

			CompartmentAccessComponent access = character.GetCompartmentAccessComponent();
			if (!access || !PilotCompartmentSlot.Cast(access.GetCompartment()))
				continue;

			SCR_CharacterDamageManagerComponent damageManager = SCR_CharacterDamageManagerComponent.Cast(SCR_DamageManagerComponent.GetDamageManager(character));
			if (!damageManager)
				continue;

			damageManager.AddParticularBleeding();
			SKMT_Log.Line(string.Format("DRIVERWOUNDED,bleeding=%1", damageManager.IsBleeding()));
			return damageManager.IsBleeding();
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! エンジンを壊して、車両を動けなくする。弾のダメージとしては与えない (「撃たれた」と記録させないため)
	protected bool BreakEngine()
	{
		SCR_DamageManagerComponent damageManager = SCR_DamageManagerComponent.GetDamageManager(m_Vehicle);
		if (!damageManager)
			return false;

		array<HitZone> hitZones = {};
		damageManager.GetAllHitZones(hitZones);
		foreach (HitZone hitZone : hitZones)
		{
			if (SCR_EngineHitZone.Cast(hitZone))
				hitZone.SetHealthScaled(0);
		}

		bool broken = !SCR_AIVehicleUsability.VehicleCanMove(m_Vehicle);
		SKMT_Log.Line(string.Format("IMMOBILE,canMove=%1", !broken));
		return broken;
	}

	//------------------------------------------------------------------------------------------------
	//! BreakEngine で壊したエンジンを、直す。直って、動けるようになったら、真
	protected bool RepairEngine()
	{
		SCR_DamageManagerComponent damageManager = SCR_DamageManagerComponent.GetDamageManager(m_Vehicle);
		if (!damageManager)
			return false;

		array<HitZone> hitZones = {};
		damageManager.GetAllHitZones(hitZones);
		foreach (HitZone hitZone : hitZones)
		{
			if (SCR_EngineHitZone.Cast(hitZone))
				hitZone.SetHealthScaled(1);
		}

		bool canMove = SCR_AIVehicleUsability.VehicleCanMove(m_Vehicle);
		SKMT_Log.Line(string.Format("REPAIRED,canMove=%1", canMove));
		return canMove;
	}

	//------------------------------------------------------------------------------------------------
	//! 車内の、運転席でない兵士の1人に、小さな弾のダメージを与える
	protected bool ShootPassenger()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			ChimeraCharacter character = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (!character || !character.IsInVehicle())
				continue;

			CompartmentAccessComponent access = character.GetCompartmentAccessComponent();
			if (!access || PilotCompartmentSlot.Cast(access.GetCompartment()))
				continue;

			SCR_DamageManagerComponent damageManager = SCR_DamageManagerComponent.GetDamageManager(character);
			if (!damageManager)
				continue;

			vector hitPosDirNorm[3];
			SCR_DamageContext context = new SCR_DamageContext(EDamageType.KINETIC, 1, hitPosDirNorm, character, damageManager.GetDefaultHitZone(), null, null, -1, -1);
			damageManager.HandleDamage(context);
			SKMT_Log.Line("SHOTEARLIER,passenger");
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected int CountInVehicle()
	{
		int count;
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			ChimeraCharacter character = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (character && character.IsInVehicle())
				count++;
		}

		return count;
	}
}
