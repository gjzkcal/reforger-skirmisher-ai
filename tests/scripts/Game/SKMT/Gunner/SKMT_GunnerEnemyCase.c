//! 敵のいる銃手のケース (GUNNER_ENEMY_FRONT、GUNNER_ENEMY_REAR)。敵を、車両の決まった側に出して、撃ち合いの間、銃手を留められているかを見る。
//! 本体の出来事 (分隊の依頼、銃座から降ろす動作、目標の変更) は、Hooks/ の書き換えが、ここの Note から伝える
class SKMT_GunnerEnemyCase : SKMT_GunnerCase
{
	// 敵のいるケースを見る時間。敵は 150 m 先から歩いて来るので、撃ち合いが始まって、しばらく続くまでを見る
	static const int GUNNER_ENEMY_WATCH_S = 90;
	// 本体が、運転手のいない車両の銃手を、銃座から降ろす、はみ出しの角度 (SCR_AICombatComponent の
	// TURRET_TARGET_EXCESS_ANGLE_THRESHOLD_DEG。protected で読めないので写す。1.9.0.37、2026-12-06)
	static const float TURRET_EXCESS_LIMIT_DEG = 3;
	// 本体が銃座から降ろそうとしてから、銃座を出るまでに、降りる動作の数秒がかかる。その間に銃座を出ても、留め損ねとして数えない時間の上限。
	// 前の記録の時点で測るので、実際に除く幅は、記録の間隔 (5秒) の分だけ長い
	static const float GUNNER_DISMOUNT_GRACE_MS = 30000;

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
	// 回数は終わりの行 (GUNNERENEMYEND) でまとめて出すので、その後の通知は、数えず、行にも出さない (出すと、回数と行の数が合わない)。
	// 終わったケースには、SKMT_Runner.GetCurrentCase が null を返すので、今の作りでは、Hooks/ からの通知は届かない。
	// これは、Runner の作りが変わったときのための、念のための守り
	protected bool m_bGunnerEnemyEnded;
	protected int m_iGunnerTargetChanges;
	protected int m_iGunnerOtherSeat;
	// 分隊から、このケースの兵士へ送られた依頼。種類、出し元、相手ごとの回数
	protected ref map<string, int> m_mGunnerMsgs = new map<string, int>();
	// 銃手が座っている銃座。敵の位置に、銃が向くかを読む
	protected TurretComponent m_GunnerTurret;
	protected ref array<IEntity> m_aSightTrees = {};

	//------------------------------------------------------------------------------------------------
	//! 敵のいないケースの見張り (WatchGunner) の代わりに、敵を出して、撃ち合いを見る見張り (WatchGunnerEnemy) を始める。
	//! 乗車の間にも、本体の依頼の記録 (Note) は届くので、見張りを始める前に、数えた値を初期化し直す
	override protected void StartWatching()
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
		m_sGunnerPrevSeat = SeatLabel(m_GunnerAgent);
		m_fGunnerPrevExcess = m_fGunnerSiteExcess;
		m_fGunnerPrevSampleMs = GetGame().GetWorld().GetWorldTime();
		m_Queue.CallLater(WatchGunnerEnemy, CONTACT_STEP_S * 1000);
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
	// 敵を、北東へ進む兵士の反対の側に置く (SpawnGunnerEnemy) ので、向きを変えない。塀に突き当たっても、判定するのは銃座の銃手だけ
	override protected bool AvoidsTallFence()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsGunnerEnemyWatching()
	{
		return !m_bGunnerEnemyEnded;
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
		if (m_sName == "GUNNER_ENEMY_REAR")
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
		SKMT_Log.Line(string.Format("GUNNERENEMYSITE,case=%1,vehicleYaw=%2,enemyDir=<%3,%4>,distance=%5,excessDeg=%6", m_sName, Math.Round(m_Vehicle.GetYawPitchRoll()[0]), dir[0], dir[2], distance, excess));
		// 向きを決めて出すので、FindLandPoint のように、陸を探して向きを変えられない。海の上に当たるのは、場所の都合で、Mod の誤りではない
		if (!IsOnLand(enemyPos))
		{
			SKMT_Log.Line("UNTESTED," + m_sName + ",the enemy site is not on land");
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

		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility)
		{
			Fail("no utility");
			return;
		}

		NoteRelease(utility);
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

		string seat = SeatLabel(m_GunnerAgent);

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
			m_Queue.CallLater(WatchGunnerEnemy, CONTACT_STEP_S * 1000);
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

		NoteRelease(utility);
		SKMT_Log.Line(string.Format("GUNNERENEMYEND,vehicleOn=%1,endedAt=%2,early=%3,knewEnemy=%4,heldSeen=%5,firingInTurret=%6,outHigh=%7,otherSeat=%8,release=%9", modOn, m_iWatchedS, endedEarly, m_bGunnerEnemyKnown, m_bGunnerHeldSeen, m_iGunnerFiringInTurret, m_iGunnerOutHigh, m_iGunnerOtherSeat, release) + string.Format(",leftInArc=%1,turretDismounts=%2,inArcInTurret=%3,targetChanges=%4,releases=%5", m_iGunnerLeftInArc, m_iGunnerTurretDismounts, m_iGunnerInArcInTurret, m_iGunnerTargetChanges, JoinReleases()));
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
		if (!modOn || m_sName != "GUNNER_ENEMY_FRONT")
			return string.Empty;

		// calm は、段階が接敵間近より下がったときの理由で、このケースでは、敵をどこに出しても起きない。交戦から始めて、
		// 保つ時間を縮めないので、見る 90 秒の間は、接敵間近より下がらない (交戦 60 秒、接敵間近 180 秒)。
		// 終わりの値は、後の理由で上書きされるので、途中で出た理由をすべて見る
		if (WasReleasedFor("calm"))
			return "the mod released the gunner as calm although the stage could not have dropped below CONTACT_NEAR (reasons=" + JoinReleases() + ")";

		// 銃が向かない位置に出た敵には、本体が銃手を降ろすので、留めたかも、銃座を出たかも、この回では誤りと言えない
		if (!IsInArc(m_fGunnerSiteExcess))
		{
			SKMT_Log.Line(string.Format("UNTESTED,GUNNER_ENEMY_FRONT,the enemy was not placed within the gun's arc (excessDeg=%1)", m_fGunnerSiteExcess));
			return string.Empty;
		}

		// 敵を知る前でも、終わりが早まった回でも、留めた記録を見る前でも、銃が向く間に出たことは、誤りとして見る
		if (m_iGunnerLeftInArc > 0)
			return "the held gunner left the turret while the enemy was within the gun's arc";

		// この Mod が自分で降ろした後の退出は、留め損ねとして数えていない。
		// この Mod が降ろしたなら、留めていた。留めた記録は5秒おきにしか控えないので、留めてから降ろすまでが記録の合間に収まると、
		// 留めた記録がないまま、ここに来る。そのため、留めた記録を見る前に見る。
		// 前のケースは車両を燃やさないが、敵の射撃で燃えると降ろす。降ろす理由 unusable には、撃たれた車両が分隊の記録から外れた場合も入る。
		// どちらも撃ち合いの結果に左右されるので、失敗にはしない
		if (release != string.Empty)
		{
			SKMT_Log.Line("UNTESTED,GUNNER_ENEMY_FRONT,the mod released the gunner during the case (reason=" + release + ")");
			return string.Empty;
		}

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
	void NoteGunnerTargetChanged(AIAgent agent, BaseTarget target)
	{
		if (!IsGunnerEnemyWatching() || !agent || agent != m_GunnerAgent)
			return;

		m_iGunnerTargetChanges++;
		string to = "none";
		if (target)
			to = string.Format("%1/m=%2", typename.EnumToString(ETargetCategory, target.GetTargetCategory()), Math.Round(target.GetDistance()));

		// 記録の秒数 (m_iWatchedS) は5秒おきにしか進まないので、前の記録からの経過を足して、記録の間の順と長さを読めるようにする
		// 敵を出している間は、まだ最初の記録の時刻がないので、0秒目とする
		float sinceSampleS = 0;
		if (m_fGunnerPrevSampleMs >= 0)
			sinceSampleS = (GetGame().GetWorld().GetWorldTime() - m_fGunnerPrevSampleMs) / 1000;

		SKMT_Log.Line(string.Format("GUNNERTARGETCHANGE,t=%1,to=%2", Math.Round((m_iWatchedS + sinceSampleS) * 10) / 10, to));
	}

	//------------------------------------------------------------------------------------------------
	void NoteTurretDismount(AIAgent agent)
	{
		if (!IsGunnerEnemyWatching() || !agent || agent != m_GunnerAgent)
			return;

		m_iGunnerTurretDismounts++;
		m_fGunnerDismountAskedMs = GetGame().GetWorld().GetWorldTime();
		SKMT_Log.Line(string.Format("GUNNERTURRETDISMOUNT,t=%1", m_iWatchedS));
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊から兵士へ送られる依頼を控える (敵のいるケースの間だけ)。この Mod が届けなかった依頼も、ここを通る
	void NoteSquadMessage(string kind, AIAgent agent, string sendFrom)
	{
		if (!IsGunnerEnemyWatching() || !agent || !m_Group || agent.GetParentGroup() != m_Group)
			return;

		string who = "other";
		if (agent == m_GunnerAgent)
			who = "gunner";
		else if (m_aGunnerRiders.Contains(agent))
			who = "rider";

		string seat = SeatLabel(agent);

		// 留めた銃手を降ろしてよいのは、この Mod が自分で伝えた降車だけ。分隊の降車の依頼は、留め損ねを見る対象なので、除く理由にしない
		if (kind == "DISMOUNT" && who == "gunner" && sendFrom == "SKM_VehicleGunnerHold")
			m_bGunnerReleaseSent = true;

		// 伝えてから次の見張りまでに分隊が全滅すると、見張りでは理由を読めない。Mod は、理由を書いてから送る
		// (SKM_VehicleGunnerHold.Dismount) ので、ここで読めば残る
		if (kind == "DISMOUNT" && sendFrom == "SKM_VehicleGunnerHold")
			NoteRelease(GetUtility(m_Group));

		string key = string.Format("kind=%1,from=%2,to=%3,seat=%4", kind, sendFrom, who, seat);
		int count;
		m_mGunnerMsgs.Find(key, count);
		m_mGunnerMsgs.Set(key, count + 1);
		if (count == 0)
			SKMT_Log.Line(string.Format("GUNNERMSG,t=%1,%2", m_iWatchedS, key));
	}
}
