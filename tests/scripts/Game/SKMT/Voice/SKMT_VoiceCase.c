//! 声と、露呈。分隊を1つ出し、ケースごとの状況を作って、露呈が立つ・解けることと、声を止める判断を見る。
//! 露呈は、声の設定に関わらず、同じに動く。声の判断と、声の回数は、設定が有効か無効かで、期待が変わる
class SKMT_VoiceCase : SKMT_Case
{
	// 狙っている相手までの距離が、実際にいちばん近い敵より、これ以上近ければ、別の点で測っている。
	// 正しく測っていても、最後に見た位置と、今の位置の差で、1〜8 m は近く出た (2026-12-04、5回)。
	// 撃つ兵士の位置で測る誤りなら、敵に気づく距離 (45〜70 m) だけ、近く出る
	static const float OWN_TARGET_SLACK_M = 20;

	// 露呈の判定を、テスト用の書き換え (Hooks の SKM_Exposure と SKM_AlertEvents) から見るための値。
	// 判定の結果 (露呈したか) だけでは、分隊の知っている敵と、撃つ兵士が狙っている相手の、どちらの距離で決まったかを、見分けられない
	// 真の間、Mod には、分隊が敵を1人も知らないように見せる
	bool m_bHideSquadEnemies;
	// 隠している間に、分隊の知っている敵までの距離が、引かれた回数
	int m_iHiddenHits;
	// 分隊の知っている敵までの距離のうち、いちばん短いもの。敵を知っている状態で、引かれたことがなければ、負の値
	float m_fSquadEnemyM = -1;
	// 兵士が攻撃の行動を選んだ処理の中か
	bool m_bInSelection;
	// 行動を選んだ時点で、狙っている相手までの距離が、取れた回数
	int m_iOwnAtSelection;
	// 狙っている相手までの距離から、実際にいちばん近い敵までの距離を引いた値の、最小。取れたことがなければ、とても大きい値
	float m_fOwnMinusNearestM = float.MAX;

	protected vector m_vMoveStart;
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

	//------------------------------------------------------------------------------------------------
	override void Cleanup()
	{
		super.Cleanup();
		RestoreExposeRanges();
	}

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		m_iVoiceLimitS = 90;
		m_eVoiceFirstReason = SKM_EExposeReason.NONE;
		m_eVoiceLastReason = SKM_EExposeReason.NONE;
		m_fVoiceFiringEnemyM = -1;
		m_Group = SCR_AIGroup.Cast(SpawnAt(GROUP_USSR, GetSite()));
		if (!m_Group)
		{
			Fail("no group");
			return;
		}

		m_Queue.CallLater(StartVoice, 6000);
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

		if (m_sName == "VOICE_CHECK" || m_sName == "EXPOSE_RANGE")
		{
			m_iVoiceLimitS = 10;
		}
		else if (m_sName == "VOICE_COUNT")
		{
			// 双方に撃たせない。敵を見つけたときの、本体の報告の声が、出るか、止まるかを数える。誰も撃たないので、露呈しない
			utility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);
			if (!SpawnApproachingEnemy(origin, true))
				return;
		}
		else if (m_sName == "EXPOSE_SHOT_AT")
		{
			// こちらにだけ、撃たせない。撃たれて、露呈するのを見る
			utility.SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);
			if (!SpawnApproachingEnemy(origin, false))
				return;
		}
		else if (m_sName == "EXPOSE_FIRING" || m_sName == "EXPOSE_FIRING_FAR" || m_sName == "EXPOSE_FIRING_UNKNOWN")
		{
			// 敵にだけ、撃たせない。自分から撃って、露呈するのを見る。
			// 遠くから撃つ場合は、敵を遠くに置けない (歩いてくる敵に気づくのは、45〜70 m)。代わりに、位置を知られる距離を、負の値にする。
			// 短い距離 (5 m など) にすると、歩いてくる敵が、その内側に入ったときに、正しく露呈して、このケースが失敗する。
			// 0 でも、敵までの距離が、ちょうど 0 なら、内側になる。負の値なら、どの距離も外。
			// 距離を比べる処理を通ったことは、Mod が、撃ったときに比べた距離を、覚えていることで見る
			if (m_sName == "EXPOSE_FIRING_FAR")
			{
				SaveExposeRanges();
				SKM_AlertTuning.s_fExposeSuppressedM = -1;
				SKM_AlertTuning.s_fExposeSmallArmsM = -1;
				SKM_AlertTuning.s_fExposeHeavyM = -1;
			}

			// 兵士が見つけた敵を、分隊がまだ知らない間に撃つ場面は、時間が2秒以内で、狙って作れない。
			// 代わりに、分隊が敵を知らないように見せて、撃つ兵士が狙っている相手だけで、露呈が立つのを見る
			if (m_sName == "EXPOSE_FIRING_UNKNOWN")
				m_bHideSquadEnemies = true;

			if (!SpawnApproachingEnemy(origin, true))
				return;
		}
		else if (m_sName == "EXPOSE_STAY")
		{
			// 遮蔽物のない、同じ場所に留まる分隊。解けるまでの時間 (30秒) を過ぎても、露呈したままなのを見る
			m_iVoiceLimitS = 50;
		}
		else if (m_sName != "EXPOSE_MOVE")
		{
			Fail("unknown case");
			return;
		}

		m_Queue.CallLater(WatchVoice, CONTACT_STEP_S * 1000);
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
		// 敵を出さないケースもここを通る。敵が要るケースは、出せなければ、その時点で失敗にしているので、出したケースでだけ歩かせる。
		// 出した敵が全員倒れて分隊が消えた回は、SendEnemyTo が ENEMYNOTSENT の行を残す
		if (m_iWatchedS == ENEMY_MOVE_AT_S && m_bEnemySpawned)
			SendEnemyTo(m_Group.GetCenterOfMass());

		if (m_iWatchedS == CONTACT_STEP_S)
			PrepareVoice(utility, state);

		if (m_sName == "EXPOSE_MOVE" && m_iWatchedS == ENEMY_MOVE_AT_S)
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
		if (m_sName == "EXPOSE_STAY")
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
			m_Queue.CallLater(WatchVoice, CONTACT_STEP_S * 1000);
			return;
		}

		EndVoice();
	}

	//------------------------------------------------------------------------------------------------
	//! スクリプトで作る準備。最初の見回りのときに、1回だけ行う
	protected void PrepareVoice(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadState state)
	{
		if (m_sName == "VOICE_CHECK")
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

		if (m_sName == "EXPOSE_RANGE")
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

		if (m_sName == "EXPOSE_MOVE" || m_sName == "EXPOSE_STAY")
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
		if (m_sName == "EXPOSE_SHOT_AT")
			return m_bVoiceSawExposed;

		if (m_sName == "EXPOSE_MOVE")
			return m_bVoiceSawUnexposed;

		// 起きないことを見るケースは、きっかけが届いてから、しばらく見続ける
		bool started;
		if (m_sName == "EXPOSE_FIRING" || m_sName == "EXPOSE_FIRING_UNKNOWN")
			started = m_bVoiceSawExposed;
		else if (m_sName == "EXPOSE_FIRING_FAR")
			started = Received(SKM_EAlertReason.FIRING);
		else if (m_sName == "VOICE_COUNT")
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
		if (m_sName == "EXPOSE_FIRING")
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
		SKMT_Log.Line(string.Format("VOICE,case=%1,voiceOn=%2,exposed=%3,first=%4,last=%5,spoken=%6,silenced=%7,moved=%8,received=%9", m_sName, voiceOn, m_bVoiceExposed, typename.EnumToString(SKM_EExposeReason, m_eVoiceFirstReason), typename.EnumToString(SKM_EExposeReason, m_eVoiceLastReason), m_iVoiceSpoken, m_iVoiceSilenced, Math.Round(m_fVoiceMovedM), received));
		if (m_sName == "VOICE_CHECK")
			SKMT_Log.Line(string.Format("VOICECHECK,checked=%1,bypassUnexposed=%2,bypassExposed=%3", m_bVoicePrepared, m_bVoiceBypassUnexposed, m_bVoiceBypassExposed));

		if (m_sName == "EXPOSE_FIRING")
			SKMT_Log.Line(string.Format("VOICEAFTER,spokenAtExposed=%1,spoken=%2,watched=%3,until=%4", m_iVoiceSpokenAtExposed, m_iVoiceSpoken, m_iWatchedS, m_iVoiceSettledAtS));

		if (m_sName == "EXPOSE_MOVE" || m_sName == "EXPOSE_FIRING_FAR" || m_sName == "EXPOSE_FIRING_UNKNOWN")
			SKMT_Log.Line(string.Format("VOICEMOD,unexposedAt=%1,firingEnemy=%2", Math.Round(m_fVoiceUnexposedAtM), Math.Round(m_fVoiceFiringEnemyM)));

		if (m_sName == "EXPOSE_FIRING_FAR" || m_sName == "EXPOSE_FIRING_UNKNOWN")
		{
			float ownMinusNearest = -999;
			if (m_fOwnMinusNearestM < float.MAX)
				ownMinusNearest = Math.Round(m_fOwnMinusNearestM);

			SKMT_Log.Line(string.Format("EXPOSEPATH,hiddenHits=%1,squadEnemy=%2,ownAtSelection=%3,ownMinusNearest=%4", m_iHiddenHits, Math.Round(m_fSquadEnemyM), m_iOwnAtSelection, ownMinusNearest));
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
		if (m_bVoiceGroupLost && m_sName != "EXPOSE_SHOT_AT")
			return "the squad vanished before the watch ended";

		if (m_sName == "VOICE_CHECK")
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

		if (m_sName == "EXPOSE_RANGE")
		{
			if (!m_bVoicePrepared)
				return "the ranges were not read";

			if (m_iRangeSmall == 0 || m_iRangeHeavy == 0)
				return "the squad needs both a small arm and a heavy weapon, to tell the ranges apart";

			if (m_iRangeWrong > 0)
				return "a soldier's exposing range does not match the weapon type";

			return string.Empty;
		}

		if (m_sName == "VOICE_COUNT")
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

		if (m_sName == "EXPOSE_SHOT_AT")
		{
			if (!m_bVoiceSawExposed || m_eVoiceFirstReason != SKM_EExposeReason.SHOT_AT)
				return "the squad was not exposed by being shot at";

			return string.Empty;
		}

		if (m_sName == "EXPOSE_FIRING")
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

		if (m_sName == "EXPOSE_FIRING_UNKNOWN")
		{
			if (Received(SKM_EAlertReason.SHOT_AT))
				return "the squad was shot at although the enemy holds fire";

			if (!m_bVoiceSawExposed || m_eVoiceFirstReason != SKM_EExposeReason.FIRED)
				return "the squad was not exposed by firing at an enemy that only the shooter knows";

			// 分隊の知っている敵を隠す書き換えが、実際に呼ばれたか。呼ばれていなければ、分隊の側の距離で露呈して、このケースは、
			// EXPOSE_FIRING と同じものを見ているだけになる。隠す切り替えは、ケースの間、ずっと立っているので、
			// 呼ばれていれば、分隊の側の距離は、一度も出ていない
			if (m_iHiddenHits == 0)
				return "the squad's known enemies were not hidden, so the exposure does not show the shooter's own target";

			// 行動を選んだ時点で、狙っている相手までの距離が取れたか。取れていなくても、2秒おきの見直しが、後から露呈させる
			if (m_iOwnAtSelection == 0)
				return "the shooter's own target was never measured at the moment the attack was selected";

			// 測った先が、実際の敵か。撃つ兵士の位置など、別の点で測ると、いちばん近い敵より、ずっと近い距離になる
			if (m_fOwnMinusNearestM == float.MAX || m_fOwnMinusNearestM < -OWN_TARGET_SLACK_M)
				return "the distance to the shooter's own target is much shorter than the distance to any enemy";

			return string.Empty;
		}

		if (m_sName == "EXPOSE_FIRING_FAR")
		{
			if (Received(SKM_EAlertReason.SHOT_AT))
				return "the squad was shot at although the enemy holds fire";

			if (!Received(SKM_EAlertReason.FIRING))
				return "the squad never fired";

			// 撃つ兵士が狙っている相手までの距離は、分隊が敵を知らなくても、取れる。分隊の側の距離が引かれたことは、別に見る
			if (m_fVoiceFiringEnemyM < 0 || m_fSquadEnemyM < 0)
				return "no soldier fired while the squad knew an enemy, so the distance to a known enemy was never compared";

			if (m_bVoiceSawExposed)
				return "the squad was exposed by firing from outside the exposing range";

			return string.Empty;
		}

		if (!m_bVoicePrepared)
			return "the preparation did not take effect (the squad exposed, the order given)";

		if (m_sName == "EXPOSE_MOVE")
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
}
