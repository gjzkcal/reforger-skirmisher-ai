//! 動けない、武装のある車両の銃手のケース (GUNNER_*)。乗車と、車体の用意までは、車両のケースの流れを通る。
//! 敵のいるケース (GUNNER_ENEMY_) は、SKMT_GunnerEnemyCase が、見張りの部分を置き換える
class SKMT_GunnerCase : SKMT_VehicleCase
{
	// 銃手のケースを見る時間。交戦を保つ既定の時間 (60秒) より短くして、見ている間、段階が高いままにする
	static const int GUNNER_WATCH_S = 45;
	// 段階が下がるのを待つケースで、テストの間だけ使う、段階を保つ時間
	static const int GUNNER_SHORT_ENGAGED_S = 15;
	static const int GUNNER_SHORT_NEAR_S = 10;
	// 段階が下がってから、銃手が降りて、分隊のところへ来るまでを見る時間
	static const int GUNNER_AFTER_DROP_S = 45;
	// 銃手を留めた後の、2つ目の働きかけを出す時点
	static const int GUNNER_ORDER_AT_S = 20;
	// 分隊が車両のそばに留まるケースで、命じる移動の距離。この Mod が「分隊は離れた」と見る距離 (15 m) より短い
	static const float GUNNER_NEAR_MOVE_M = 8;
	// 上の、短い移動の、完了の半径。移動の距離より小さくする。大きいと、命じた時点で完了して、分隊が、移動を組み立てない
	// (4 m の移動に、半径 5 m を付けたときに起きた。2026-12-03)
	static const float GUNNER_NEAR_RADIUS_M = 2;
	// 分隊が車両のそばに留まるケースで、段階が下がった後に、2回目の移動を命じる時点
	static const int GUNNER_SECOND_MOVE_AT_S = 45;
	// 「分隊は離れた」と見る距離 (SKM_VehicleGunnerHold.SQUAD_AWAY_M) の、少し外への移動。
	// 近いケース (8 m) と、遠いケース (60 m) だけだと、しきい値を 30 m に上げても、どのケースも通る
	static const float GUNNER_SHORT_MOVE_M = 25;
	// 降りた銃手が、分隊長から、この距離の中に来ていれば、分隊のところへ来た、と見る
	static const float GUNNER_REJOINED_M = 25;

	protected int m_iGunnerLimitS;
	protected bool m_bGunnerStayedAlone;
	protected bool m_bGunnerLeftEarly;
	protected bool m_bGunnerHeldSeen;
	protected bool m_bGunnerHeldBeforeOrder;
	protected bool m_bGunnerOrdered;
	// 2つ目の働きかけをする時刻
	protected int m_iGunnerOrderAtS;
	protected bool m_bGunnerSawHigh;
	protected bool m_bGunnerWaitedLow;
	// 終わりの時点で、留めた記録が残っているか
	protected bool m_bGunnerHeldEnd;
	// この Mod が、銃手を、分隊のところへ向かわせた回数
	protected int m_iGunnerRejoins;
	// 段階が下がった後に、車両の外の銃手が、分隊から、この Mod が「離れている」と見る距離にいたか
	protected bool m_bGunnerOutFarLow;
	protected float m_fGunnerWaitSquadM;
	protected SCR_EBurningState m_eGunnerFire;
	protected float m_fGunnerRidersMovedM;
	protected AIAgent m_GunnerAgent;
	protected ref array<AIAgent> m_aGunnerRiders = {};
	// この Mod が降車を伝えた理由の、出た順の一覧 (重ねない)。Mod は、送り直すたびに最後の理由を上書きする
	// (SKM_VehicleGunnerHold.Dismount) ので、終わりの値だけでは、先に出た理由が隠れる。
	// 送り直しは 10 秒以上空く (RESEND_MS) ので、5秒おきの見張りで読めば、分隊が残っている間の理由は取りこぼさない。
	// 敵のいるケースは、分隊が全滅しうるので、伝えたときにも読む (SKMT_GunnerEnemyCase.NoteSquadMessage)
	protected ref array<string> m_aGunnerReleases = {};

	//------------------------------------------------------------------------------------------------
	protected void NoteRelease(SCR_AIGroupUtilityComponent utility)
	{
		if (!utility)
			return;

		string reason = utility.SKM_GetGunnerHold().GetLastReleaseReason();
		if (reason != string.Empty && !m_aGunnerReleases.Contains(reason))
			m_aGunnerReleases.Insert(reason);
	}

	//------------------------------------------------------------------------------------------------
	protected bool WasReleasedFor(string reason)
	{
		return m_aGunnerReleases.Contains(reason);
	}

	//------------------------------------------------------------------------------------------------
	protected bool WasReleasedOtherThan(string reason)
	{
		foreach (string seen : m_aGunnerReleases)
		{
			if (seen != reason)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected string JoinReleases()
	{
		string joined;
		foreach (string seen : m_aGunnerReleases)
		{
			if (joined != string.Empty)
				joined += "/";

			joined += seen;
		}

		return joined;
	}

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		CaseVehicle(VEHICLE_ARMED);
	}

	//------------------------------------------------------------------------------------------------
	override protected bool StartOwnFlow()
	{
		StartGunner();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! StartGunner の最後。敵のいるケースは、見張りの前に敵を出す必要があり、見る回数も違うので、ここを置き換える
	protected void StartWatching()
	{
		m_Queue.CallLater(WatchGunner, CONTACT_STEP_S * 1000);
	}

	//------------------------------------------------------------------------------------------------
	//! 動けない、武装のある車両の銃手のケース。段階を、スクリプトで上げて、分隊に移動を命じる。
	//! 敵を出すのは、敵のいるケース (GUNNER_ENEMY_) だけ (SpawnGunnerEnemy)。
	//! 本体が「動けない車両」から降ろす判定は、分隊が移動を組み立てるときに働く (SCR_AILeaveStaticVehicles)
	protected void StartGunner()
	{
		// 判定は、乗ったときの席で、兵士を見分けて行う。車外の兵士の距離だけで見ると、最初から乗れなかった兵士が混ざる
		// (機関銃付きの車両は3席で、4人目は乗れない)
		m_GunnerAgent = null;
		m_aGunnerRiders.Clear();
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			string seat = SeatOf(agent);
			if (seat == "turret")
				m_GunnerAgent = agent;
			else if (seat != string.Empty)
				m_aGunnerRiders.Insert(agent);
		}

		if (!m_GunnerAgent || m_aGunnerRiders.IsEmpty())
		{
			Fail("no gunner, or nobody else, boarded");
			return;
		}

		if (!BreakEngine())
		{
			Fail("the vehicle can still move");
			return;
		}

		// 本体は、分隊長を、銃座には座らせなかった (2026-12-03、41回の記録)。分隊長が銃座に残る場面は、指名して作る
		if (m_sName == "GUNNER_LEADER" || m_sName == "GUNNER_LEADER_LEAVE")
		{
			m_Group.SetNewLeader(m_GunnerAgent);
			if (m_Group.GetLeaderAgent() != m_GunnerAgent)
			{
				Fail("the gunner did not become the leader");
				return;
			}
		}

		m_eGunnerFire = SCR_EBurningState.NONE;
		if (m_sName == "GUNNER_SMOKE")
			m_eGunnerFire = SCR_EBurningState.SMOKING_LIGHT;
		else if (m_sName == "GUNNER_HEAVYSMOKE")
			m_eGunnerFire = SCR_EBurningState.SMOKING_HEAVY;
		else if (m_sName == "GUNNER_IGNITING")
			m_eGunnerFire = SCR_EBurningState.SMOKING_IGNITING;

		if (m_eGunnerFire != SCR_EBurningState.NONE && !SetHullFire(m_eGunnerFire))
			return;

		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility)
		{
			Fail("no utility");
			return;
		}

		m_iGunnerLimitS = GUNNER_WATCH_S;
		// 段階が下がるのを待つケースでは、保つ時間を縮める。交戦と接敵間近を合わせた時間の後に、警戒に下がる
		if (m_sName == "GUNNER_LEAVE" || m_sName == "GUNNER_LEADER_LEAVE" || m_sName == "GUNNER_LEAVE_SHORT" || IsSentOutByOther() || m_sName == "GUNNER_WAIT_NEAR")
		{
			SaveHoldTimes();
			SKM_AlertTuning.s_iEngagedHoldMs = GUNNER_SHORT_ENGAGED_S * 1000;
			SKM_AlertTuning.s_iContactNearHoldMs = GUNNER_SHORT_NEAR_S * 1000;
			m_iGunnerLimitS = GUNNER_SHORT_ENGAGED_S + GUNNER_SHORT_NEAR_S + GUNNER_AFTER_DROP_S;
		}

		// 留めるしきい値は、接敵間近。その両側 (接敵間近では留め、1つ下の警戒では留めない) から始めるケースを持つ。
		// 交戦と平時からしか始めないと、しきい値を、1段ずらしても、気づけない
		SKM_EAlertStage startStage = SKM_EAlertStage.ENGAGED;
		SKM_EAlertReason startReason = SKM_EAlertReason.SHOT_AT;
		if (m_sName == "GUNNER_STAY_NEAR")
			startStage = SKM_EAlertStage.CONTACT_NEAR;
		else if (m_sName == "GUNNER_WARY")
		{
			startStage = SKM_EAlertStage.WARY;
			startReason = SKM_EAlertReason.GUNSHOT_FAR;
		}

		utility.SKM_Stimulate(startStage, startReason);

		if (utility.SKM_GetState().GetStage() != startStage)
		{
			Fail("the stage is not the one the case starts from");
			return;
		}

		m_vVehicleStart = m_Vehicle.GetOrigin();
		// 分隊が車両のそばに留まるケースでは、すぐ近くへの移動を命じる。移動を組み立てさせて、本体の降車の判定は通す
		float distance = MOVE_DISTANCE_M;
		float radius = 5;
		if (m_sName == "GUNNER_WAIT_NEAR")
		{
			distance = GUNNER_NEAR_MOVE_M;
			radius = GUNNER_NEAR_RADIUS_M;
		}
		else if (m_sName == "GUNNER_LEAVE_SHORT")
		{
			distance = GUNNER_SHORT_MOVE_M;
			radius = GUNNER_NEAR_RADIUS_M;
		}

		m_bGunnerStayedAlone = false;
		m_bGunnerLeftEarly = false;
		m_bGunnerHeldSeen = false;
		m_bGunnerHeldBeforeOrder = false;
		m_bGunnerOrdered = false;
		m_bGunnerSawHigh = false;
		m_bGunnerWaitedLow = false;
		m_bGunnerOutFarLow = false;
		m_fGunnerWaitSquadM = -1;
		m_fGunnerRidersMovedM = 0;
		// 銃手が、この Mod でない出し元に降ろされた後に、段階が下がるケースでは、段階が高いうちに、銃座を出させる。
		// 段階が下がった後まで銃座にいると、この Mod が降車を伝えて、見たい経路 (伝えていない銃手を向かわせる) を通らない
		m_iGunnerOrderAtS = GUNNER_ORDER_AT_S;
		if (IsSentOutByOther())
			m_iGunnerOrderAtS = GUNNER_SHORT_ENGAGED_S;

		if (!OrderGunnerSquad(false, distance, radius))
			return;

		StartWatching();
	}

	//------------------------------------------------------------------------------------------------
	//! 残っているウェイポイントを外して、移動か、降車のウェイポイントを渡す。
	//! 機関銃付きの車両は3席で、4人目が乗れないので、乗車のウェイポイントは、完了しないまま残る。
	//! 残したまま足すと、次の命令は、その後ろに並んで、始まらない
	protected bool OrderGunnerSquad(bool getOut, float distance, float radius = 5)
	{
		vector target;
		AIWaypoint wp;
		if (getOut)
			wp = AIWaypoint.Cast(SpawnAt(WP_GETOUT, m_vVehicleStart));
		// 北東には、高い木の塀がある。銃手が、個別の移動で塀に突き当たると、回り込む分だけ遅れて着く。突き当たる動きは、DETOUR_FENCE で見る
		else if (FindLandPoint(m_vVehicleStart, distance, target, AvoidsTallFence()))
			wp = AIWaypoint.Cast(SpawnAt(WP_MOVE, target));

		if (!wp)
		{
			Fail("no waypoint");
			return false;
		}

		if (!getOut)
			wp.SetCompletionRadius(radius);

		array<AIWaypoint> pending = {};
		m_Group.GetWaypoints(pending);
		foreach (AIWaypoint old : pending)
		{
			m_Group.RemoveWaypoint(old);
		}

		m_Group.AddWaypoint(wp);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 段階が高いうちに、銃手を、この Mod でない出し元に降ろさせるケースか
	protected bool IsSentOutByOther()
	{
		return m_sName == "GUNNER_OUT_REJOIN";
	}

	//------------------------------------------------------------------------------------------------
	protected bool AvoidsTallFence()
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchGunner()
	{
		if (!m_Group || !m_Vehicle || !m_GunnerAgent)
		{
			Fail("group, vehicle, or gunner gone");
			return;
		}

		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility)
		{
			Fail("no utility");
			return;
		}

		KeepAwake(m_Group);
		NoteRelease(utility);
		m_iWatchedS += CONTACT_STEP_S;
		SKM_EAlertStage stage = utility.SKM_GetState().GetStage();
		bool high = stage >= SKM_EAlertStage.CONTACT_NEAR;
		bool gunnerIn = SeatOf(m_GunnerAgent) == "turret";
		int inVehicle = CountInVehicle();
		bool held = utility.SKM_GetGunnerHold().HasHeld();

		// 乗っていた兵士 (銃手を除く) が、車両から、どこまで離れたか。残った銃手のために、分隊の移動が止まっていないかを見る。
		// いちばん離れていない兵士で見る。いちばん離れた兵士で見ると、1人だけが進んで、残りが車両のそばに留まっていても、通る。
		// 席に残っている兵士は、0 m と数える。意識のない兵士は、進めないので、数えない
		float ridersMoved = -1;
		foreach (AIAgent rider : m_aGunnerRiders)
		{
			if (!rider || !rider.GetControlledEntity() || !SCR_AIDamageHandling.IsConscious(rider.GetControlledEntity()))
				continue;

			// 初期値を書く。ループの中で宣言した変数が、回ごとに 0 に戻るかは、確かめていない
			float d = 0;
			if (SeatOf(rider) == string.Empty)
				d = vector.DistanceXZ(rider.GetControlledEntity().GetOrigin(), m_vVehicleStart);

			if (ridersMoved < 0 || d < ridersMoved)
				ridersMoved = d;
		}

		if (ridersMoved < 0)
			ridersMoved = 0;

		if (ridersMoved > m_fGunnerRidersMovedM)
			m_fGunnerRidersMovedM = ridersMoved;

		// 降りた銃手が、分隊長のところへ来たか。銃手が分隊長のときと、分隊長に意識がないときは、
		// 乗っていた、意識のある兵士のうち、いちばん近い者までの距離で見る
		float toLeader = -1;
		IEntity leader = m_Group.GetLeaderEntity();
		IEntity gunner = m_GunnerAgent.GetControlledEntity();
		if (leader && gunner && leader != gunner && SCR_AIDamageHandling.IsConscious(leader))
		{
			toLeader = vector.DistanceXZ(leader.GetOrigin(), gunner.GetOrigin());
		}
		else if (gunner)
		{
			foreach (AIAgent other : m_aGunnerRiders)
			{
				if (!other || !other.GetControlledEntity() || !SCR_AIDamageHandling.IsConscious(other.GetControlledEntity()))
					continue;

				float toOther = vector.DistanceXZ(other.GetControlledEntity().GetOrigin(), gunner.GetOrigin());
				if (toLeader < 0 || toOther < toLeader)
					toLeader = toOther;
			}
		}

		if (high)
			m_bGunnerSawHigh = true;

		// 別の席に乗り直した銃手は、数えない。この Mod は、車内の兵士を、向かわせない。
		// 終わりの時点も、数えない。この Mod の見直しは2秒おきなので、最後の見直しの後に離れた銃手は、向かわせる機会がない
		if (!high && SeatOf(m_GunnerAgent) == string.Empty && toLeader >= SKM_VehicleGunnerHold.SQUAD_AWAY_M && m_iWatchedS < m_iGunnerLimitS)
			m_bGunnerOutFarLow = true;

		if (held)
			m_bGunnerHeldSeen = true;

		if (high && gunnerIn && inVehicle == 1)
			m_bGunnerStayedAlone = true;

		if (high && !gunnerIn && !m_bGunnerOrdered)
			m_bGunnerLeftEarly = true;

		string gunnerSeat = SeatLabel(m_GunnerAgent);
		// 分隊長が銃手のときだけ、分隊長の席を出す。降りた後も turret と出すと、同じ行の gunnerSeat=out と食い違う
		string leaderSeat = "none";
		if (leader && leader == gunner)
			leaderSeat = gunnerSeat;

		SKMT_Log.Line(string.Format("GUNNERWATCH,t=%1,stage=%2,in=%3,gunnerIn=%4,held=%5,ridersMoved=%6,toLeader=%7,leader=%8,seats=%9", m_iWatchedS, typename.EnumToString(SKM_EAlertStage, stage), inVehicle, gunnerIn, held, Math.Round(ridersMoved), Math.Round(toLeader), leaderSeat, DescribeSeats()) + ",gunnerSeat=" + gunnerSeat);

		// 降りないときに、分隊が、命令を処理していないだけかを見分ける
		array<AIWaypoint> waypoints = {};
		m_Group.GetWaypoints(waypoints);
		string activity = "none";
		if (utility.GetCurrentAction())
			activity = utility.GetCurrentAction().Type().ToString();

		SKMT_Log.Line(string.Format("GUNNERACT,t=%1,activity=%2,waypoints=%3,gunner=%4", m_iWatchedS, activity, waypoints.Count(), DescribeActions(gunner)));

		if (m_iWatchedS == m_iGunnerOrderAtS && !GiveSecondOrder(utility, gunnerIn, held))
			return;

		// 分隊が車両のそばに留まるケース。段階が下がっても、銃手が銃座に残っていることを見てから、遠くへの移動を命じる。
		// 段階が低い間に、分隊が移動を組み立てると、本体が、銃手も降ろす
		if (m_sName == "GUNNER_WAIT_NEAR" && m_iWatchedS == GUNNER_SECOND_MOVE_AT_S)
		{
			// 車内の人数ではなく、銃手の席で見る。段階が低い間、本体は、動けない車両に運転手を送っては降ろす
			m_bGunnerWaitedLow = !high && gunnerIn;
			if (leader)
				m_fGunnerWaitSquadM = vector.DistanceXZ(leader.GetOrigin(), m_vVehicleStart);

			m_bGunnerOrdered = true;
			// 最初に与えた「撃たれた」が、この場所を、戦闘の場所として記録している。残したまま、近くへの移動を命じると、
			// 「戦闘中の場所へ向かっている」として、段階が、接敵間近に上がり直す (2026-12-03 に起きた)
			SKM_FightSites.Clear();
			if (!OrderGunnerSquad(false, MOVE_DISTANCE_M))
				return;
		}

		if (m_iWatchedS < m_iGunnerLimitS)
		{
			m_Queue.CallLater(WatchGunner, CONTACT_STEP_S * 1000);
			return;
		}

		bool modOn = SKM_Settings.Get().m_bVehicle;
		SKMT_Log.Line(string.Format("GUNNER,case=%1,vehicleOn=%2,stage=%3,inEnd=%4,gunnerIn=%5,stayedAlone=%6,heldSeen=%7,ridersMoved=%8,toLeader=%9", m_sName, modOn, typename.EnumToString(SKM_EAlertStage, stage), inVehicle, gunnerIn, m_bGunnerStayedAlone, m_bGunnerHeldSeen, Math.Round(m_fGunnerRidersMovedM), Math.Round(toLeader)));
		string release = utility.SKM_GetGunnerHold().GetLastReleaseReason();
		SCR_EBurningState fireEnd = GetHullFire();
		m_bGunnerHeldEnd = held;
		m_iGunnerRejoins = utility.SKM_GetGunnerHold().GetRejoinCount();
		SKMT_Log.Line(string.Format("GUNNERMOD,release=%1,fireEnd=%2,waitedLow=%3,waitSquad=%4,heldEnd=%5,rejoins=%6,outFarLow=%7", release, typename.EnumToString(SCR_EBurningState, fireEnd), m_bGunnerWaitedLow, Math.Round(m_fGunnerWaitSquadM), m_bGunnerHeldEnd, m_iGunnerRejoins, m_bGunnerOutFarLow) + ",releases=" + JoinReleases());
		string reason = JudgeGunner(modOn, high, gunnerIn, inVehicle, toLeader, release, fireEnd);
		if (reason != string.Empty)
		{
			Fail(reason);
			return;
		}

		// 合格にはするが、見たかった経路を通っていない回を、記録で見分けられるようにする
		if (m_sName == "GUNNER_OUT_REJOIN" && modOn && m_iGunnerRejoins == 0)
			SKMT_Log.Line("UNTESTED,GUNNER_OUT_REJOIN,the gunner came near the squad by themselves, so the mod's sending was not exercised");

		Finish();
	}

	//------------------------------------------------------------------------------------------------
	//! 銃手を留めた後に、2つ目の働きかけをするケース。留めが働いていたかを、働きかけの前に控える。
	//! 働きかけの後に、銃手が降りたことだけを見ると、留めが働かずに、本体が降ろした場合と、見分けられない
	protected bool GiveSecondOrder(notnull SCR_AIGroupUtilityComponent utility, bool gunnerIn, bool held)
	{
		if (m_sName != "GUNNER_ORDER_OUT" && m_sName != "GUNNER_OTHER_SENDER" && !IsSentOutByOther() && m_sName != "GUNNER_BURN_LATER" && m_sName != "GUNNER_REPAIRED")
			return true;

		m_bGunnerHeldBeforeOrder = gunnerIn && held && CountInVehicle() == 1;
		m_bGunnerOrdered = true;
		if (m_sName == "GUNNER_ORDER_OUT")
			return OrderGunnerSquad(true, 0);

		if (m_sName == "GUNNER_BURN_LATER")
			return SetHullFire(SCR_EBurningState.SMOKING_IGNITING);

		if (m_sName == "GUNNER_REPAIRED")
		{
			if (!RepairEngine())
			{
				Fail("the vehicle still cannot move");
				return false;
			}

			return true;
		}

		// この Mod が届けないのは、本体の「動けない車両から降ろす」処理の依頼だけ。ほかの出し元の依頼は、留めている銃手にも届く。
		// 降車のウェイポイントは、この経路を通らないので、ここで、別の出し元の名前で、直接送る
		AICommunicationComponent comms = m_Group.GetCommunicationComponent();
		if (!comms)
		{
			Fail("no comms");
			return false;
		}

		SCR_AIMessageHandling.SendDismountMessage(m_GunnerAgent, m_Vehicle, 0, null, comms, "SKMT");
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 銃手のケースの判定。通れば、空の文字列
	protected string JudgeGunner(bool modOn, bool high, bool gunnerIn, int inVehicle, float toLeaderM, string release, SCR_EBurningState fireEnd)
	{
		// 本体のままの動き (車両の機能が無効) も判定する。本体の更新で動きが変わったことに、気づけるようにするため。
		// 本体は、どのケースでも、動けない車両から、銃手を降ろす。車内の人数ではなく、銃手の席で見る。
		// 本体は、動けない車両に運転手を送っては降ろすので、終わりの時点に、別の兵士が車内にいることがある
		if (!modOn)
		{
			if (m_bGunnerHeldSeen)
				return "a gunner was held although the vehicle feature is disabled";

			if (gunnerIn)
				return "vanilla is expected to make the gunner leave a vehicle that cannot move";

			return string.Empty;
		}

		if (m_sName == "GUNNER_STAY" || m_sName == "GUNNER_LEADER" || m_sName == "GUNNER_STAY_NEAR" || m_sName == "GUNNER_SMOKE" || m_sName == "GUNNER_HEAVYSMOKE")
		{
			if (!high)
				return "the stage dropped before the end";

			// 煙は、時間で弱まることがある。消えた後に留まっていても、煙の中で留まったことには、ならない
			if (fireEnd != m_eGunnerFire)
				return "the fire state changed during the case";

			if (m_bGunnerLeftEarly || !gunnerIn)
				return "the gunner left while the stage was high";

			// 一度、銃手だけになったことではなく、終わりの時点で、銃手だけであることを見る。後から、別の兵士が席に戻ることがある
			if (inVehicle != 1)
				return "somebody else is in the vehicle that cannot move";

			if (!m_bGunnerHeldSeen)
				return "the gunner stayed, but not because the mod held them";

			if (m_fGunnerRidersMovedM < MOVE_MIN_M)
				return "the soldiers who got out did not move away";

			return string.Empty;
		}

		if (m_sName == "GUNNER_IGNITING" || m_sName == "GUNNER_WARY")
		{
			// 留めないケース。段階が、ケースの前提のとおりだったことを、先に見る
			if (m_sName == "GUNNER_IGNITING" && !high)
				return "the stage dropped before the end";

			if (m_sName == "GUNNER_WARY" && m_bGunnerSawHigh)
				return "the stage rose above wary although nothing raised it";

			if (m_bGunnerHeldSeen)
				return "a gunner was held in a vehicle that the mod must not hold";

			// 車内の人数ではなく、銃手の席で見る。留めない車両には、本体が、運転手を送っては降ろすので、
			// 終わりの時点に、別の兵士が車内にいることがある
			if (gunnerIn)
				return "the gunner stayed in a vehicle that the mod must not hold";

			return string.Empty;
		}

		if (m_sName == "GUNNER_ORDER_OUT" || m_sName == "GUNNER_OTHER_SENDER" || m_sName == "GUNNER_BURN_LATER")
		{
			if (!m_bGunnerHeldBeforeOrder)
				return "the gunner was not held alone when the second order was given";

			if (!high)
				return "the stage dropped before the end, so the release was not tested against a high stage";

			if (gunnerIn)
				return "the gunner stayed although ordered out, or although the vehicle started to burn";

			// 着火の後に降りた、という結果だけでは、本体が、火のダメージで降ろした場合と、見分けられない
			if (m_sName == "GUNNER_BURN_LATER" && release != "unusable")
				return "the gunner left the burning vehicle, but not because the mod released them";

			return string.Empty;
		}

		if (m_sName == "GUNNER_REPAIRED")
		{
			if (!m_bGunnerHeldBeforeOrder)
				return "the gunner was not held alone when the engine was repaired";

			if (!high)
				return "the stage dropped before the end";

			// 直って動ける車両は、本体が降ろさない。この Mod も、降ろさずに、留めた記録だけを消す
			if (!gunnerIn)
				return "the gunner left a vehicle that can move again";

			if (release != string.Empty)
				return "the mod told the gunner of a repaired vehicle to get out";

			if (m_bGunnerHeldEnd)
				return "the mod kept the record of a gunner whose vehicle can move again";

			return string.Empty;
		}

		if (IsSentOutByOther())
		{
			if (!m_bGunnerHeldBeforeOrder)
				return "the gunner was not held alone when the second order was given";

			if (high)
				return "the stage did not drop";

			if (gunnerIn)
				return "the gunner stayed although another sender ordered them out";

			// この Mod が降車を伝えていたら、伝えていない銃手を向かわせる経路を、通っていない
			if (release != string.Empty)
				return "the mod released the gunner itself, so the case did not test what it is about";

			// 銃手が来た、という結果だけでは、本体の隊形の移動で付いて行った場合と、見分けられない。
			// 向かわせなかったことを誤りにするのは、銃手が、分隊から離れたところにいるのを見た回だけ。
			// 別の出し元に降ろされた銃手は、自分で分隊のそばまで来ることがあり、そのとき、この Mod は向かわせない
			// (2026-12-06 に、専用サーバーで起きた。段階が下がった後、5秒おきに見て、分隊長から 2〜13 m)
			if (m_iGunnerRejoins == 0 && m_bGunnerOutFarLow)
				return "the mod did not send the gunner, ordered out by another sender and away from the squad, to the squad";

			if (toLeaderM < 0)
				return "nobody to measure the gunner's distance to";

			if (toLeaderM > GUNNER_REJOINED_M)
				return "the gunner, ordered out by another sender, did not come to the squad after the stage dropped";

			return string.Empty;
		}

		if (m_bGunnerLeftEarly)
			return "the gunner left while the stage was high";

		if (!m_bGunnerStayedAlone || !m_bGunnerHeldSeen)
			return "the gunner was never seen held alone while the stage was high";

		if (high)
			return "the stage did not drop";

		if (m_sName == "GUNNER_WAIT_NEAR")
		{
			// 前提が崩れた (分隊が、そばに留まらなかった) 場合を、この Mod の誤りと、分けて出す
			if (m_fGunnerWaitSquadM < 0 || m_fGunnerWaitSquadM >= SKM_VehicleGunnerHold.SQUAD_AWAY_M)
				return "the squad did not stay near the vehicle, so the case did not test what it is about";

			// 分隊が車両のそばにいる間は、段階が下がっても、銃座に残る
			if (!m_bGunnerWaitedLow)
				return "the gunner left although the squad stayed near the vehicle";

			// その後、分隊が移動を組み立てたら、本体が、銃手も降ろす。段階が低い間は、この Mod は、依頼を届ける。
			// 車内の人数ではなく、銃手の席で見る。段階が低い間、本体は、動けない車両に運転手を送っては降ろすので、
			// 終わりの時点に、別の兵士が車内にいることがある (2026-12-03 に、3回のうち1回で起きた)
			if (gunnerIn)
				return "the gunner stayed although the squad moved off while the stage was low";

			// 分隊が離れた後は、この Mod も、段階が低ければ銃手を降ろす (calm)。先に降ろすと、本体の依頼を届けたかを見られない。
			// どちらも正しい動きなので、calm は失敗にしない。もう1つの理由 unusable は、燃えかけた車両か、分隊の記録から外れた車両のとき。
			// 本体は、降車を終えたときにも車両を分隊の記録から外す (SCR_AIGetOutActivity.OnActionCompleted) ので、コードを読んだだけでは、
			// このケースで起きないとは言い切れない。車両の機能を有効にして流した少なくとも6回では、release は毎回空だった
			// (2026-12-09〜21、1.9.0.37)。出たら、その経路を調べるために、失敗にして目立たせる。
			// 終わりの値は、後の理由で上書きされるので、途中で出た理由をすべて見る
			if (WasReleasedOtherThan("calm"))
				return "the mod released the gunner for a reason other than calm (reasons=" + JoinReleases() + ")";

			if (WasReleasedFor("calm"))
				SKMT_Log.Line("UNTESTED,GUNNER_WAIT_NEAR,the mod released the gunner (reason=calm), so the squad's request was not exercised");

			return string.Empty;
		}

		// ケースを足して、ここまでの分岐を足し忘れると、下の、降りるケースの期待で判定されてしまう
		if (m_sName != "GUNNER_LEAVE" && m_sName != "GUNNER_LEADER_LEAVE" && m_sName != "GUNNER_LEAVE_SHORT")
			return "no judgement is written for this case";

		// GUNNER_LEAVE、GUNNER_LEADER_LEAVE、GUNNER_LEAVE_SHORT。
		// 車内の人数ではなく、銃手の席で見る。理由は、上の GUNNER_WAIT_NEAR と同じ
		if (gunnerIn)
			return "the gunner stayed after the stage dropped and the squad had moved away";

		if (release != "calm")
			return "the gunner left, but not because the mod released them after the stage dropped";

		if (m_iGunnerRejoins == 0)
			return "the mod did not send the released gunner to the squad";

		if (toLeaderM < 0)
			return "nobody to measure the gunner's distance to";

		if (toLeaderM > GUNNER_REJOINED_M)
			return "the gunner got out but did not come to the squad";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士が持っている行動と、その優先度。今の行動に * を付ける
	protected string DescribeActions(IEntity body)
	{
		if (!body)
			return "none";

		SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(AIControlComponent.Cast(body.FindComponent(AIControlComponent)).GetControlAIAgent());
		if (!soldier || !soldier.m_UtilityComponent)
			return "none";

		string text;
		array<ref AIActionBase> actions = {};
		soldier.m_UtilityComponent.GetActions(actions);
		foreach (AIActionBase action : actions)
		{
			if (!action)
				continue;

			// CustomEvaluate は、呼ぶだけで行動を終わらせるものがあるので、記録には使わない (SCR_AIProvideAmmoBehavior など)
			if (action == soldier.m_UtilityComponent.GetCurrentAction())
				text += "*";

			text += action.Type().ToString() + ":" + action.GetPriority().ToString() + " ";
		}

		return text;
	}
}
