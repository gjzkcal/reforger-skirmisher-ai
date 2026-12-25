//! 分隊の判断の中心になるコンポーネントに、この Mod の状態を持たせる
modded class SCR_AIGroupUtilityComponent
{
	protected ref SKM_SquadState m_SKM_State;
	protected ref SKM_SquadAlertSensors m_SKM_Sensors;
	protected ref SKM_VehicleGunnerHold m_SKM_GunnerHold;
	protected ref SKM_SquadMovement m_SKM_Movement;
	protected ref SKM_SquadHidingSpots m_SKM_HidingSpots;
	protected ref SKM_SquadBounds m_SKM_Bounds;
	protected ref SKM_SquadEngage m_SKM_Engage;

	//------------------------------------------------------------------------------------------------
	//! この分隊の状態。最初に呼ばれたときに作る
	SKM_SquadState SKM_GetState()
	{
		if (!m_SKM_State)
			m_SKM_State = new SKM_SquadState();

		// 分隊のエンティティが決まる前に、状態が作られることがある。ログの名前は、決まってから付ける
		if (m_Owner && !m_SKM_State.HasLabel())
			m_SKM_State.SetLabel(m_Owner.ToString());

		return m_SKM_State;
	}

	//------------------------------------------------------------------------------------------------
	//! この分隊が、動けない車両に留めている銃手の記録。最初に呼ばれたときに作る
	SKM_VehicleGunnerHold SKM_GetGunnerHold()
	{
		if (!m_SKM_GunnerHold)
			m_SKM_GunnerHold = new SKM_VehicleGunnerHold();

		return m_SKM_GunnerHold;
	}

	//------------------------------------------------------------------------------------------------
	//! この分隊の、道筋の選び方。最初に呼ばれたときに作る
	SKM_SquadMovement SKM_GetMovement()
	{
		if (!m_SKM_Movement)
			m_SKM_Movement = new SKM_SquadMovement();

		return m_SKM_Movement;
	}

	//------------------------------------------------------------------------------------------------
	//! この分隊が、兵士に割り当てる、身を隠せる場所。最初に呼ばれたときに作る
	SKM_SquadHidingSpots SKM_GetHidingSpots()
	{
		if (!m_SKM_HidingSpots)
			m_SKM_HidingSpots = new SKM_SquadHidingSpots(this);

		return m_SKM_HidingSpots;
	}

	//------------------------------------------------------------------------------------------------
	//! この分隊の、区切った移動。最初に呼ばれたときに作る
	SKM_SquadBounds SKM_GetBounds()
	{
		if (!m_SKM_Bounds)
			m_SKM_Bounds = new SKM_SquadBounds();

		return m_SKM_Bounds;
	}

	//------------------------------------------------------------------------------------------------
	//! この分隊の、交戦の始まりの動き。最初に呼ばれたときに作る
	SKM_SquadEngage SKM_GetEngage()
	{
		if (!m_SKM_Engage)
			m_SKM_Engage = new SKM_SquadEngage();

		return m_SKM_Engage;
	}

	//------------------------------------------------------------------------------------------------
	//! プレイヤーが入っている分隊か、プレイヤーが指揮する AI の分隊か
	bool SKM_IsPlayerSquad()
	{
		return m_Owner && (m_Owner.IsSlave() || m_Owner.GetPlayerCount(true) > 0);
	}

	//------------------------------------------------------------------------------------------------
	//! 段階を上げるきっかけを、この分隊に伝える
	void SKM_Stimulate(SKM_EAlertStage stage, SKM_EAlertReason reason)
	{
		// 軍事の陣営でない分隊 (民間人など) は、段階を上げない。本体は、その分隊では、銃声や至近弾が敵のものかを見ないので、
		// 味方の射撃でも、きっかけが届く。敵の一覧も更新しないので、敵を見つけた、というきっかけは届かない
		if (!IsMilitary())
			return;

		float nowMs = GetGame().GetWorld().GetWorldTime();
		SKM_GetState().Stimulate(stage, reason, nowMs);
		SKM_AlertEvents.OnStimulated(this, stage, reason, nowMs);
	}

	//------------------------------------------------------------------------------------------------
	// 本体が、分隊の行動を選び直すたびに呼ぶ (1秒に数回)。段階の更新を、ここに乗せる。
	// 本体の、知覚を更新する処理の中に入れないのは、そちらが、軍事の陣営でない分隊や、敵のまとまりを知らない分隊では、
	// 動かないため。段階は、敵を知らない間にも、時間で下げる必要がある。
	// 段階の上げ下げは、設定の切り替えに関わらず、常に行う。段階そのものは、AI の動きを変えない。
	// 動きを変えるのは、段階を読む側の機能で、設定は、そちらが見る
	override SCR_AIActionBase EvaluateActivity(out bool restartActivity)
	{
		SCR_AIActionBase activity = super.EvaluateActivity(restartActivity);

		if (!m_SKM_Sensors)
			m_SKM_Sensors = new SKM_SquadAlertSensors();

		float nowMs = GetGame().GetWorld().GetWorldTime();
		m_SKM_Sensors.Tick(this, nowMs);

		if (SKM_GetEngage().Update(this, activity, restartActivity, nowMs))
			restartActivity = true;

		// 本体も、移動の途中で隊員が加わると、同じ値を返して、今の行動を最初からやり直す
		if (SKM_GetMovement().Update(this, activity, restartActivity, nowMs))
			restartActivity = true;

		if (SKM_GetBounds().Update(this, activity, restartActivity, nowMs))
			restartActivity = true;

		return activity;
	}

	//------------------------------------------------------------------------------------------------
	// 指定された撃ち方 (m_eCombatModeExternal) には触れない。命令と同じ所に入り、戻すときに、途中で出た命令を消しうる
	override void EvaluateCombatMode()
	{
		super.EvaluateCombatMode();
		if (m_eCombatModeExternal == EAIGroupCombatMode.FIRE_AT_WILL && SKM_GetEngage().HoldsFire())
			m_eCombatModeActual = EAIGroupCombatMode.HOLD_FIRE;
	}

	//------------------------------------------------------------------------------------------------
	override void SetCombatMode(EAIGroupCombatMode combatMode)
	{
		super.SetCombatMode(combatMode);
		if (Replication.IsServer())
			SKM_GetEngage().OnCombatModeOrdered(this, combatMode, GetGame().GetWorld().GetWorldTime());
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAgentLifeStateChanged(AIAgent incapacitatedAgent, SCR_AIInfoComponent infoIncap, IEntity vehicle, ECharacterLifeState lifeState)
	{
		super.OnAgentLifeStateChanged(incapacitatedAgent, infoIncap, vehicle, lifeState);
		// 本体は、分隊を抜けた兵士の通知を、外さない。別の分隊の兵士になっていても届く (1.9.0.37、2026-12-25 に読んで確かめた)
		if (!incapacitatedAgent || incapacitatedAgent.GetParentGroup() != m_Owner)
			return;

		SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(incapacitatedAgent);
		if (soldier && lifeState == ECharacterLifeState.ALIVE)
			soldier.m_SKM_bDown = false;

		if (lifeState == ECharacterLifeState.ALIVE || !Replication.IsServer())
			return;

		// 乗り物の中で撃たれた分隊の動きは、車両の側で決める。印は付ける。車外に出された後に死んだときに、新しく倒れたと数えないため
		if (vehicle && soldier)
			soldier.m_SKM_bDown = true;
		else if (!vehicle)
			SKM_GetEngage().OnSoldierDown(this, soldier, GetGame().GetWorld().GetWorldTime());
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnAgentRemoved(SCR_AIGroup group, AIAgent agent)
	{
		super.OnAgentRemoved(group, agent);
		// 死んだときは、状態が変わった通知 (OnAgentLifeStateChanged) が、届かないことがある (1.9.0.37、2026-12-25 に、専用サーバーで
		// 確かめた)。分隊から外れるほうは、届く
		if (!agent || !Replication.IsServer())
			return;

		IEntity body = agent.GetControlledEntity();
		if (!body)
			return;

		if (SCR_AIDamageHandling.IsAlive(body))
			SKM_GetEngage().OnSoldierLeft(this, SCR_ChimeraAIAgent.Cast(agent));
		else if (!CompartmentAccessComponent.GetVehicleIn(body))
			SKM_GetEngage().OnSoldierDown(this, SCR_ChimeraAIAgent.Cast(agent), GetGame().GetWorld().GetWorldTime());
	}

	//------------------------------------------------------------------------------------------------
	// 本体が、分隊の知らなかった敵を、新しく知ったときに呼ぶ。姿を見た敵のほか、音で気づいた敵でも呼ばれる。
	// 銃声で先に知っていた相手では、呼ばれない (その場合は、銃声の側で段階を上げている)
	override void OnEnemyDetectedFiltered(SCR_AIGroup group, SCR_AITargetInfo target, AIAgent reporter)
	{
		super.OnEnemyDetectedFiltered(group, target, reporter);
		SKM_AlertEvents.OnEnemyFound(this);
	}
}
