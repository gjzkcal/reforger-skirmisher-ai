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
	static const ResourceName WP_DEFEND = "{93291E72AC23930F}Prefabs/AI/Waypoints/AIWaypoint_Defend.et";
	static const ResourceName WP_CYCLE = "{35BD6541CBB8AC08}Prefabs/AI/Waypoints/AIWaypoint_Cycle.et";

	static const ResourceName GROUP_USSR = "{30ED11AA4F0D41E5}Prefabs/Groups/OPFOR/Group_USSR_FireGroup.et";
	static const ResourceName WP_GETOUT = "{C40316EE26846CAB}Prefabs/AI/Waypoints/AIWaypoint_GetOut.et";
	static const ResourceName WP_GETIN = "{B049D4C74FBC0C4D}Prefabs/AI/Waypoints/AIWaypoint_GetInNearest.et";
	static const ResourceName VEHICLE_UNARMED = "{259EE7B78C51B624}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469.et";
	static const ResourceName VEHICLE_ARMED = "{0B4DEA8078B78A9B}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469_PKM.et";

	// 本体が「危険」と見る距離 (200 m。SCR_AIVehicleCombatActivity) の内側から、敵を車両へ歩かせる。
	// 立ち止まった敵を 80 m と 120 m に置いたときは、60秒たっても、互いに認識しないことが多かった (2026-11-30)
	static const float CONTACT_DISTANCE_M = 150;
	// 乗車のウェイポイントは、乗った後に 30秒留まってから終わる (AIWaypoint_GetInNearest の m_holdingTime)
	static const int BOARD_WAIT_MS = 45000;
	static const int CONTACT_WATCH_S = 90;
	// 敵の兵士が出そろうのを待ってから、歩かせる
	static const int ENEMY_MOVE_AT_S = 10;
	static const int CONTACT_STEP_S = 5;
	static const int FIRE_WATCH_S = 40;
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

	static const float MOVE_DISTANCE_M = 60;
	static const float MOVE_MIN_M = 15;
	// 銃手のケースを見る時間。交戦を保つ既定の時間 (60秒) より短くして、見ている間、段階が高いままにする
	static const int GUNNER_WATCH_S = 45;
	// 敵のいるケースを見る時間。敵は 150 m 先から歩いて来るので、撃ち合いが始まって、しばらく続くまでを見る
	static const int GUNNER_ENEMY_WATCH_S = 90;
	// 本体が、運転手のいない車両の銃手を、銃座から降ろす、はみ出しの角度 (SCR_AICombatComponent の
	// TURRET_TARGET_EXCESS_ANGLE_THRESHOLD_DEG。protected で読めないので写す。1.9.0.37、2026-12-06)
	static const float TURRET_EXCESS_LIMIT_DEG = 3;
	// 本体が銃座から降ろそうとしてから、銃座を出るまでに、降りる動作の数秒がかかる。その間に銃座を出ても、留め損ねとして数えない時間の上限。
	// 前の記録の時点で測るので、実際に除く幅は、記録の間隔 (5秒) の分だけ長い
	static const float GUNNER_DISMOUNT_GRACE_MS = 30000;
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
	static const int MOVE_WAIT_MS = 25000;

	protected static ref SKMT_Runner s_Instance;

	// 露呈の判定を、テスト用の書き換え (このファイルの末尾の SKM_Exposure と SKM_AlertEvents) から見るための値。
	// 判定の結果 (露呈したか) だけでは、分隊の知っている敵と、撃つ兵士が狙っている相手の、どちらの距離で決まったかを、見分けられない
	// 真の間、Mod には、分隊が敵を1人も知らないように見せる
	static bool s_bHideSquadEnemies;
	// 隠している間に、分隊の知っている敵までの距離が、引かれた回数
	static int s_iHiddenHits;
	// 分隊の知っている敵までの距離のうち、いちばん短いもの。敵を知っている状態で、引かれたことがなければ、負の値
	static float s_fSquadEnemyM = -1;
	// 兵士が攻撃の行動を選んだ処理の中か
	static bool s_bInSelection;
	// 行動を選んだ時点で、狙っている相手までの距離が、取れた回数
	static int s_iOwnAtSelection;
	// 狙っている相手までの距離から、実際にいちばん近い敵までの距離を引いた値の、最小。取れたことがなければ、とても大きい値
	static float s_fOwnMinusNearestM = float.MAX;
	// 狙っている相手までの距離が、実際にいちばん近い敵より、これ以上近ければ、別の点で測っている。
	// 正しく測っていても、最後に見た位置と、今の位置の差で、1〜8 m は近く出た (2026-12-04、5回)。
	// 撃つ兵士の位置で測る誤りなら、敵に気づく距離 (45〜70 m) だけ、近く出る
	static const float OWN_TARGET_SLACK_M = 20;

	protected ref array<string> m_aCases = {};
	protected int m_iIndex = -1;
	protected ref array<IEntity> m_aSpawned = {};
	protected SCR_AIGroup m_Group;
	protected vector m_vMoveStart;
	protected SCR_AIGroup m_EnemyGroup;
	protected IEntity m_Vehicle;
	protected int m_iBoarded;
	protected int m_iMinInVehicle;
	protected int m_iWatchedS;
	protected bool m_bEnemyHoldsFire;
	protected bool m_bSawEnemy;
	protected bool m_bPilotLeft;
	protected bool m_bShotEarlier;
	protected bool m_bOrderGetOut;
	protected bool m_bImmobile;
	protected bool m_bDriverWounded;
	protected string m_sGunnerCase;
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
	protected bool m_bGunnerEnemyKnown;
	// 敵のいるケースの回数は、5秒おきの記録の数で、秒数ではない
	// 撃ったかは、発砲ではなく、撃つ行動を選んでいたかで見る (SKM_SquadAlertSensors.IsFiringAction)。警戒の段階の「撃ち始めた」と、読み方をそろえる
	protected int m_iGunnerFiringInTurret;
	protected int m_iGunnerOutHigh;
	// 前の記録で、銃座にいて、生きている敵の全員に銃が向いていたのに、次の記録までに、銃座を離れていた回数。
	// 本体が降ろすのは、銃が向かない相手がいるとき。向く相手しかいないのに出たら、本体の降ろし方では説明できない
	protected int m_iGunnerLeftInArc;
	protected string m_sGunnerPrevSeat;
	protected float m_fGunnerPrevExcess;
	// 前の記録の、ワールドの時刻 (ミリ秒)。銃座を出た時刻は、前の記録と今の記録の間のどこかで、分からない
	protected float m_fGunnerPrevSampleMs;
	// 敵を出した位置の、はみ出しの角度。前のケースで、銃が向く位置に出せたか (準備が効いたか) を見る
	protected float m_fGunnerSiteExcess;
	// 本体が、銃が向かないとして、銃手に、銃座から降りる行動を積んだ回数 (SCR_AICombatComponent.TryAddDismountTurretActions)
	protected int m_iGunnerTurretDismounts;
	// 本体が、銃座から銃手を降ろそうとした、ワールドの時刻 (ミリ秒)。なければ -1
	protected float m_fGunnerDismountAskedMs;
	// 留め損ねを見る機会があった記録の数。敵が近づくと、銃の上下の限界で、範囲の外になりうるので、機会があったかを確かめる
	protected int m_iGunnerInArcInTurret;
	// 敵に撃たせるので、最初の記録の前に、銃手が倒れることがある。そのときは、留めたかを見られない
	protected bool m_bGunnerSeenOk;
	// この Mod が、銃手に降車を伝えたか。伝えた後は、留めるのをやめているので、いつ銃座を出ても、留め損ねではない
	protected bool m_bGunnerReleaseSent;
	// 撃つ行動の記録がなかった回のうち、最後まで動ける銃手が銃座にいた回 (#34 の症状) と、途中で倒されたか、銃座を出た回を分ける
	protected bool m_bGunnerOkInTurretLast;
	// 終わりの行 (GUNNERENEMYEND) の後も、片付けまでは、ケースの名前が残り、本体からの通知が届く。
	// 回数は終わりの行でまとめて出すので、その後の通知は、数えず、行にも出さない (出すと、回数と行の数が合わない)
	protected bool m_bGunnerEnemyEnded;
	protected int m_iGunnerTargetChanges;
	protected int m_iGunnerOtherSeat;
	// 分隊から、このケースの兵士へ送られた依頼。種類、出し元、相手ごとの回数
	protected ref map<string, int> m_mGunnerMsgs = new map<string, int>();
	// 銃手が座っている銃座。敵の位置に、銃が向くかを読む
	protected TurretComponent m_GunnerTurret;
	protected ref array<IEntity> m_aSightTrees = {};
	protected float m_fGunnerWaitSquadM;
	protected SCR_EBurningState m_eGunnerFire;
	protected float m_fGunnerRidersMovedM;
	protected AIAgent m_GunnerAgent;
	protected ref array<AIAgent> m_aGunnerRiders = {};
	protected SCR_AIGroup m_ThirdGroup;
	protected string m_sStageCase;
	protected int m_iStageLimitS;
	protected bool m_bStageWentAboveWary;
	protected ref array<int> m_aSavedHoldMs = {};
	protected ref array<string> m_aStageHistory = {};
	protected ref array<float> m_aStageTimesMs = {};
	protected ref array<SKM_EAlertReason> m_aStageReceived = {};
	protected bool m_bSharePrepared;
	protected vector m_vShareTarget;
	protected AIWaypoint m_ShareWp;
	protected bool m_bShareWpKept;
	protected vector m_vPatrolA;
	protected vector m_vPatrolB;
	protected bool m_bPatrolReachedA;
	protected bool m_bPatrolReachedB;
	protected string m_sVoiceCase;
	protected int m_iVoiceLimitS;
	protected bool m_bVoicePrepared;
	protected bool m_bVoiceBypassUnexposed;
	protected bool m_bVoiceBypassExposed;
	protected bool m_bVoiceExposed;
	protected bool m_bVoiceSawExposed;
	protected bool m_bVoiceSawUnexposed;
	protected SKM_EExposeReason m_eVoiceFirstReason;
	protected SKM_EExposeReason m_eVoiceLastReason;
	protected float m_fVoiceMovedM;
	protected float m_fVoiceUnexposedAtM;
	protected int m_iVoiceSpoken;
	protected int m_iVoiceSilenced;
	protected int m_iVoiceSettledAtS;
	protected bool m_bVoiceGroupLost;
	protected float m_fVoiceFiringEnemyM;
	protected int m_iVoiceSpokenAtExposed;
	protected bool m_bVoiceSawActive;
	protected bool m_bVoiceSawHiding;
	protected int m_iRangeSmall;
	protected int m_iRangeHeavy;
	protected int m_iRangeWrong;
	protected ref array<float> m_aSavedExposeM = {};
	protected SCR_EBurningState m_eFireState;
	protected vector m_vVehicleStart;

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
		else if (name.StartsWith("STAGE_"))
			CaseStage(name);
		else if (name.StartsWith("VOICE_") || name.StartsWith("EXPOSE_"))
			CaseVoice(name);
		else if (name == "VEHICLE_UNARMED")
			CaseVehicle(VEHICLE_UNARMED);
		else if (name == "VEHICLE_ARMED")
			CaseVehicle(VEHICLE_ARMED);
		else if (name == "VEHICLE_SMOKE")
			CaseVehicle(VEHICLE_UNARMED, false, SCR_EBurningState.SMOKING_LIGHT);
		else if (name == "VEHICLE_HEAVYSMOKE")
			CaseVehicle(VEHICLE_UNARMED, false, SCR_EBurningState.SMOKING_HEAVY);
		else if (name == "VEHICLE_IGNITING")
			CaseVehicle(VEHICLE_UNARMED, false, SCR_EBurningState.SMOKING_IGNITING);
		else if (name == "VEHICLE_UNARMED_UNSHOT")
			CaseVehicle(VEHICLE_UNARMED, true);
		else if (name == "VEHICLE_GETOUT")
		{
			m_bOrderGetOut = true;
			CaseVehicle(VEHICLE_UNARMED, false, SCR_EBurningState.SMOKING_LIGHT);
		}
		else if (name == "VEHICLE_DRIVER_WOUNDED")
		{
			m_bDriverWounded = true;
			CaseVehicle(VEHICLE_UNARMED, true);
		}
		else if (name == "VEHICLE_IMMOBILE_UNSHOT")
		{
			m_bImmobile = true;
			CaseVehicle(VEHICLE_UNARMED, true);
		}
		else if (name == "VEHICLE_SHOT_EARLIER")
			CaseVehicle(VEHICLE_UNARMED, true, SCR_EBurningState.NONE, true);
		else if (name == "VEHICLE_ARMED_UNSHOT")
			CaseVehicle(VEHICLE_ARMED, true);
		else if (IsGunnerCaseName(name))
		{
			m_sGunnerCase = name;
			CaseVehicle(VEHICLE_ARMED);
		}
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
		DeleteSoldiers(m_Group);
		DeleteSoldiers(m_EnemyGroup);
		DeleteSoldiers(m_ThirdGroup);
		m_ThirdGroup = null;
		RestoreHoldTimes();
		RestoreExposeRanges();
		s_bHideSquadEnemies = false;
		s_iHiddenHits = 0;
		s_fSquadEnemyM = -1;
		s_bInSelection = false;
		s_iOwnAtSelection = 0;
		s_fOwnMinusNearestM = float.MAX;
		// 戦闘の場所の記録は、分隊が消えても残る。残すと、後のケースの分隊が、目的地の近くの記録に反応する
		SKM_FightSites.Clear();

		foreach (IEntity e : m_aSpawned)
		{
			if (e)
				SCR_EntityHelper.DeleteEntityAndChildren(e);
		}

		m_aSpawned.Clear();
		m_Group = null;
		m_EnemyGroup = null;
		m_Vehicle = null;
		m_bOrderGetOut = false;
		m_sGunnerCase = string.Empty;
		m_GunnerAgent = null;
		m_aGunnerRiders.Clear();
		m_bImmobile = false;
		m_bDriverWounded = false;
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
	protected bool FindLandPoint(vector start, float distance, out vector point)
	{
		// 東西南北に、ぴったりは置かない。本体の制圧射撃の処理 (SCR_AISuppressionVolumeBox.GetOutsideEdgePos) が、
		// 相手への向きの z が 0 のときに、ゼロ除算の例外を出す。診断版のサーバーは、そこで止まったままになる
		// (1.9.0.37、2026-11-30。敵を真東の 40 m に置いて踏んだ)
		array<vector> dirs = {Vector(0.8, 0, 0.6), Vector(-0.8, 0, -0.6), Vector(-0.6, 0, 0.8), Vector(0.6, 0, -0.8)};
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
		vector target;
		AIWaypoint wp;
		if (FindLandPoint(m_vMoveStart, MOVE_DISTANCE_M, target))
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

		GetGame().GetCallqueue().CallLater(StartBoarding, 6000);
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
		GetGame().GetCallqueue().CallLater(StartContact, BOARD_WAIT_MS);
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

		if (m_sGunnerCase != string.Empty)
		{
			StartGunner();
			return;
		}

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
		SCR_AIGroupUtilityComponent enemyUtility = SCR_AIGroupUtilityComponent.Cast(m_EnemyGroup.FindComponent(SCR_AIGroupUtilityComponent));
		if (m_bEnemyHoldsFire && enemyUtility)
			enemyUtility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);

		GetGame().GetCallqueue().CallLater(WatchContact, CONTACT_STEP_S * 1000);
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
		if (m_sGunnerCase == "GUNNER_LEADER" || m_sGunnerCase == "GUNNER_LEADER_LEAVE")
		{
			m_Group.SetNewLeader(m_GunnerAgent);
			if (m_Group.GetLeaderAgent() != m_GunnerAgent)
			{
				Fail("the gunner did not become the leader");
				return;
			}
		}

		m_eGunnerFire = SCR_EBurningState.NONE;
		if (m_sGunnerCase == "GUNNER_SMOKE")
			m_eGunnerFire = SCR_EBurningState.SMOKING_LIGHT;
		else if (m_sGunnerCase == "GUNNER_HEAVYSMOKE")
			m_eGunnerFire = SCR_EBurningState.SMOKING_HEAVY;
		else if (m_sGunnerCase == "GUNNER_IGNITING")
			m_eGunnerFire = SCR_EBurningState.SMOKING_IGNITING;

		if (m_eGunnerFire != SCR_EBurningState.NONE && !SetHullFire(m_eGunnerFire))
			return;

		SCR_AIGroupUtilityComponent utility = SCR_AIGroupUtilityComponent.Cast(m_Group.FindComponent(SCR_AIGroupUtilityComponent));
		if (!utility)
		{
			Fail("no utility");
			return;
		}

		m_iGunnerLimitS = GUNNER_WATCH_S;
		// 段階が下がるのを待つケースでは、保つ時間を縮める。交戦と接敵間近を合わせた時間の後に、警戒に下がる
		if (m_sGunnerCase == "GUNNER_LEAVE" || m_sGunnerCase == "GUNNER_LEADER_LEAVE" || m_sGunnerCase == "GUNNER_LEAVE_SHORT" || m_sGunnerCase == "GUNNER_OUT_REJOIN" || m_sGunnerCase == "GUNNER_WAIT_NEAR")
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
		if (m_sGunnerCase == "GUNNER_STAY_NEAR")
			startStage = SKM_EAlertStage.CONTACT_NEAR;
		else if (m_sGunnerCase == "GUNNER_WARY")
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
		if (m_sGunnerCase == "GUNNER_WAIT_NEAR")
		{
			distance = GUNNER_NEAR_MOVE_M;
			radius = GUNNER_NEAR_RADIUS_M;
		}
		else if (m_sGunnerCase == "GUNNER_LEAVE_SHORT")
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
		if (m_sGunnerCase == "GUNNER_OUT_REJOIN")
			m_iGunnerOrderAtS = GUNNER_SHORT_ENGAGED_S;

		if (!OrderGunnerSquad(false, distance, radius))
			return;

		if (IsGunnerEnemyCase())
		{
			m_bGunnerEnemyKnown = false;
			m_iGunnerFiringInTurret = 0;
			m_iGunnerOutHigh = 0;
			m_iGunnerLeftInArc = 0;
			m_sGunnerPrevSeat = string.Empty;
			m_fGunnerPrevExcess = -1;
			m_fGunnerPrevSampleMs = -1;
			m_fGunnerSiteExcess = -1;
			m_iGunnerTurretDismounts = 0;
			m_fGunnerDismountAskedMs = -1;
			m_iGunnerInArcInTurret = 0;
			m_bGunnerSeenOk = false;
			m_bGunnerReleaseSent = false;
			m_bGunnerOkInTurretLast = false;
			m_bGunnerEnemyEnded = false;
			m_iGunnerTargetChanges = 0;
			m_iGunnerOtherSeat = 0;
			m_mGunnerMsgs.Clear();
			m_iGunnerLimitS = GUNNER_ENEMY_WATCH_S;
			if (!SpawnGunnerEnemy())
				return;

			// 最初の記録 (5秒目) の前に銃座を出た回も見るため、出した時点の席と、出した位置の角度を、前の記録とする。
			// 分隊が動き出すときの降車の依頼は、この間に届く
			m_sGunnerPrevSeat = SeatOf(m_GunnerAgent);
			m_fGunnerPrevExcess = m_fGunnerSiteExcess;
			m_fGunnerPrevSampleMs = GetGame().GetWorld().GetWorldTime();
			GetGame().GetCallqueue().CallLater(WatchGunnerEnemy, CONTACT_STEP_S * 1000);
			return;
		}

		GetGame().GetCallqueue().CallLater(WatchGunner, CONTACT_STEP_S * 1000);
	}

	//------------------------------------------------------------------------------------------------
	// 名前を || でつないだ1つの式にすると、18個目で、コンパイルが「Formula too complex」で止まった (1.9.0.37、2026-12-06)
	protected bool IsGunnerCaseName(string name)
	{
		array<string> names = {"GUNNER_STAY", "GUNNER_LEADER", "GUNNER_STAY_NEAR", "GUNNER_SMOKE", "GUNNER_HEAVYSMOKE", "GUNNER_IGNITING", "GUNNER_BURN_LATER", "GUNNER_LEAVE", "GUNNER_LEADER_LEAVE", "GUNNER_LEAVE_SHORT", "GUNNER_REPAIRED", "GUNNER_OUT_REJOIN", "GUNNER_WAIT_NEAR", "GUNNER_WARY", "GUNNER_ORDER_OUT", "GUNNER_OTHER_SENDER", "GUNNER_ENEMY_FRONT", "GUNNER_ENEMY_REAR"};
		return names.Contains(name);
	}

	//------------------------------------------------------------------------------------------------
	//! はみ出しの角度が、本体が銃座から降ろさない範囲か。負の値は、読めなかったことを表す
	protected bool IsInArc(float excessDeg)
	{
		return excessDeg >= 0 && excessDeg <= TURRET_EXCESS_LIMIT_DEG;
	}

	//------------------------------------------------------------------------------------------------
	//! 生きている敵の兵士の全員のうち、銃の向けられる範囲から、いちばんはみ出している者の、はみ出しの角度 (度)。
	//! 本体は、銃手が知っている、いちばん近い相手で決める。テストからは、銃手がどの相手を知っているかを読めないので、
	//! 全員を見る。全員が範囲の内なら、本体がどの相手を選んでも、範囲の内になる。読めなければ -1
	protected float MaxEnemyExcessDeg()
	{
		if (!m_GunnerTurret || !m_EnemyGroup)
			return -1;

		float maxExcess = -1;
		array<AIAgent> agents = {};
		m_EnemyGroup.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			IEntity soldier = agent.GetControlledEntity();
			if (!soldier || !SCR_AIDamageHandling.IsAlive(soldier))
				continue;

			float excess = m_GunnerTurret.GetAimingAngleExcess(soldier.GetOrigin() + Vector(0, 1, 0)).Length();
			if (excess > maxExcess)
				maxExcess = excess;
		}

		return maxExcess;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsGunnerEnemyCase()
	{
		return m_sGunnerCase == "GUNNER_ENEMY_FRONT" || m_sGunnerCase == "GUNNER_ENEMY_REAR";
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsGunnerEnemyWatching()
	{
		return IsGunnerEnemyCase() && !m_bGunnerEnemyEnded;
	}

	//------------------------------------------------------------------------------------------------
	//! 敵の分隊を、車両の向きから見て、決まった側に出す。前のケースは、左前 30度。後ろのケースは、左後ろ 150度。
	//! 本体は、運転手のいない車両の銃手を、敵が、銃の向けられる範囲の外にいると、銃座から降ろす
	//! (SCR_AICombatComponent.EvaluateDismountTurret。1.9.0.37、2026-12-06 に読んで確かめた)。銃の向く側と、向かない側の、両方を見る。
	//! 降りた兵士は、右前へ進む (FindLandPoint が最初に選ぶ向き) ので、どちらも、その反対の、左の側にする。
	//! 敵は、撃ってよい。少し後に、車両へ歩かせる (WatchGunnerEnemy)
	protected bool SpawnGunnerEnemy()
	{
		m_GunnerTurret = null;
		ChimeraCharacter gunnerChar = ChimeraCharacter.Cast(m_GunnerAgent.GetControlledEntity());
		if (gunnerChar && gunnerChar.GetCompartmentAccessComponent() && gunnerChar.GetCompartmentAccessComponent().GetCompartment())
		{
			IEntity turretEntity = gunnerChar.GetCompartmentAccessComponent().GetCompartment().GetOwner();
			TurretControllerComponent controller = TurretControllerComponent.Cast(turretEntity.FindComponent(TurretControllerComponent));
			if (controller)
				m_GunnerTurret = controller.GetTurretComponent();
		}

		if (!m_GunnerTurret)
		{
			Fail("no turret component for the gunner's seat");
			return false;
		}

		float angleDeg = -30;
		if (m_sGunnerCase == "GUNNER_ENEMY_REAR")
			angleDeg = -150;

		vector forward = m_Vehicle.GetTransformAxis(2);
		vector right = m_Vehicle.GetTransformAxis(0);
		vector dir = forward * Math.Cos(angleDeg * Math.DEG2RAD) + right * Math.Sin(angleDeg * Math.DEG2RAD);
		dir[1] = 0;
		dir.Normalize();
		float distance = ContactDistanceM();
		vector enemyPos = m_vVehicleStart + dir * distance;
		enemyPos[1] = GetGame().GetWorld().GetSurfaceY(enemyPos[0], enemyPos[2]);
		// 準備が効いたか。前のケースは、銃が向く位置、後ろのケースは、向かない位置に、敵を出せているか
		float excess = m_GunnerTurret.GetAimingAngleExcess(enemyPos + Vector(0, 1, 0)).Length();
		m_fGunnerSiteExcess = excess;
		SKMT_Log.Line(string.Format("GUNNERENEMYSITE,case=%1,vehicleYaw=%2,enemyDir=<%3,%4>,distance=%5,excessDeg=%6", m_sGunnerCase, Math.Round(m_Vehicle.GetYawPitchRoll()[0]), dir[0], dir[2], distance, excess));
		// 向きを決めて出すので、FindLandPoint のように、陸を探して向きを変えられない。海の上に当たるのは、場所の都合で、Mod の誤りではない
		if (!IsOnLand(enemyPos))
		{
			SKMT_Log.Line("UNTESTED," + m_sGunnerCase + ",the enemy site is not on land");
			Finish();
			return false;
		}

		m_EnemyGroup = SCR_AIGroup.Cast(SpawnAt(GROUP_US, enemyPos));
		if (!m_EnemyGroup)
		{
			Fail("no enemy group");
			return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 敵のいるケースの見張り。撃ち合いの結果 (誰が、いつ倒れるか) は、回ごとに違うので、銃手の席、行動、届いた依頼を控える
	protected void WatchGunnerEnemy()
	{
		m_iWatchedS += CONTACT_STEP_S;
		// 全員が倒れると、分隊のエンティティが消える。交戦の結果であって、テストの失敗ではない (JudgeGunnerEnemy は UNTESTED にする)
		if (!m_Group || !m_Vehicle)
		{
			EndGunnerEnemy(null, "squad or vehicle gone");
			return;
		}

		SCR_AIGroupUtilityComponent utility = SCR_AIGroupUtilityComponent.Cast(m_Group.FindComponent(SCR_AIGroupUtilityComponent));
		if (!utility)
		{
			Fail("no utility");
			return;
		}

		KeepAwake(m_Group);
		// 敵の兵士は、分隊を出してから少し後に出そろうので、毎回かける
		KeepAwake(m_EnemyGroup);
		if (m_iWatchedS == ENEMY_MOVE_AT_S)
			SendEnemyTo(m_vVehicleStart);

		SKM_EAlertStage stage = utility.SKM_GetState().GetStage();
		bool high = stage >= SKM_EAlertStage.CONTACT_NEAR;
		bool held = utility.SKM_GetGunnerHold().HasHeld();
		bool burning = SKM_VehicleFire.IsAboutToBurn(m_Vehicle);

		string life = "gone";
		IEntity gunner;
		if (m_GunnerAgent)
			gunner = m_GunnerAgent.GetControlledEntity();

		if (gunner && !SCR_AIDamageHandling.IsAlive(gunner))
			life = "dead";
		else if (gunner && !SCR_AIDamageHandling.IsConscious(gunner))
			life = "down";
		else if (gunner)
			life = "ok";

		string seat = SeatOf(m_GunnerAgent);
		if (seat == string.Empty)
			seat = "out";

		string action = "none";
		bool firing;
		bool getOutQueued;
		SCR_ChimeraAIAgent chimera = SCR_ChimeraAIAgent.Cast(m_GunnerAgent);
		if (chimera && chimera.m_UtilityComponent)
		{
			AIActionBase current = chimera.m_UtilityComponent.GetCurrentAction();
			if (current)
				action = current.Type().ToString();

			firing = SKM_SquadAlertSensors.IsFiringAction(current);
			getOutQueued = chimera.m_UtilityComponent.FindActionOfType(SCR_AIGetOutVehicle) != null;
		}

		bool knows = KnowsEnemy(m_Group);
		int enemies;
		if (m_EnemyGroup)
			enemies = m_EnemyGroup.GetAgentsCount();

		float enemyM = NearestEnemySoldierM(m_vVehicleStart);
		if (enemyM == float.MAX)
			enemyM = -1;

		// 敵の兵士は、分隊を出してから6秒ほどで出そろう。そろう前は、まだ出ていない兵士を、出した位置にいるとして見る。
		// この間を判定から外すと、分隊が動き出すときの降車の依頼 (留め損ねが、いちばん起きやすい場面) を見られない
		float excess = MaxEnemyExcessDeg();
		if (m_iWatchedS < ENEMY_MOVE_AT_S)
			excess = Math.Max(excess, m_fGunnerSiteExcess);

		if (knows)
			m_bGunnerEnemyKnown = true;

		if (held)
			m_bGunnerHeldSeen = true;

		if (life == "ok")
			m_bGunnerSeenOk = true;

		if (life == "ok" && seat == "turret" && firing)
			m_iGunnerFiringInTurret++;

		m_bGunnerOkInTurretLast = life == "ok" && seat == "turret";

		// 留めるはずの間 (段階が高く、車両が燃えかけていない) に、動ける銃手が、銃座にいなかった記録
		if (life == "ok" && high && !burning && seat == "out")
			m_iGunnerOutHigh++;

		// 本体は、狙う相手がいないと、脅威の方角や、最後に見た位置でも降ろすので、敵の今の位置だけでは、本体の降ろし方を除ききれない。
		// 本体が銃座から降ろす処理を通った回は、数えない。この Mod が降車を伝えた後の退出は、いつでも数えない
		// 降りる動作が、ほかの行動に待たされて遅れることがあるので、時間で区切らず、銃座を出たのを見た時点で、降ろそうとした記録を使い切る。
		// 上限は、出なかった後の、別の退出まで除かないため。記録は5秒おきなので、時刻は、ワールドの時刻で控えて比べる。
		// 出た時刻は、前の記録より後としか分からないので、前の記録の時点で上限の内なら、上限の内に出た見込みがあるとして、数えない
		// 銃座から、車外へ出た回だけでなく、別の席へ移った回も、銃座を離れたとして見る
		float now = GetGame().GetWorld().GetWorldTime();
		bool leftTurret = m_sGunnerPrevSeat == "turret" && seat != "turret";
		bool dismountAsked = m_fGunnerDismountAskedMs >= 0 && m_fGunnerPrevSampleMs - m_fGunnerDismountAskedMs <= GUNNER_DISMOUNT_GRACE_MS;
		if (leftTurret)
			m_fGunnerDismountAskedMs = -1;

		if (life == "ok" && high && !burning && seat == "turret" && IsInArc(excess))
			m_iGunnerInArcInTurret++;

		// 撃たれて壊れた車両からは、本体が乗員を降ろす。撃ち合いの結果なので、留め損ねとして数えない
		SCR_DamageManagerComponent vehicleDamage = SCR_DamageManagerComponent.GetDamageManager(m_Vehicle);
		bool wrecked;
		if (vehicleDamage)
			wrecked = vehicleDamage.GetState() == EDamageState.DESTROYED;
		if (life == "ok" && high && !burning && !wrecked && !dismountAsked && !m_bGunnerReleaseSent && leftTurret && IsInArc(m_fGunnerPrevExcess) && IsInArc(excess))
			m_iGunnerLeftInArc++;

		m_sGunnerPrevSeat = seat;
		m_fGunnerPrevExcess = excess;
		m_fGunnerPrevSampleMs = now;

		if (life == "ok" && (seat == "pilot" || seat == "cargo"))
			m_iGunnerOtherSeat++;

		string line = string.Format("GUNNERENEMY,t=%1,stage=%2,gunner=%3,seat=%4,action=%5,firing=%6,getOutQueued=%7,held=%8,knows=%9", m_iWatchedS, typename.EnumToString(SKM_EAlertStage, stage), life, seat, action, firing, getOutQueued, held, knows);
		SKMT_Log.Line(line + string.Format(",enemies=%1,enemyM=%2,excessDeg=%3,agents=%4,burning=%5,seats=%6", enemies, Math.Round(enemyM), Math.Round(excess), m_Group.GetAgentsCount(), burning, DescribeSeats()));

		string activity = "none";
		if (utility.GetCurrentAction())
			activity = utility.GetCurrentAction().Type().ToString();

		SKMT_Log.Line(string.Format("GUNNERACT,t=%1,activity=%2", m_iWatchedS, activity));
		if (chimera)
			SKMT_Log.Line(string.Format("GUNNERTARGET,t=%1,%2", m_iWatchedS, DescribeGunnerTargets(chimera)));

		ChimeraCharacter gunnerChar = ChimeraCharacter.Cast(gunner);
		// 倒れた銃手も、席には残るので、動ける間だけ出す。倒れた後の目と知覚の値は、見直せるかの手がかりにならない
		if (gunnerChar && life == "ok" && seat == "turret")
			SKMT_Log.Line(string.Format("GUNNERSIGHT,t=%1,%2", m_iWatchedS, DescribeGunnerSight(gunnerChar)));

		if (m_iWatchedS < m_iGunnerLimitS)
		{
			GetGame().GetCallqueue().CallLater(WatchGunnerEnemy, CONTACT_STEP_S * 1000);
			return;
		}

		EndGunnerEnemy(utility, string.Empty);
	}

	//------------------------------------------------------------------------------------------------
	protected void EndGunnerEnemy(SCR_AIGroupUtilityComponent utility, string endedEarly)
	{
		m_bGunnerEnemyEnded = true;
		bool modOn = SKM_Settings.Get().m_bVehicle;
		string release = string.Empty;
		if (utility)
			release = utility.SKM_GetGunnerHold().GetLastReleaseReason();

		SKMT_Log.Line(string.Format("GUNNERENEMYEND,vehicleOn=%1,endedAt=%2,early=%3,knewEnemy=%4,heldSeen=%5,firingInTurret=%6,outHigh=%7,otherSeat=%8,release=%9", modOn, m_iWatchedS, endedEarly, m_bGunnerEnemyKnown, m_bGunnerHeldSeen, m_iGunnerFiringInTurret, m_iGunnerOutHigh, m_iGunnerOtherSeat, release) + string.Format(",leftInArc=%1,turretDismounts=%2,inArcInTurret=%3,targetChanges=%4", m_iGunnerLeftInArc, m_iGunnerTurretDismounts, m_iGunnerInArcInTurret, m_iGunnerTargetChanges));
		foreach (string key, int count : m_mGunnerMsgs)
		{
			SKMT_Log.Line(string.Format("GUNNERMSGS,%1,count=%2", key, count));
		}

		string failure = JudgeGunnerEnemy(modOn, endedEarly, release);
		if (failure != string.Empty)
			Fail(failure);
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	//! 判定するのは、この Mod が有効で、銃が向く側に敵を出したケースだけ。銃が向かない側の敵で、銃手が降りて戦うのは、
	//! 本体の動き (EvaluateDismountTurret) で、値を出すだけにする。撃ったかは、撃ち合いの結果なので、判定に使わず、
	//! 見られなかった回を UNTESTED で示す
	protected string JudgeGunnerEnemy(bool modOn, string endedEarly, string release)
	{
		if (!modOn || m_sGunnerCase != "GUNNER_ENEMY_FRONT")
			return string.Empty;

		// 銃が向かない位置に出た敵には、本体が銃手を降ろすので、留めたかも、銃座を出たかも、この回では誤りと言えない
		if (!IsInArc(m_fGunnerSiteExcess))
		{
			SKMT_Log.Line(string.Format("UNTESTED,GUNNER_ENEMY_FRONT,the enemy was not placed within the gun's arc (excessDeg=%1)", m_fGunnerSiteExcess));
			return string.Empty;
		}

		// 敵を知る前でも、終わりが早まった回でも、留めた記録を見る前でも、銃が向く間に出たことは、誤りとして見る
		if (m_iGunnerLeftInArc > 0)
			return "the held gunner left the turret while the enemy was within the gun's arc";

		// 留めた記録は、5秒おきの見張りでだけ控えるので、最初の記録の前に終わった回は、留めたかを見られていない
		if (!m_bGunnerHeldSeen)
		{
			if (endedEarly != string.Empty)
			{
				SKMT_Log.Line("UNTESTED,GUNNER_ENEMY_FRONT,the case ended early before the hold was seen: " + endedEarly);
				return string.Empty;
			}

			if (!m_bGunnerSeenOk)
			{
				SKMT_Log.Line("UNTESTED,GUNNER_ENEMY_FRONT,the gunner was never seen able to act");
				return string.Empty;
			}

			return "the mod did not hold the gunner";
		}

		// この Mod が自分で降ろした後の退出は、留め損ねとして数えていない。前のケースは車両を燃やさないので、降ろすことは想定していない。
		// 降ろす理由 unusable には、撃たれた車両が分隊の記録から外れた場合も入り、撃ち合いの結果に左右されるので、失敗にはしない
		if (release != string.Empty)
		{
			SKMT_Log.Line("UNTESTED,GUNNER_ENEMY_FRONT,the mod released the gunner during the case (reason=" + release + ")");
			return string.Empty;
		}

		if (endedEarly != string.Empty)
		{
			SKMT_Log.Line("UNTESTED,GUNNER_ENEMY_FRONT,the case ended early: " + endedEarly);
			return string.Empty;
		}

		if (!m_bGunnerEnemyKnown)
		{
			SKMT_Log.Line("UNTESTED,GUNNER_ENEMY_FRONT,the squad never knew the enemy");
			return string.Empty;
		}

		if (m_iGunnerInArcInTurret == 0)
		{
			SKMT_Log.Line("UNTESTED,GUNNER_ENEMY_FRONT,the gunner was never seen in the turret while all enemies were within the gun's arc");
			return string.Empty;
		}

		if (m_iGunnerFiringInTurret == 0 && m_bGunnerOkInTurretLast)
			SKMT_Log.Line("UNTESTED,GUNNER_ENEMY_FRONT,the gunner was alive in the turret at the last check but was never seen choosing a firing action");
		else if (m_iGunnerFiringInTurret == 0)
			SKMT_Log.Line("UNTESTED,GUNNER_ENEMY_FRONT,the gunner was down or out of the turret at the last check and no firing action was seen");

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! 銃手が、敵をどう知っているか。分隊が敵を知っていても (knows=1)、降りた仲間の知覚や、聞いた銃声からのことがあり、
	//! 銃手が撃てる目標を持っているとは限らない。本体は、銃手が目標を選んだときにだけ、攻撃の行動を作る
	//! (SCR_AITargetReaction_SelectedTargetChanged、1.9.0.37、2026-12-07 に読んで確かめた)
	protected string DescribeGunnerTargets(SCR_ChimeraAIAgent chimera)
	{
		SCR_AIUtilityComponent utility = chimera.m_UtilityComponent;
		if (!utility || !utility.m_CombatComponent || !utility.m_PerceptionComponent || !utility.m_ThreatSystem)
			return "unreadable";

		string selected = "none";
		BaseTarget target = utility.m_CombatComponent.GetCurrentTarget();
		if (target)
			selected = string.Format("%1/seen=%2/m=%3", typename.EnumToString(ETargetCategory, target.GetTargetCategory()), Math.Round(target.GetTimeSinceSeen()), Math.Round(target.GetDistance()));

		PerceptionComponent perception = utility.m_PerceptionComponent;
		string closestEnemy = "none";
		BaseTarget closest = perception.GetClosestTarget(ETargetCategory.ENEMY, 1000000, 1000000);
		if (closest)
			closestEnemy = string.Format("seen=%1/m=%2", Math.Round(closest.GetTimeSinceSeen()), Math.Round(closest.GetDistance()));

		SCR_AIThreatSystem threat = utility.m_ThreatSystem;
		string line = string.Format("selected=%1,detected=%2,enemy=%3,closestEnemy=%4", selected, perception.GetTargetCount(ETargetCategory.DETECTED), perception.GetTargetCount(ETargetCategory.ENEMY), closestEnemy);
		return line + string.Format(",threat=%1/%2,attackQueued=%3,lod=%4", typename.EnumToString(EAIThreatState, threat.GetState()), threat.GetThreatMeasure(), utility.FindActionOfInheritedType(SCR_AIAttackBehavior) != null, chimera.GetLOD());
	}

	//------------------------------------------------------------------------------------------------
	//! 銃手が、知っている敵を見直せない理由が、銃座の向きか、間を遮る物か、植生か、敵の姿勢かを見分けるための値。
	//! 銃座の向きは、いちばん近い敵の方角との、水平のずれ (度)。敵の兵士ごとに、銃手の目から敵の目までの見通しを、
	//! 地形だけ (TraceFlags.WORLD。地形だけを見ると推測。確かめていない) と、物も含めた場合の2つで出す (1 なら遮る物がない)。本体が制圧射撃の先を見通せるかを確かめる
	//! トレースと、同じ層とフラグにした (SCR_AIUpdateTargetSuppressionData、1.9.0.37、2026-12-08 に読んで確かめた)。知覚の「見えるか」は、エンジン側で決まる。
	//! ほかの敵の兵士は除いていないので、敵が並ぶと、奥の兵士の値は、手前の兵士の体で 1 未満になることがある。
	//! 本体の知覚が、草や茂みをどう扱うかは、エンジン側で見ていないので、この見通しが 1 でも、見えるとは限らない
	protected string DescribeGunnerSight(ChimeraCharacter gunnerChar)
	{
		if (!m_EnemyGroup || !m_GunnerTurret)
			return "unreadable";

		vector eye = gunnerChar.EyePosition();
		array<IEntity> exclude = {gunnerChar};
		IEntity parent = gunnerChar.GetParent();
		while (parent)
		{
			exclude.Insert(parent);
			parent = parent.GetParent();
		}

		PerceptionComponent perception = PerceptionComponent.Cast(gunnerChar.FindComponent(PerceptionComponent));
		string soldiers;
		float nearestM = float.MAX;
		vector nearestEye;
		array<AIAgent> agents = {};
		m_EnemyGroup.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			ChimeraCharacter soldier = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (!soldier || !SCR_AIDamageHandling.IsAlive(soldier))
				continue;

			vector soldierEye = soldier.EyePosition();
			float distance = vector.Distance(eye, soldierEye);
			if (distance < nearestM)
			{
				nearestM = distance;
				nearestEye = soldierEye;
			}

			string stance = "?";
			if (soldier.GetCharacterController())
				stance = typename.EnumToString(ECharacterStance, soldier.GetCharacterController().GetStance());

			exclude.Insert(soldier);
			float all = TraceFraction(eye, soldierEye, exclude, TraceFlags.ENTS | TraceFlags.WORLD | TraceFlags.OCEAN);
			float ground = TraceFraction(eye, soldierEye, exclude, TraceFlags.WORLD);
			exclude.RemoveItem(soldier);

			// 知覚の扱いは、銃手がその兵士を、見つけただけか、敵と見分けたかと、最後に見てからの秒数
			string known = "none";
			if (perception)
			{
				BaseTarget target = perception.FindTargetPerceptionObject(soldier);
				// 本体の知覚が持つ見通し (GetTraceFraction) は、0 なら視野の外か知覚の届く距離の外、0 と 1 の間なら遮られている、という区別がある
				// (BaseTarget の宣言の説明、1.9.0.37)。弾の当たる形状のトレースや木の数では分からない、視野と遮りの区別を、これで見る
				if (target)
					known = string.Format("%1:%2/tf=%3/exp=%4", typename.EnumToString(ETargetCategory, target.GetTargetCategory()), Math.Round(target.GetTimeSinceSeen()), Math.Round(target.GetTraceFraction() * 100) / 100, Math.Round(target.GetExposure() * 100) / 100);
			}

			soldiers += string.Format("%1m/los=%2/ground=%3/%4/trees=%5/%6;", Math.Round(distance), Math.Round(all * 100) / 100, Math.Round(ground * 100) / 100, stance, CountTreesBetween(eye, soldierEye), known);
		}

		if (nearestM == float.MAX)
			return "noEnemy";

		// 銃手の頭の向き (GetHeadAimingComponent().GetAimingDirectionWorld()) は、11回のうち9回で、銃座が敵へ向いていても、
		// 敵の方角から 58〜84度ずれたままで、銃座の向きと結び付かなかった (1.9.0.37、2026-12-08)。知覚の視野がこの向きかは分からないので、
		// 視野は、知覚の見通し (tf=) で見る
		float aimOff = HorizontalOffDeg(m_GunnerTurret.GetAimingDirectionWorld(), nearestEye - eye);
		return string.Format("aimOffDeg=%1,enemies=%2", Math.Round(aimOff), soldiers);
	}

	//------------------------------------------------------------------------------------------------
	//! 2つの向きの、水平のずれ (度)。どちらかが真上か真下で読めなければ -1
	protected float HorizontalOffDeg(vector dir, vector toTarget)
	{
		dir[1] = 0;
		toTarget[1] = 0;
		if (dir.Length() < 0.001 || toTarget.Length() < 0.001)
			return -1;

		return Math.Acos(Math.Clamp(vector.Dot(dir.Normalized(), toTarget.Normalized()), -1, 1)) * Math.RAD2DEG;
	}

	//------------------------------------------------------------------------------------------------
	//! from と to を結ぶ線から、およそ2 m の内にある木 (Tree) の数。弾の当たる形状へのトレースは、葉や細い枝を
	//! 素通りすることがあるので、見ることを妨げうる植生を、別に数える。茂みが Tree に入るかと、地面の草は、
	//! 数えられていない (草は、エンティティとして置かれていない)。線に沿って、4 m おきに半径 2 m の球で探す
	protected int CountTreesBetween(vector from, vector to)
	{
		m_aSightTrees.Clear();
		float length = vector.Distance(from, to);
		int steps = Math.Max(1, Math.Ceil(length / 4));
		for (int i = 0; i <= steps; i++)
		{
			float fraction = i;
			vector center = vector.Lerp(from, to, fraction / steps);
			GetGame().GetWorld().QueryEntitiesBySphere(center, 2, CollectTree, null, EQueryEntitiesFlags.STATIC);
		}

		return m_aSightTrees.Count();
	}

	//------------------------------------------------------------------------------------------------
	protected bool CollectTree(IEntity entity)
	{
		if (Tree.Cast(entity) && !m_aSightTrees.Contains(entity))
			m_aSightTrees.Insert(entity);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! from から to まで、弾の当たる形状に当たらずに進めたか。1 なら当たらなかった。ANY_CONTACT を付けているので、
	//! 1 未満の値が、いちばん手前で当たった位置を表すかは確かめていない。本体も、1 かどうかだけを見ている (SCR_AIUpdateTargetSuppressionData)
	protected float TraceFraction(vector from, vector to, array<IEntity> exclude, int flags)
	{
		TraceParam param = new TraceParam();
		param.Start = from;
		param.End = to;
		param.TargetLayers = EPhysicsLayerDefs.FireGeometry;
		param.Flags = flags | TraceFlags.ANY_CONTACT;
		param.ExcludeArray = exclude;
		return GetGame().GetWorld().TraceMove(param, null);
	}

	//------------------------------------------------------------------------------------------------
	//! 銃手が選んだ目標が変わった時点。5秒おきの記録では、記録の間に選んで外した目標が、見えない
	static void NoteGunnerTargetChanged(AIAgent agent, BaseTarget target)
	{
		if (!s_Instance || !s_Instance.IsGunnerEnemyWatching() || !agent || agent != s_Instance.m_GunnerAgent)
			return;

		s_Instance.m_iGunnerTargetChanges++;
		string to = "none";
		if (target)
			to = string.Format("%1/m=%2", typename.EnumToString(ETargetCategory, target.GetTargetCategory()), Math.Round(target.GetDistance()));

		// 記録の秒数 (m_iWatchedS) は5秒おきにしか進まないので、前の記録からの経過を足して、記録の間の順と長さを読めるようにする
		// 敵を出している間は、まだ最初の記録の時刻がないので、0秒目とする
		float sinceSampleS = 0;
		if (s_Instance.m_fGunnerPrevSampleMs >= 0)
			sinceSampleS = (GetGame().GetWorld().GetWorldTime() - s_Instance.m_fGunnerPrevSampleMs) / 1000;

		SKMT_Log.Line(string.Format("GUNNERTARGETCHANGE,t=%1,to=%2", Math.Round((s_Instance.m_iWatchedS + sinceSampleS) * 10) / 10, to));
	}

	//------------------------------------------------------------------------------------------------
	static void NoteTurretDismount(AIAgent agent)
	{
		if (!s_Instance || !s_Instance.IsGunnerEnemyWatching() || !agent || agent != s_Instance.m_GunnerAgent)
			return;

		s_Instance.m_iGunnerTurretDismounts++;
		s_Instance.m_fGunnerDismountAskedMs = GetGame().GetWorld().GetWorldTime();
		SKMT_Log.Line(string.Format("GUNNERTURRETDISMOUNT,t=%1", s_Instance.m_iWatchedS));
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊から兵士へ送られる依頼を控える (敵のいるケースの間だけ)。この Mod が届けなかった依頼も、ここを通る
	static void NoteSquadMessage(string kind, AIAgent agent, string sendFrom)
	{
		if (!s_Instance || !s_Instance.IsGunnerEnemyWatching() || !agent || !s_Instance.m_Group || agent.GetParentGroup() != s_Instance.m_Group)
			return;

		string who = "other";
		if (agent == s_Instance.m_GunnerAgent)
			who = "gunner";
		else if (s_Instance.m_aGunnerRiders.Contains(agent))
			who = "rider";

		string seat = s_Instance.SeatOf(agent);
		if (seat == string.Empty)
			seat = "out";

		// 留めた銃手を降ろしてよいのは、この Mod が自分で伝えた降車だけ。分隊の降車の依頼は、留め損ねを見る対象なので、除く理由にしない
		if (kind == "DISMOUNT" && who == "gunner" && sendFrom == "SKM_VehicleGunnerHold")
			s_Instance.m_bGunnerReleaseSent = true;

		string key = string.Format("kind=%1,from=%2,to=%3,seat=%4", kind, sendFrom, who, seat);
		int count;
		s_Instance.m_mGunnerMsgs.Find(key, count);
		s_Instance.m_mGunnerMsgs.Set(key, count + 1);
		if (count == 0)
			SKMT_Log.Line(string.Format("GUNNERMSG,t=%1,%2", s_Instance.m_iWatchedS, key));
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
		else if (FindLandPoint(m_vVehicleStart, distance, target))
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
	protected void WatchGunner()
	{
		if (!m_Group || !m_Vehicle || !m_GunnerAgent)
		{
			Fail("group, vehicle, or gunner gone");
			return;
		}

		SCR_AIGroupUtilityComponent utility = SCR_AIGroupUtilityComponent.Cast(m_Group.FindComponent(SCR_AIGroupUtilityComponent));
		if (!utility)
		{
			Fail("no utility");
			return;
		}

		KeepAwake(m_Group);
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

		string leaderSeat = "none";
		if (leader == gunner)
			leaderSeat = "turret";

		string gunnerSeat = SeatOf(m_GunnerAgent);
		if (gunnerSeat == string.Empty)
			gunnerSeat = "out";

		SKMT_Log.Line(string.Format("GUNNERWATCH,t=%1,stage=%2,in=%3,gunnerIn=%4,held=%5,ridersMoved=%6,toLeader=%7,leader=%8,seats=%9", m_iWatchedS, typename.EnumToString(SKM_EAlertStage, stage), inVehicle, gunnerIn, held, Math.Round(ridersMoved), Math.Round(toLeader), leaderSeat, DescribeSeats()) + ",gunnerSeat=" + gunnerSeat);

		// 降りないときに、分隊が、命令を処理していないだけかを見分ける
		array<AIWaypoint> waypoints = {};
		m_Group.GetWaypoints(waypoints);
		string activity = "none";
		if (utility.GetCurrentAction())
			activity = utility.GetCurrentAction().Type().ToString();

		SKMT_Log.Line(string.Format("GUNNERACT,t=%1,activity=%2,waypoints=%3", m_iWatchedS, activity, waypoints.Count()));

		if (m_iWatchedS == m_iGunnerOrderAtS && !GiveSecondOrder(utility, gunnerIn, held))
			return;

		// 分隊が車両のそばに留まるケース。段階が下がっても、銃手が銃座に残っていることを見てから、遠くへの移動を命じる。
		// 段階が低い間に、分隊が移動を組み立てると、本体が、銃手も降ろす
		if (m_sGunnerCase == "GUNNER_WAIT_NEAR" && m_iWatchedS == GUNNER_SECOND_MOVE_AT_S)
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
			GetGame().GetCallqueue().CallLater(WatchGunner, CONTACT_STEP_S * 1000);
			return;
		}

		bool modOn = SKM_Settings.Get().m_bVehicle;
		SKMT_Log.Line(string.Format("GUNNER,case=%1,vehicleOn=%2,stage=%3,inEnd=%4,gunnerIn=%5,stayedAlone=%6,heldSeen=%7,ridersMoved=%8,toLeader=%9", m_sGunnerCase, modOn, typename.EnumToString(SKM_EAlertStage, stage), inVehicle, gunnerIn, m_bGunnerStayedAlone, m_bGunnerHeldSeen, Math.Round(m_fGunnerRidersMovedM), Math.Round(toLeader)));
		string release = utility.SKM_GetGunnerHold().GetLastReleaseReason();
		SCR_EBurningState fireEnd = GetHullFire();
		m_bGunnerHeldEnd = held;
		m_iGunnerRejoins = utility.SKM_GetGunnerHold().GetRejoinCount();
		SKMT_Log.Line(string.Format("GUNNERMOD,release=%1,fireEnd=%2,waitedLow=%3,waitSquad=%4,heldEnd=%5,rejoins=%6,outFarLow=%7", release, typename.EnumToString(SCR_EBurningState, fireEnd), m_bGunnerWaitedLow, Math.Round(m_fGunnerWaitSquadM), m_bGunnerHeldEnd, m_iGunnerRejoins, m_bGunnerOutFarLow));
		string reason = JudgeGunner(modOn, high, gunnerIn, inVehicle, toLeader, release, fireEnd);
		if (reason != string.Empty)
		{
			Fail(reason);
			return;
		}

		// 合格にはするが、見たかった経路を通っていない回を、記録で見分けられるようにする
		if (m_sGunnerCase == "GUNNER_OUT_REJOIN" && modOn && m_iGunnerRejoins == 0)
			SKMT_Log.Line("UNTESTED,GUNNER_OUT_REJOIN,the gunner came near the squad by themselves, so the mod's sending was not exercised");

		Finish();
	}

	//------------------------------------------------------------------------------------------------
	//! 銃手を留めた後に、2つ目の働きかけをするケース。留めが働いていたかを、働きかけの前に控える。
	//! 働きかけの後に、銃手が降りたことだけを見ると、留めが働かずに、本体が降ろした場合と、見分けられない
	protected bool GiveSecondOrder(notnull SCR_AIGroupUtilityComponent utility, bool gunnerIn, bool held)
	{
		if (m_sGunnerCase != "GUNNER_ORDER_OUT" && m_sGunnerCase != "GUNNER_OTHER_SENDER" && m_sGunnerCase != "GUNNER_OUT_REJOIN" && m_sGunnerCase != "GUNNER_BURN_LATER" && m_sGunnerCase != "GUNNER_REPAIRED")
			return true;

		m_bGunnerHeldBeforeOrder = gunnerIn && held && CountInVehicle() == 1;
		m_bGunnerOrdered = true;
		if (m_sGunnerCase == "GUNNER_ORDER_OUT")
			return OrderGunnerSquad(true, 0);

		if (m_sGunnerCase == "GUNNER_BURN_LATER")
			return SetHullFire(SCR_EBurningState.SMOKING_IGNITING);

		if (m_sGunnerCase == "GUNNER_REPAIRED")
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

		if (m_sGunnerCase == "GUNNER_STAY" || m_sGunnerCase == "GUNNER_LEADER" || m_sGunnerCase == "GUNNER_STAY_NEAR" || m_sGunnerCase == "GUNNER_SMOKE" || m_sGunnerCase == "GUNNER_HEAVYSMOKE")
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

		if (m_sGunnerCase == "GUNNER_IGNITING" || m_sGunnerCase == "GUNNER_WARY")
		{
			// 留めないケース。段階が、ケースの前提のとおりだったことを、先に見る
			if (m_sGunnerCase == "GUNNER_IGNITING" && !high)
				return "the stage dropped before the end";

			if (m_sGunnerCase == "GUNNER_WARY" && m_bGunnerSawHigh)
				return "the stage rose above wary although nothing raised it";

			if (m_bGunnerHeldSeen)
				return "a gunner was held in a vehicle that the mod must not hold";

			// 車内の人数ではなく、銃手の席で見る。留めない車両には、本体が、運転手を送っては降ろすので、
			// 終わりの時点に、別の兵士が車内にいることがある
			if (gunnerIn)
				return "the gunner stayed in a vehicle that the mod must not hold";

			return string.Empty;
		}

		if (m_sGunnerCase == "GUNNER_ORDER_OUT" || m_sGunnerCase == "GUNNER_OTHER_SENDER" || m_sGunnerCase == "GUNNER_BURN_LATER")
		{
			if (!m_bGunnerHeldBeforeOrder)
				return "the gunner was not held alone when the second order was given";

			if (!high)
				return "the stage dropped before the end, so the release was not tested against a high stage";

			if (gunnerIn)
				return "the gunner stayed although ordered out, or although the vehicle started to burn";

			// 着火の後に降りた、という結果だけでは、本体が、火のダメージで降ろした場合と、見分けられない
			if (m_sGunnerCase == "GUNNER_BURN_LATER" && release != "unusable")
				return "the gunner left the burning vehicle, but not because the mod released them";

			return string.Empty;
		}

		if (m_sGunnerCase == "GUNNER_REPAIRED")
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

		if (m_sGunnerCase == "GUNNER_OUT_REJOIN")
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

		if (m_sGunnerCase == "GUNNER_WAIT_NEAR")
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

			return string.Empty;
		}

		// ケースを足して、ここまでの分岐を足し忘れると、下の、降りるケースの期待で判定されてしまう
		if (m_sGunnerCase != "GUNNER_LEAVE" && m_sGunnerCase != "GUNNER_LEADER_LEAVE" && m_sGunnerCase != "GUNNER_LEAVE_SHORT")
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
		GetGame().GetCallqueue().CallLater(WatchFire, CONTACT_STEP_S * 1000);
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

		SCR_EBurningState state;
		SCR_FlammableHitZone hull = SCR_FlammableHitZone.Cast(SCR_DamageManagerComponent.GetDamageManager(m_Vehicle).GetDefaultHitZone());
		if (hull)
			state = hull.GetFireState();

		float moved = vector.DistanceXZ(m_vVehicleStart, m_Vehicle.GetOrigin());
		SKMT_Log.Line(string.Format("VEHICLEFIREWATCH,t=%1,in=%2,agents=%3,fire=%4,vehicleMoved=%5", m_iWatchedS, inVehicle, m_Group.GetAgentsCount(), state, Math.Round(moved)));
		if (m_iWatchedS < FIRE_WATCH_S)
		{
			GetGame().GetCallqueue().CallLater(WatchFire, CONTACT_STEP_S * 1000);
			return;
		}

		SKMT_Log.Line(string.Format("VEHICLEFIRE,case=%1,boarded=%2,inEnd=%3,inMin=%4,fireEnd=%5,vehicleMoved=%6", m_aCases[m_iIndex], m_iBoarded, inVehicle, m_iMinInVehicle, state, Math.Round(moved)));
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
			SKMT_Log.Line(string.Format("VEHICLE,case=%1,boarded=%2,inEnd=0,inMin=%3,agentsEnd=0,endedAt=%4,sawEnemy=%5", m_aCases[m_iIndex], m_iBoarded, m_iMinInVehicle, m_iWatchedS, m_bSawEnemy));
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
			GetGame().GetCallqueue().CallLater(WatchContact, CONTACT_STEP_S * 1000);
			return;
		}

		SKMT_Log.Line(string.Format("VEHICLE,case=%1,boarded=%2,inEnd=%3,inMin=%4,agentsEnd=%5", m_aCases[m_iIndex], m_iBoarded, inVehicle, m_iMinInVehicle, m_Group.GetAgentsCount()));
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
		bool unarmed = (m_aCases[m_iIndex] == "VEHICLE_UNARMED_UNSHOT" || m_bShotEarlier || m_bImmobile) && !m_bDriverWounded;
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
		if (!group)
			return false;

		SCR_AIGroupUtilityComponent utility = SCR_AIGroupUtilityComponent.Cast(group.FindComponent(SCR_AIGroupUtilityComponent));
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
		SCR_AIGroupUtilityComponent utility = SCR_AIGroupUtilityComponent.Cast(m_Group.FindComponent(SCR_AIGroupUtilityComponent));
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
	// 声と、露呈。分隊を1つ出し、ケースごとの状況を作って、露呈が立つ・解けることと、声を止める判断を見る。
	// 露呈は、声の設定に関わらず、同じに動く。声の判断と、声の回数は、設定が有効か無効かで、期待が変わる
	protected void CaseVoice(string name)
	{
		m_sVoiceCase = name;
		m_iWatchedS = 0;
		m_iVoiceLimitS = 90;
		m_bVoicePrepared = false;
		m_bVoiceBypassUnexposed = false;
		m_bVoiceBypassExposed = false;
		m_bVoiceExposed = false;
		m_bVoiceSawExposed = false;
		m_bVoiceSawUnexposed = false;
		m_eVoiceFirstReason = SKM_EExposeReason.NONE;
		m_eVoiceLastReason = SKM_EExposeReason.NONE;
		m_fVoiceMovedM = 0;
		m_fVoiceUnexposedAtM = 0;
		m_iVoiceSpoken = 0;
		m_iVoiceSilenced = 0;
		m_iVoiceSettledAtS = 0;
		m_bVoiceGroupLost = false;
		m_fVoiceFiringEnemyM = -1;
		m_iVoiceSpokenAtExposed = 0;
		m_bVoiceSawActive = false;
		m_bVoiceSawHiding = false;
		m_iRangeSmall = 0;
		m_iRangeHeavy = 0;
		m_iRangeWrong = 0;
		m_aStageReceived.Clear();
		m_Group = SCR_AIGroup.Cast(SpawnAt(GROUP_USSR, GetSite()));
		if (!m_Group)
		{
			Fail("no group");
			return;
		}

		GetGame().GetCallqueue().CallLater(StartVoice, 6000);
	}

	//------------------------------------------------------------------------------------------------
	protected void StartVoice()
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility)
		{
			Fail("no utility component");
			return;
		}

		KeepAwake(m_Group);
		if (utility.SKM_GetState().IsExposed())
		{
			Fail("the squad did not start unexposed");
			return;
		}

		// 動いた距離は、Mod が、露呈した位置からの距離を測るのと、同じ位置で測る。別の位置で測ると、その差が、判定の余裕を食う
		vector origin = m_Group.GetCenterOfMass();
		if (!SKM_Exposure.GetPos(utility, m_vMoveStart))
		{
			Fail("the squad has no position");
			return;
		}

		if (m_sVoiceCase == "VOICE_CHECK" || m_sVoiceCase == "EXPOSE_RANGE")
		{
			m_iVoiceLimitS = 10;
		}
		else if (m_sVoiceCase == "VOICE_COUNT")
		{
			// 双方に撃たせない。敵を見つけたときの、本体の報告の声が、出るか、止まるかを数える。誰も撃たないので、露呈しない
			utility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);
			if (!SpawnApproachingEnemy(origin, true))
				return;
		}
		else if (m_sVoiceCase == "EXPOSE_SHOT_AT")
		{
			// こちらにだけ、撃たせない。撃たれて、露呈するのを見る
			utility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);
			if (!SpawnApproachingEnemy(origin, false))
				return;
		}
		else if (m_sVoiceCase == "EXPOSE_FIRING" || m_sVoiceCase == "EXPOSE_FIRING_FAR" || m_sVoiceCase == "EXPOSE_FIRING_UNKNOWN")
		{
			// 敵にだけ、撃たせない。自分から撃って、露呈するのを見る。
			// 遠くから撃つ場合は、敵を遠くに置けない (歩いてくる敵に気づくのは、45〜70 m)。代わりに、位置を知られる距離を、負の値にする。
			// 短い距離 (5 m など) にすると、歩いてくる敵が、その内側に入ったときに、正しく露呈して、このケースが失敗する。
			// 0 でも、敵までの距離が、ちょうど 0 なら、内側になる。負の値なら、どの距離も外。
			// 距離を比べる処理を通ったことは、Mod が、撃ったときに比べた距離を、覚えていることで見る
			if (m_sVoiceCase == "EXPOSE_FIRING_FAR")
			{
				SaveExposeRanges();
				SKM_AlertTuning.s_fExposeSuppressedM = -1;
				SKM_AlertTuning.s_fExposeSmallArmsM = -1;
				SKM_AlertTuning.s_fExposeHeavyM = -1;
			}

			// 兵士が見つけた敵を、分隊がまだ知らない間に撃つ場面は、時間が2秒以内で、狙って作れない。
			// 代わりに、分隊が敵を知らないように見せて、撃つ兵士が狙っている相手だけで、露呈が立つのを見る
			if (m_sVoiceCase == "EXPOSE_FIRING_UNKNOWN")
				s_bHideSquadEnemies = true;

			if (!SpawnApproachingEnemy(origin, true))
				return;
		}
		else if (m_sVoiceCase == "EXPOSE_STAY")
		{
			// 遮蔽物のない、同じ場所に留まる分隊。解けるまでの時間 (30秒) を過ぎても、露呈したままなのを見る
			m_iVoiceLimitS = 50;
		}
		else if (m_sVoiceCase != "EXPOSE_MOVE")
		{
			Fail("unknown case");
			return;
		}

		GetGame().GetCallqueue().CallLater(WatchVoice, CONTACT_STEP_S * 1000);
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchVoice()
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility)
		{
			// 全員が倒れると、分隊が消える。最後に読んだ値で、判定する。見続けるケースは、見終えていないので、失敗にする
			m_bVoiceGroupLost = true;
			EndVoice();
			return;
		}

		m_iWatchedS += CONTACT_STEP_S;
		KeepAwake(m_EnemyGroup);
		SKM_SquadState state = utility.SKM_GetState();
		if (m_iWatchedS == ENEMY_MOVE_AT_S)
			SendEnemyTo(m_Group.GetCenterOfMass());

		if (m_iWatchedS == CONTACT_STEP_S)
			PrepareVoice(utility, state);

		if (m_sVoiceCase == "EXPOSE_MOVE" && m_iWatchedS == ENEMY_MOVE_AT_S)
		{
			vector target;
			AIWaypoint moveWp;
			if (FindLandPoint(m_vMoveStart, 90, target))
				moveWp = AIWaypoint.Cast(SpawnAt(WP_MOVE, target));

			if (moveWp)
				m_Group.AddWaypoint(moveWp);
			else
				m_bVoicePrepared = false;
		}

		vector pos;
		if (SKM_Exposure.GetPos(utility, pos))
			m_fVoiceMovedM = vector.DistanceXZ(pos, m_vMoveStart);

		m_fVoiceFiringEnemyM = state.GetFiringEnemyM();

		m_bVoiceExposed = state.IsExposed();
		m_eVoiceLastReason = state.GetExposeReason();
		if (m_bVoiceExposed && !m_bVoiceSawExposed)
		{
			m_bVoiceSawExposed = true;
			m_eVoiceFirstReason = state.GetExposeReason();
			m_iVoiceSpokenAtExposed = state.GetVoicesSpoken();
		}

		if (!m_bVoiceExposed && m_bVoiceSawExposed && !m_bVoiceSawUnexposed)
		{
			m_bVoiceSawUnexposed = true;
			// ここで測り直すと、解けた後に進んだ分が入り、早すぎる解除を見逃す。Mod が、解いた時点で測った距離を読む
			m_fVoiceUnexposedAtM = state.GetUnexposedAtM();
		}

		m_iVoiceSpoken = state.GetVoicesSpoken();
		m_iVoiceSilenced = state.GetVoicesSilenced();
		RememberReceived(state);
		if (m_sVoiceCase == "EXPOSE_STAY")
		{
			int active;
			int hiding;
			SKM_SquadAlertSensors.CountHiding(utility, active, hiding);
			if (active > 0)
				m_bVoiceSawActive = true;

			if (hiding > 0)
				m_bVoiceSawHiding = true;

			SKMT_Log.Line(string.Format("VOICECOVER,t=%1,active=%2,hiding=%3", m_iWatchedS, active, hiding));
		}

		SKMT_Log.Line(string.Format("VOICEWATCH,t=%1,exposed=%2,reason=%3,spoken=%4,silenced=%5,moved=%6,stage=%7", m_iWatchedS, m_bVoiceExposed, typename.EnumToString(SKM_EExposeReason, m_eVoiceLastReason), m_iVoiceSpoken, m_iVoiceSilenced, Math.Round(m_fVoiceMovedM), typename.EnumToString(SKM_EAlertStage, state.GetStage())));

		if (m_iWatchedS < m_iVoiceLimitS && !VoiceIsSettled())
		{
			GetGame().GetCallqueue().CallLater(WatchVoice, CONTACT_STEP_S * 1000);
			return;
		}

		EndVoice();
	}

	//------------------------------------------------------------------------------------------------
	//! スクリプトで作る準備。最初の見回りのときに、1回だけ行う
	protected void PrepareVoice(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadState state)
	{
		if (m_sVoiceCase == "VOICE_CHECK")
		{
			// 声を止める判断を、直接読む。露呈していない間と、「撃たれた」を与えて露呈させた後の、2回
			SCR_ChimeraAIAgent agent = SCR_ChimeraAIAgent.Cast(m_Group.GetLeaderAgent());
			if (!agent || !agent.m_UtilityComponent || !agent.m_UtilityComponent.m_CommsHandler)
				return;

			SCR_AICommsHandler comms = agent.m_UtilityComponent.m_CommsHandler;
			m_bVoiceBypassUnexposed = comms.CanBypass();
			utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT);
			m_bVoiceBypassExposed = comms.CanBypass();
			m_bVoicePrepared = state.IsExposed();
			return;
		}

		if (m_sVoiceCase == "EXPOSE_RANGE")
		{
			// 兵士ごとに、今持っている武器の種類と、撃つと位置を知られる距離を読む。機関銃手のいる分隊で、種類ごとに、距離が分かれるのを見る
			array<AIAgent> agents = {};
			m_Group.GetAgents(agents);
			foreach (AIAgent member : agents)
			{
				SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(member);
				if (!soldier || !soldier.m_UtilityComponent || !soldier.m_UtilityComponent.m_CombatComponent)
					continue;

				EWeaponType type = soldier.m_UtilityComponent.m_CombatComponent.GetCurrentWeaponType(true);
				float range = SKM_Exposure.GetExposingRangeM(soldier);
				SKMT_Log.Line(string.Format("VOICERANGE,weapon=%1,range=%2", typename.EnumToString(EWeaponType, type), range));
				float expected = SKM_AlertTuning.s_fExposeSmallArmsM;
				if (type == EWeaponType.WT_MACHINEGUN || type == EWeaponType.WT_ROCKETLAUNCHER || type == EWeaponType.WT_GRENADELAUNCHER || type == EWeaponType.WT_AUTOCANNON)
				{
					expected = SKM_AlertTuning.s_fExposeHeavyM;
					m_iRangeHeavy++;
				}
				else
				{
					m_iRangeSmall++;
				}

				if (range != expected)
					m_iRangeWrong++;
			}

			m_bVoicePrepared = true;
			return;
		}

		if (m_sVoiceCase == "EXPOSE_MOVE" || m_sVoiceCase == "EXPOSE_STAY")
		{
			utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT);
			m_bVoicePrepared = state.IsExposed();
			// 動いた距離は、Mod が覚えた、露呈した位置から測る。Mod が、解けるかを決めるのと、同じ基準
			if (m_bVoicePrepared)
				m_vMoveStart = state.GetExposedPos();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 見たいことが、もう起きたか。撃ち合いのケースは、長く見るほど、分隊が全滅して、結果がばらつく
	protected bool VoiceIsSettled()
	{
		if (m_sVoiceCase == "EXPOSE_SHOT_AT")
			return m_bVoiceSawExposed;

		if (m_sVoiceCase == "EXPOSE_MOVE")
			return m_bVoiceSawUnexposed;

		// 起きないことを見るケースは、きっかけが届いてから、しばらく見続ける
		bool started;
		if (m_sVoiceCase == "EXPOSE_FIRING" || m_sVoiceCase == "EXPOSE_FIRING_UNKNOWN")
			started = m_bVoiceSawExposed;
		else if (m_sVoiceCase == "EXPOSE_FIRING_FAR")
			started = Received(SKM_EAlertReason.FIRING);
		else if (m_sVoiceCase == "VOICE_COUNT")
			started = Received(SKM_EAlertReason.ENEMY_FOUND);
		else
			return false;

		if (!started)
			return false;

		if (m_iVoiceSettledAtS == 0)
			m_iVoiceSettledAtS = m_iWatchedS + SettleWatchS();

		return m_iWatchedS >= m_iVoiceSettledAtS;
	}

	//------------------------------------------------------------------------------------------------
	//! きっかけが届いてから、見続ける秒数。撃って露呈するケースは、露呈した後に、声が出るのを待つので、長めに見る
	protected int SettleWatchS()
	{
		if (m_sVoiceCase == "EXPOSE_FIRING")
			return 20;

		return 15;
	}

	//------------------------------------------------------------------------------------------------
	protected void EndVoice()
	{
		string received;
		foreach (int r, SKM_EAlertReason reason : m_aStageReceived)
		{
			if (r > 0)
				received += "|";

			received += typename.EnumToString(SKM_EAlertReason, reason);
		}

		bool voiceOn = SKM_Settings.Get().m_bVoice;
		SKMT_Log.Line(string.Format("VOICE,case=%1,voiceOn=%2,exposed=%3,first=%4,last=%5,spoken=%6,silenced=%7,moved=%8,received=%9", m_sVoiceCase, voiceOn, m_bVoiceExposed, typename.EnumToString(SKM_EExposeReason, m_eVoiceFirstReason), typename.EnumToString(SKM_EExposeReason, m_eVoiceLastReason), m_iVoiceSpoken, m_iVoiceSilenced, Math.Round(m_fVoiceMovedM), received));
		if (m_sVoiceCase == "VOICE_CHECK")
			SKMT_Log.Line(string.Format("VOICECHECK,checked=%1,bypassUnexposed=%2,bypassExposed=%3", m_bVoicePrepared, m_bVoiceBypassUnexposed, m_bVoiceBypassExposed));

		if (m_sVoiceCase == "EXPOSE_FIRING")
			SKMT_Log.Line(string.Format("VOICEAFTER,spokenAtExposed=%1,spoken=%2,watched=%3,until=%4", m_iVoiceSpokenAtExposed, m_iVoiceSpoken, m_iWatchedS, m_iVoiceSettledAtS));

		if (m_sVoiceCase == "EXPOSE_MOVE" || m_sVoiceCase == "EXPOSE_FIRING_FAR" || m_sVoiceCase == "EXPOSE_FIRING_UNKNOWN")
			SKMT_Log.Line(string.Format("VOICEMOD,unexposedAt=%1,firingEnemy=%2", Math.Round(m_fVoiceUnexposedAtM), Math.Round(m_fVoiceFiringEnemyM)));

		if (m_sVoiceCase == "EXPOSE_FIRING_FAR" || m_sVoiceCase == "EXPOSE_FIRING_UNKNOWN")
		{
			float ownMinusNearest = -999;
			if (s_fOwnMinusNearestM < float.MAX)
				ownMinusNearest = Math.Round(s_fOwnMinusNearestM);

			SKMT_Log.Line(string.Format("EXPOSEPATH,hiddenHits=%1,squadEnemy=%2,ownAtSelection=%3,ownMinusNearest=%4", s_iHiddenHits, Math.Round(s_fSquadEnemyM), s_iOwnAtSelection, ownMinusNearest));
		}

		string problem = JudgeVoice(voiceOn);
		if (problem.IsEmpty())
			Finish();
		else
			Fail(problem);
	}

	//------------------------------------------------------------------------------------------------
	//! 声と露呈のケースの結果を、期待と比べる。合っていれば空、違えば、その理由を返す
	protected string JudgeVoice(bool voiceOn)
	{
		if (m_bVoiceGroupLost && m_sVoiceCase != "EXPOSE_SHOT_AT")
			return "the squad vanished before the watch ended";

		if (m_sVoiceCase == "VOICE_CHECK")
		{
			if (!m_bVoicePrepared)
				return "the check was not made, or the squad did not become exposed";

			// 設定が無効のときは、本体の答えが、そのまま出る。露呈していなくても「省かない」でなければ、
			// 有効のときに「省く」と出ても、この Mod が止めたのか、本体が省いたのかを、見分けられない
			if (!voiceOn && (m_bVoiceBypassUnexposed || m_bVoiceBypassExposed))
				return "vanilla skips the voice here, so the check cannot tell what the mod does";

			if (voiceOn && !m_bVoiceBypassUnexposed)
				return "an unexposed squad was allowed to speak";

			if (voiceOn && m_bVoiceBypassExposed)
				return "an exposed squad was silenced";

			return string.Empty;
		}

		if (m_sVoiceCase == "EXPOSE_RANGE")
		{
			if (!m_bVoicePrepared)
				return "the ranges were not read";

			if (m_iRangeSmall == 0 || m_iRangeHeavy == 0)
				return "the squad needs both a small arm and a heavy weapon, to tell the ranges apart";

			if (m_iRangeWrong > 0)
				return "a soldier's exposing range does not match the weapon type";

			return string.Empty;
		}

		if (m_sVoiceCase == "VOICE_COUNT")
		{
			if (!Received(SKM_EAlertReason.ENEMY_FOUND))
				return "the squad never noticed the enemy";

			if (m_bVoiceSawExposed)
				return "the squad became exposed although nobody may fire";

			// 設定が無効のときに、本体が声を出していなければ、有効のときの「0回」は、何も示していない
			if (!voiceOn && m_iVoiceSpoken == 0)
				return "vanilla did not speak, so the count shows nothing";

			if (voiceOn && m_iVoiceSpoken > 0)
				return "an unexposed squad spoke";

			if (voiceOn && m_iVoiceSilenced == 0)
				return "no voice was silenced, so nothing tried to speak";

			return string.Empty;
		}

		if (m_sVoiceCase == "EXPOSE_SHOT_AT")
		{
			if (!m_bVoiceSawExposed || m_eVoiceFirstReason != SKM_EExposeReason.SHOT_AT)
				return "the squad was not exposed by being shot at";

			return string.Empty;
		}

		if (m_sVoiceCase == "EXPOSE_FIRING")
		{
			if (Received(SKM_EAlertReason.SHOT_AT))
				return "the squad was shot at although the enemy holds fire";

			if (!m_bVoiceSawExposed || m_eVoiceFirstReason != SKM_EExposeReason.FIRED)
				return "the squad was not exposed by firing";

			// 露呈した後は、本体と同じに、声を出す。設定が無効のときも、本体が、ここで声を出すことを見る
			if (m_iWatchedS < m_iVoiceSettledAtS)
				return "the squad became exposed too late to watch what follows";

			if (m_iVoiceSpoken <= m_iVoiceSpokenAtExposed)
				return "the squad did not speak after it became exposed";

			return string.Empty;
		}

		if (m_sVoiceCase == "EXPOSE_FIRING_UNKNOWN")
		{
			if (Received(SKM_EAlertReason.SHOT_AT))
				return "the squad was shot at although the enemy holds fire";

			if (!m_bVoiceSawExposed || m_eVoiceFirstReason != SKM_EExposeReason.FIRED)
				return "the squad was not exposed by firing at an enemy that only the shooter knows";

			// 分隊の知っている敵を隠す書き換えが、実際に呼ばれたか。呼ばれていなければ、分隊の側の距離で露呈して、このケースは、
			// EXPOSE_FIRING と同じものを見ているだけになる。隠す切り替えは、ケースの間、ずっと立っているので、
			// 呼ばれていれば、分隊の側の距離は、一度も出ていない
			if (s_iHiddenHits == 0)
				return "the squad's known enemies were not hidden, so the exposure does not show the shooter's own target";

			// 行動を選んだ時点で、狙っている相手までの距離が取れたか。取れていなくても、2秒おきの見直しが、後から露呈させる
			if (s_iOwnAtSelection == 0)
				return "the shooter's own target was never measured at the moment the attack was selected";

			// 測った先が、実際の敵か。撃つ兵士の位置など、別の点で測ると、いちばん近い敵より、ずっと近い距離になる
			if (s_fOwnMinusNearestM == float.MAX || s_fOwnMinusNearestM < -OWN_TARGET_SLACK_M)
				return "the distance to the shooter's own target is much shorter than the distance to any enemy";

			return string.Empty;
		}

		if (m_sVoiceCase == "EXPOSE_FIRING_FAR")
		{
			if (Received(SKM_EAlertReason.SHOT_AT))
				return "the squad was shot at although the enemy holds fire";

			if (!Received(SKM_EAlertReason.FIRING))
				return "the squad never fired";

			// 撃つ兵士が狙っている相手までの距離は、分隊が敵を知らなくても、取れる。分隊の側の距離が引かれたことは、別に見る
			if (m_fVoiceFiringEnemyM < 0 || s_fSquadEnemyM < 0)
				return "no soldier fired while the squad knew an enemy, so the distance to a known enemy was never compared";

			if (m_bVoiceSawExposed)
				return "the squad was exposed by firing from outside the exposing range";

			return string.Empty;
		}

		if (!m_bVoicePrepared)
			return "the preparation did not take effect (the squad exposed, the order given)";

		if (m_sVoiceCase == "EXPOSE_MOVE")
		{
			if (!m_bVoiceSawUnexposed || m_eVoiceLastReason != SKM_EExposeReason.MOVED)
				return "the squad did not become unexposed by moving away";

			if (m_fVoiceUnexposedAtM <= SKM_AlertTuning.s_fUnexposeMoveM)
				return "the squad became unexposed before it moved far enough";

			// Mod が見るのは2秒おき。走る分隊は、その間に、15 m ほど進む
			if (m_fVoiceUnexposedAtM > SKM_AlertTuning.s_fUnexposeMoveM + 20)
				return "the squad stayed exposed long after it had moved away";

			return string.Empty;
		}

		// EXPOSE_STAY
		if (m_fVoiceMovedM > 20)
			return "the squad did not stay in place";

		if (m_bVoiceSawUnexposed || !m_bVoiceExposed)
			return "the squad became unexposed although it stayed in the open";

		// 行動を選び直している兵士が、1人もいないと、遮蔽物の条件は、数えるまでもなく偽になり、何も確かめていない
		if (!m_bVoiceSawActive)
			return "no soldier was active, so the cover condition was never evaluated";

		if (m_bVoiceSawHiding)
			return "a soldier hid in cover, so this is not the open-ground case";

		return string.Empty;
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
	//! 車両のケースで、敵を出す距離。-skmtContact で変えられる
	protected static float ContactDistanceM()
	{
		string p;
		if (System.GetCLIParam("skmtContact", p) && p.ToFloat() > 0)
			return p.ToFloat();

		return CONTACT_DISTANCE_M;
	}

	//------------------------------------------------------------------------------------------------
	//! 敵の分隊の、生きている兵士のうち、from にいちばん近い者までの距離。いなければ、とても大きい値
	static float NearestEnemySoldierM(vector from)
	{
		float nearest = float.MAX;
		if (!s_Instance || !s_Instance.m_EnemyGroup)
			return nearest;

		array<AIAgent> agents = {};
		s_Instance.m_EnemyGroup.GetAgents(agents);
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
	protected void SaveExposeRanges()
	{
		m_aSavedExposeM = {SKM_AlertTuning.s_fExposeSuppressedM, SKM_AlertTuning.s_fExposeSmallArmsM, SKM_AlertTuning.s_fExposeHeavyM};
	}

	//------------------------------------------------------------------------------------------------
	protected void RestoreExposeRanges()
	{
		if (m_aSavedExposeM.Count() != 3)
			return;

		SKM_AlertTuning.s_fExposeSuppressedM = m_aSavedExposeM[0];
		SKM_AlertTuning.s_fExposeSmallArmsM = m_aSavedExposeM[1];
		SKM_AlertTuning.s_fExposeHeavyM = m_aSavedExposeM[2];
		m_aSavedExposeM.Clear();
	}

	//------------------------------------------------------------------------------------------------
	// 分隊の警戒の段階。分隊を1つ出し、ケースごとの状況を作って、段階の移り変わりの記録を、期待と比べる。
	// 記録には、上がった理由が入っている。段階の値だけを見ると、別の理由で上がっても、見分けられない
	protected void CaseStage(string name)
	{
		m_sStageCase = name;
		m_iWatchedS = 0;
		m_aStageHistory.Clear();
		m_aStageTimesMs.Clear();
		m_bStageWentAboveWary = false;
		m_aStageReceived.Clear();
		m_bSharePrepared = false;
		m_ShareWp = null;
		m_bShareWpKept = false;
		m_bPatrolReachedA = false;
		m_bPatrolReachedB = false;
		m_Group = SCR_AIGroup.Cast(SpawnAt(GROUP_USSR, GetSite()));
		if (!m_Group)
		{
			Fail("no group");
			return;
		}

		GetGame().GetCallqueue().CallLater(StartStage, 6000);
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
		if (m_sStageCase == "STAGE_DECAY" || m_sStageCase == "STAGE_DECAY_AT_FIGHT")
		{
			if (m_sStageCase == "STAGE_DECAY_AT_FIGHT")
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
			SaveHoldTimes();
			SKM_AlertTuning.s_iEngagedHoldMs = STAGE_TEST_HOLD_MS;
			SKM_AlertTuning.s_iContactNearHoldMs = STAGE_TEST_HOLD_MS;
			SKM_AlertTuning.s_iWaryHoldMs = STAGE_TEST_HOLD_MS;
			utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT);
			m_iStageLimitS = 30;
		}
		else if (m_sStageCase == "STAGE_KEEP")
		{
			// 同じ段階のきっかけが続く間は、下がらないことを見る。WatchStage が、STAGE_KEEP_UNTIL_S まで、5秒おきに、きっかけを与え続ける
			SaveHoldTimes();
			SKM_AlertTuning.s_iEngagedHoldMs = STAGE_TEST_HOLD_MS;
			SKM_AlertTuning.s_iContactNearHoldMs = STAGE_TEST_HOLD_MS;
			SKM_AlertTuning.s_iWaryHoldMs = STAGE_TEST_HOLD_MS;
			utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT);
			m_iStageLimitS = 35;
		}
		else if (m_sStageCase == "STAGE_ENEMY_FOUND")
		{
			// 双方に撃たせない。敵を見つけたことだけで、上がるのを見る
			utility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);
			if (!SpawnApproachingEnemy(origin, true))
				return;
		}
		else if (m_sStageCase == "STAGE_FIRING")
		{
			// 敵にだけ、撃たせない。撃たれずに、自分から撃ち始めるのを見る
			if (!SpawnApproachingEnemy(origin, true))
				return;
		}
		else if (m_sStageCase == "STAGE_SHOT_AT")
		{
			// こちらにだけ、撃たせない。撃ち始めずに、撃たれるのを見る
			utility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);
			if (!SpawnApproachingEnemy(origin, false))
				return;
		}
		else if (m_sStageCase == "STAGE_GUNSHOT_FAR")
		{
			// 見ている分隊には、撃たせない。銃声で知った相手を、自分から撃ち始めると、銃声だけを見たことにならない
			utility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);
			if (!SpawnDistantFight(origin, 350))
				return;
		}
		else if (m_sStageCase == "STAGE_GUNSHOT_NEAR")
		{
			utility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);
			if (!SpawnDistantFight(origin, 150))
				return;
		}
		else if (m_sStageCase == "STAGE_SHOUT" || m_sStageCase == "STAGE_SHOUT_FAR")
		{
			// 味方の分隊を、声の届く距離 (100 m) の中と外に出す。WatchStage が、少し後に、その分隊に「撃たれた」を与える。
			// 弾は飛ばさない。銃声や至近弾が届くと、叫び声だけを見たことにならない
			float distance = SHOUT_NEAR_M;
			if (m_sStageCase == "STAGE_SHOUT_FAR")
				distance = SHOUT_FAR_M;

			vector shouterPos;
			if (FindLandPoint(origin, distance, shouterPos))
				m_ThirdGroup = SCR_AIGroup.Cast(SpawnAt(GROUP_USSR, shouterPos));

			if (!m_ThirdGroup)
			{
				Fail("no place for the shouting squad");
				return;
			}

			m_iStageLimitS = 20;
		}
		else if (m_sStageCase == "STAGE_SHOUT_ENEMY")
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

			enemyUtility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);
			m_iStageLimitS = 20;
		}
		else if (m_sStageCase.StartsWith("STAGE_DESTINATION"))
		{
			// 離れた所に、味方の分隊を出す。WatchStage が、少し後に、その分隊に「撃たれた」を与えて、戦闘の場所を記録させ、
			// 見ている分隊に、移動を命じる。行き先は、戦闘の場所か、反対の側の、戦闘と関係のない場所
			float fightDistance = FIGHT_DISTANCE_M;
			if (m_sStageCase == "STAGE_DESTINATION_ARRIVED" || m_sStageCase == "STAGE_DESTINATION_PATROL")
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
			m_iStageLimitS = 150;
			if (m_sStageCase == "STAGE_DESTINATION_OTHER")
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

			if (m_sStageCase == "STAGE_DESTINATION_ARRIVED")
			{
				// 自分の位置を守っている分隊。守っている場所は、戦闘の場所から 300 m 以内だが、もう着いているので、
				// 目的地として数えず、上がらないことを見る
				m_vShareTarget = origin;
				m_iStageLimitS = 30;
			}

			if (m_sStageCase == "STAGE_DESTINATION_PATROL")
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
				SaveHoldTimes();
				SKM_AlertTuning.s_iEngagedHoldMs = STAGE_TEST_HOLD_MS;
				SKM_AlertTuning.s_iContactNearHoldMs = STAGE_TEST_HOLD_MS;
				SKM_AlertTuning.s_iWaryHoldMs = STAGE_TEST_HOLD_MS;
				m_iStageLimitS = 150;
			}

			// 巡回の経路に、戦闘の場所が入っている場合と、命令の後で、目的地で戦闘が始まる場合。上がるのは、警戒まで見る
			if (m_sStageCase == "STAGE_DESTINATION_CYCLE" || m_sStageCase == "STAGE_DESTINATION_LATE")
				m_iStageLimitS = 40;

			if (m_sStageCase == "STAGE_DESTINATION_AGAIN")
			{
				// 戦闘の場所へ向かう命令を取り消して、段階が平時まで下がった後で、同じ場所へ、命令し直す。
				// 戦闘の場所の記録は、その間、更新されない。記録が古いままでも、新しい命令で、もう一度、警戒に上がることを見る。
				// 待てる時間で下がるように、保つ時間を縮める
				SaveHoldTimes();
				SKM_AlertTuning.s_iEngagedHoldMs = STAGE_TEST_HOLD_MS;
				SKM_AlertTuning.s_iContactNearHoldMs = STAGE_TEST_HOLD_MS;
				SKM_AlertTuning.s_iWaryHoldMs = STAGE_TEST_HOLD_MS;
				m_iStageLimitS = 70;
			}
		}
		else
		{
			Fail("unknown case");
			return;
		}

		GetGame().GetCallqueue().CallLater(WatchStage, CONTACT_STEP_S * 1000);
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

		if (m_sStageCase == "STAGE_DESTINATION_PATROL")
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
		if ((m_sStageCase == "STAGE_DESTINATION_ARRIVED" || m_sStageCase == "STAGE_DESTINATION_OTHER") && m_iWatchedS > SHARE_AT_S)
			m_bShareWpKept = ShareWpIsOnSquad();

		if (m_sStageCase == "STAGE_DESTINATION_LATE" && m_iWatchedS == LATE_FIGHT_AT_S)
		{
			// 戦闘を起こす前に、目的地のきっかけが届いていたら、命令の後の戦闘で上がったことにならない。
			// 命令が分隊に入っていなければ、戦闘を起こしても、何も見たことにならない
			bool tooEarly = utility.SKM_GetState().HasReceived(SKM_EAlertReason.HEADING_TO_FIGHT);
			bool ordered = ShareWpIsOnSquad();
			MakeEngaged(m_ThirdGroup);
			if (tooEarly || !ordered)
				m_bSharePrepared = false;
		}

		if (m_sStageCase == "STAGE_DESTINATION_AGAIN" && m_iWatchedS == REORDER_CANCEL_AT_S && m_ShareWp)
			m_Group.RemoveWaypoint(m_ShareWp);

		if (m_sStageCase == "STAGE_DESTINATION_AGAIN" && m_iWatchedS == REORDER_AT_S)
		{
			// 命令し直す前に、平時まで下がっていなければ、2回目に上がったことを、記録から見分けられない
			AIWaypoint again = AIWaypoint.Cast(SpawnAt(WP_MOVE, m_vShareTarget));
			if (again && utility.SKM_GetState().GetStage() == SKM_EAlertStage.CALM)
				m_Group.AddWaypoint(again);
			else
				m_bSharePrepared = false;
		}

		if (m_iWatchedS == ENEMY_MOVE_AT_S && m_sStageCase != "STAGE_GUNSHOT_FAR" && m_sStageCase != "STAGE_GUNSHOT_NEAR" && !IsShareCase())
			SendEnemyTo(m_Group.GetCenterOfMass());

		if (m_sStageCase == "STAGE_KEEP" && m_iWatchedS <= STAGE_KEEP_UNTIL_S)
			utility.SKM_Stimulate(SKM_EAlertStage.ENGAGED, SKM_EAlertReason.SHOT_AT);

		SKM_SquadState state = utility.SKM_GetState();
		if (state.GetStage() > SKM_EAlertStage.WARY)
			m_bStageWentAboveWary = true;

		int enemies;
		if (m_EnemyGroup)
			enemies = m_EnemyGroup.GetAgentsCount();

		SKMT_Log.Line(string.Format("STAGEWATCH,t=%1,stage=%2,reason=%3,agents=%4,enemies=%5", m_iWatchedS, typename.EnumToString(SKM_EAlertStage, state.GetStage()), typename.EnumToString(SKM_EAlertReason, state.GetLastReason()), m_Group.GetAgentsCount(), enemies));
		state.GetHistory(m_aStageHistory, m_aStageTimesMs);
		RememberReceived(state);
		// 撃ち合いのケースは、長く見るほど、分隊が全滅して、結果がばらつく。期待した記録が出たら、そこで終える
		// 目的地のケースは、歩く時間がばらつくので、同じく、期待した記録が出たら終える
		bool fightCase = m_sStageCase == "STAGE_SHOT_AT" || m_sStageCase == "STAGE_FIRING" || (m_sStageCase.StartsWith("STAGE_DESTINATION") && m_sStageCase != "STAGE_DESTINATION_OTHER" && m_sStageCase != "STAGE_DESTINATION_ARRIVED" && m_sStageCase != "STAGE_DESTINATION_PATROL");
		bool done = m_iWatchedS >= m_iStageLimitS;
		if (fightCase && !m_aStageHistory.IsEmpty() && JudgeStage(m_aStageHistory, m_aStageTimesMs).IsEmpty())
			done = true;

		if (!done)
		{
			GetGame().GetCallqueue().CallLater(WatchStage, CONTACT_STEP_S * 1000);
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

		SKMT_Log.Line(string.Format("STAGE,case=%1,history=%2,received=%3,endedAt=%4,registered=%5", m_sStageCase, joined, received, m_iWatchedS, registered.Count()));
		string problem = JudgeStage(m_aStageHistory, m_aStageTimesMs);
		if (problem.IsEmpty() && strangers > 0)
			problem = "squads of earlier cases stayed in the squad registry";

		if (problem.IsEmpty())
			Finish();
		else
			Fail(problem);
	}

	//------------------------------------------------------------------------------------------------
	//! 段階の記録を、ケースの期待と比べる。合っていれば空、違えば、その理由を返す
	protected string JudgeStage(notnull array<string> history, notnull array<float> timesMs)
	{
		if (IsShareCase())
			return JudgeShare(history);

		if (history.IsEmpty())
			return "the stage never changed";

		if (m_sStageCase == "STAGE_KEEP")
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

		if (m_sStageCase == "STAGE_DECAY" || m_sStageCase == "STAGE_DECAY_AT_FIGHT")
		{
			// 準備が効いたかを見る。目的地が、戦闘の場所に当たっていなければ、ふつうの STAGE_DECAY と同じで、何も足していない
			if (m_sStageCase == "STAGE_DECAY_AT_FIGHT" && !(Received(SKM_EAlertReason.HEADING_TO_FIGHT) && Received(SKM_EAlertReason.NEAR_FIGHT)))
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

		if (m_sStageCase == "STAGE_ENEMY_FOUND")
		{
			if (history[0] != "CALM>CONTACT_NEAR:ENEMY_FOUND")
				return "the first change is not ENEMY_FOUND";

			if (HistoryHas(history, ">ENGAGED:"))
				return "the squad became engaged although nobody may fire";

			return string.Empty;
		}

		if (m_sStageCase == "STAGE_FIRING")
		{
			if (Received(SKM_EAlertReason.SHOT_AT))
				return "the squad was shot at although the enemy holds fire";

			if (!HistoryHas(history, ">ENGAGED:FIRING"))
				return "the squad did not become engaged by firing";

			return string.Empty;
		}

		if (m_sStageCase == "STAGE_SHOT_AT")
		{
			if (Received(SKM_EAlertReason.FIRING))
				return "the squad fired although it holds fire";

			if (!HistoryHas(history, ">ENGAGED:SHOT_AT"))
				return "the squad did not become engaged by being shot at";

			return string.Empty;
		}

		if (m_sStageCase == "STAGE_GUNSHOT_FAR")
		{
			if (history[0] != "CALM>WARY:GUNSHOT_FAR")
				return "the first change is not GUNSHOT_FAR";

			// 遠くの銃声だけなら、警戒より上がらない。上がったなら、敵が見えたか、弾が届いていて、遠くの銃声を見たことにならない
			if (m_bStageWentAboveWary || history.Count() != 1)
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
		return m_sStageCase.StartsWith("STAGE_SHOUT") || m_sStageCase.StartsWith("STAGE_DESTINATION");
	}

	//------------------------------------------------------------------------------------------------
	//! 別の分隊に「撃たれた」を与える。目的地のケースでは、続けて、見ている分隊に移動を命じる
	protected void PrepareShare()
	{
		SCR_AIGroup source = m_ThirdGroup;
		if (m_sStageCase == "STAGE_SHOUT_ENEMY")
			source = m_EnemyGroup;

		// 命令の後で戦闘が始まるケースは、ここでは、命令だけを出す。戦闘は、WatchStage が、後で起こす。
		// 準備が済んだ、とするのも、戦闘を起こして、それを確かめた後
		if (m_sStageCase != "STAGE_DESTINATION_LATE")
			MakeEngaged(source);

		if (!m_sStageCase.StartsWith("STAGE_DESTINATION"))
			return;

		ResourceName wpPrefab = WP_MOVE;
		if (m_sStageCase == "STAGE_DESTINATION_ARRIVED")
			wpPrefab = WP_DEFEND;

		m_ShareWp = AIWaypoint.Cast(SpawnAt(wpPrefab, m_vShareTarget));
		if (!m_ShareWp)
		{
			m_bSharePrepared = false;
			return;
		}

		if (m_sStageCase != "STAGE_DESTINATION_CYCLE" && m_sStageCase != "STAGE_DESTINATION_PATROL")
		{
			m_Group.AddWaypoint(m_ShareWp);
			return;
		}

		// 本体のエディターと同じ組み方で、巡回にする。経路のウェイポイントを、周回のウェイポイントの中に入れて、
		// 分隊には、周回のウェイポイントだけを渡す
		vector backPos = m_Group.GetCenterOfMass();
		if (m_sStageCase == "STAGE_DESTINATION_PATROL")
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

		if (m_sStageCase == "STAGE_SHOUT")
		{
			if (history.IsEmpty() || history[0] != "CALM>CONTACT_NEAR:SHOUT_HEARD")
				return "the shout did not raise the stage";

			if (direct || Received(SKM_EAlertReason.ENEMY_FOUND))
				return "something other than the shout reached the squad";

			return string.Empty;
		}

		if (m_sStageCase == "STAGE_SHOUT_FAR")
		{
			if (!history.IsEmpty() || Received(SKM_EAlertReason.SHOUT_HEARD))
				return "the shout reached a squad out of range";

			return string.Empty;
		}

		if (m_sStageCase == "STAGE_SHOUT_ENEMY")
		{
			if (Received(SKM_EAlertReason.SHOUT_HEARD))
				return "the shout of an enemy squad raised the stage";

			return string.Empty;
		}

		if (m_sStageCase == "STAGE_DESTINATION_PATROL")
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

		if (m_sStageCase == "STAGE_DESTINATION_ARRIVED")
		{
			if (!m_bShareWpKept)
				return "the defend order did not stay on the squad";

			if (!history.IsEmpty() || Received(SKM_EAlertReason.HEADING_TO_FIGHT) || Received(SKM_EAlertReason.NEAR_FIGHT))
				return "a squad that had already arrived was raised by a fight near its position";

			return string.Empty;
		}

		if (m_sStageCase == "STAGE_DESTINATION_CYCLE" || m_sStageCase == "STAGE_DESTINATION_LATE")
		{
			if (history.IsEmpty() || history[0] != "CALM>WARY:HEADING_TO_FIGHT")
				return "the squad did not become wary although its route leads to the fight";

			if (direct || Received(SKM_EAlertReason.ENEMY_FOUND) || Received(SKM_EAlertReason.SHOUT_HEARD))
				return "something other than the destination raised the stage";

			return string.Empty;
		}

		if (m_sStageCase == "STAGE_DESTINATION_AGAIN")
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

		if (m_sStageCase == "STAGE_DESTINATION")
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

	//------------------------------------------------------------------------------------------------
	protected SCR_AIGroupUtilityComponent GetUtility(SCR_AIGroup group)
	{
		if (!group)
			return null;

		return SCR_AIGroupUtilityComponent.Cast(group.FindComponent(SCR_AIGroupUtilityComponent));
	}

	//------------------------------------------------------------------------------------------------
	//! 離れた所に敵の分隊を出す。WatchStage が、少し後に、こちらへ歩かせる。失敗したら、ケースを失敗で終えて false を返す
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

		if (holdFire)
			enemyUtility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);

		return true;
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
			break;
		}

		if (!m_EnemyGroup || !m_ThirdGroup)
		{
			Fail("no place for the distant fight");
			return false;
		}

		return true;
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

//! テストの間だけ、分隊が敵を1人も知らないように見せる。兵士が見つけた敵を、分隊が知る前に撃つ場面の代わり。
//! あわせて、露呈の判定が、どちらの距離を引いたかを、記録する
modded class SKM_Exposure
{
	//------------------------------------------------------------------------------------------------
	static override float GetNearestKnownEnemyM(notnull SCR_AIGroupUtilityComponent utility, vector from)
	{
		if (SKMT_Runner.s_bHideSquadEnemies)
		{
			SKMT_Runner.s_iHiddenHits++;
			return float.MAX;
		}

		float squadM = super.GetNearestKnownEnemyM(utility, from);
		if (squadM < float.MAX && (SKMT_Runner.s_fSquadEnemyM < 0 || squadM < SKMT_Runner.s_fSquadEnemyM))
			SKMT_Runner.s_fSquadEnemyM = squadM;

		return squadM;
	}

	//------------------------------------------------------------------------------------------------
	static override float GetOwnTargetM(vector from, AIActionBase action)
	{
		float ownM = super.GetOwnTargetM(from, action);
		if (ownM == float.MAX)
			return ownM;

		if (SKMT_Runner.s_bInSelection)
			SKMT_Runner.s_iOwnAtSelection++;

		float nearestM = SKMT_Runner.NearestEnemySoldierM(from);
		if (nearestM < float.MAX && ownM - nearestM < SKMT_Runner.s_fOwnMinusNearestM)
			SKMT_Runner.s_fOwnMinusNearestM = ownM - nearestM;

		return ownM;
	}
}

//! 露呈の判定が、兵士が攻撃の行動を選んだ処理の中から呼ばれたかを、見分ける
modded class SKM_AlertEvents
{
	//------------------------------------------------------------------------------------------------
	static override void OnAttackSelected(AIAgent agent, AIActionBase action)
	{
		SKMT_Runner.s_bInSelection = true;
		super.OnAttackSelected(agent, action);
		SKMT_Runner.s_bInSelection = false;
	}
}

//------------------------------------------------------------------------------------------------
//! 分隊から兵士への依頼を、テストの記録に控える。依頼そのものは、変えない
modded class SCR_AIMessageHandling
{
	static override void SendDismountMessage(notnull AIAgent agent, notnull IEntity vehicleEntity, int soldierId, SCR_AIActivityBase relatedActivity, notnull AICommunicationComponent myComms, string sendFrom = string.Empty)
	{
		SKMT_Runner.NoteSquadMessage("DISMOUNT", agent, sendFrom);
		super.SendDismountMessage(agent, vehicleEntity, soldierId, relatedActivity, myComms, sendFrom);
	}

	static override void SendGetInMessage(notnull AIAgent agent, notnull IEntity vehicleEntity, EAICompartmentType roleInVehicle, SCR_AIActivityBase relatedActivity, notnull AICommunicationComponent myComms, string sendFrom = string.Empty)
	{
		SKMT_Runner.NoteSquadMessage("GETIN_" + typename.EnumToString(EAICompartmentType, roleInVehicle), agent, sendFrom);
		super.SendGetInMessage(agent, vehicleEntity, roleInVehicle, relatedActivity, myComms, sendFrom);
	}

	static override void SendMoveMessage(notnull AIAgent agent, IEntity moveToEntity, SCR_AIActivityBase relatedActivity, notnull AICommunicationComponent myComms, string sendFrom = string.Empty)
	{
		SKMT_Runner.NoteSquadMessage("MOVE", agent, sendFrom);
		super.SendMoveMessage(agent, moveToEntity, relatedActivity, myComms, sendFrom);
	}
}

//------------------------------------------------------------------------------------------------
//! 本体が、銃が向かないとして、銃座から降ろそうとしたかを、テストの記録に控える。降ろし方そのものは、変えない
modded class SCR_AICombatComponent
{
	override void TryAddDismountTurretActions(vector targetPos, bool addGetOut = true, bool addGetIn = true, float dangerLookPriority = 0)
	{
		// 本体は、降りる行動がもう積まれていると、何もせずに戻る。実際に積んだ回だけを数える
		if (!m_Utility)
		{
			super.TryAddDismountTurretActions(targetPos, addGetOut, addGetIn, dangerLookPriority);
			return;
		}

		bool hadGetOut = m_Utility.FindActionOfType(SCR_AIGetOutVehicle) != null;
		super.TryAddDismountTurretActions(targetPos, addGetOut, addGetIn, dangerLookPriority);
		if (addGetOut && !hadGetOut && m_Utility.FindActionOfType(SCR_AIGetOutVehicle) != null)
			SKMT_Runner.NoteTurretDismount(GetAiAgent());
	}

	//------------------------------------------------------------------------------------------------
	// 目標が変わったことは、本体の反応 (SCR_AITargetReaction_SelectedTargetChanged) でも拾えるが、そのクラスは設定から作られるので、
	// 書き換えると、作られなくなるおそれがある (enforce-script-pitfalls.md)。それを呼ぶ前の、このメソッドで拾う
	override void EvaluateWeaponAndTarget(out bool outWeaponEvent, out bool outSelectedTargetChanged,
		out BaseTarget outPrevTarget, out BaseTarget outCurrentTarget,
		out bool outRetreatTargetChanged, out bool outCompartmentChanged)
	{
		super.EvaluateWeaponAndTarget(outWeaponEvent, outSelectedTargetChanged, outPrevTarget, outCurrentTarget, outRetreatTargetChanged, outCompartmentChanged);
		if (outSelectedTargetChanged)
			SKMT_Runner.NoteGunnerTargetChanged(GetAiAgent(), outCurrentTarget);
	}
}
