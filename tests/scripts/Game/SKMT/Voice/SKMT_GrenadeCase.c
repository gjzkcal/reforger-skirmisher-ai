//! 手りゅう弾と、露呈。破片手りゅう弾を投げた分隊が、投げた時点で、交戦に上がり、露呈しているのを見る (EXPOSE_GRENADE)。
//! 発煙弾は、身を隠すためのもので、攻撃ではないので、投げても、交戦に上がらず、露呈もしないのを見る (EXPOSE_SMOKE)。
//! 銃を撃っても、交戦に上がり、露呈する。どちらのケースも、テスト用の書き換え (Hooks の SCR_AICombatComponent) で、分隊に銃を選ばせない
class SKMT_GrenadeCase : SKMT_Case
{
	// 敵は 150 m 先から歩いてくる。手りゅう弾の届く近さまで来るのを待つ
	protected static const int WATCH_LIMIT_S = 180;
	// 発煙弾を投げた後、2秒おきの見直し (SKM_SquadAlertSensors.Tick) が、何回か回るまで見続ける
	protected static const int SMOKE_AFTER_S = 10;
	protected static const int STEP_S = 1;
	protected static const int HANDS_STEP_MS = 100;

	protected bool m_bSmoke;
	protected int m_iThrown;
	protected int m_iGrenadeSelected;
	protected int m_iOtherSelected;
	protected bool m_bExposedAtThrow;
	protected SKM_EExposeReason m_eReasonAtThrow;
	protected SKM_EAlertStage m_eStageAtThrow;
	protected int m_iThrownAtS = -1;
	protected bool m_bSmokeSent;
	protected bool m_bSawExposed;
	protected bool m_bSawEngaged;
	protected float m_fKnownEnemyAtThrowM = float.MAX;
	protected bool m_bMayFireAtThrow;
	// 兵士が手に持った手りゅう弾と、その兵士。手を離れたかを見る
	protected ref array<IEntity> m_aHeldGrenades = {};
	protected ref array<IEntity> m_aHolders = {};
	protected ref array<IEntity> m_aReleased = {};

	//------------------------------------------------------------------------------------------------
	override void Cleanup()
	{
		// 投げた手りゅう弾は、兵士を消しても残る。破片手りゅう弾が、同じ場所で始まる次のケースの最中に爆発しないように、消す
		m_aReleased.InsertAll(m_aHeldGrenades);
		foreach (IEntity grenade : m_aReleased)
		{
			if (grenade)
				SCR_EntityHelper.DeleteEntityAndChildren(grenade);
		}

		m_aReleased.Clear();
		m_aHeldGrenades.Clear();
		m_aHolders.Clear();
		super.Cleanup();
	}

	//------------------------------------------------------------------------------------------------
	//! フックが、この兵士に、銃を選ばせないかを尋ねる
	bool LimitsWeapons(AIAgent soldier)
	{
		return soldier && m_Group && soldier.GetParentGroup() == m_Group;
	}

	//------------------------------------------------------------------------------------------------
	//! 選ばせない武器の種類。破片手りゅう弾のケースでは、破片手りゅう弾だけを残す。発煙弾のケースでは、攻撃に使う武器を残さない
	array<EWeaponType> GetForbiddenWeapons()
	{
		array<EWeaponType> forbidden = {};
		for (int type = EWeaponType.WT_NONE + 1; type < EWeaponType.WT_COUNT; type++)
		{
			if (m_bSmoke || type != EWeaponType.WT_FRAGGRENADE)
				forbidden.Insert(type);
		}

		return forbidden;
	}

	//------------------------------------------------------------------------------------------------
	//! フックが、分隊の兵士が撃つ行動を選んだときに呼ぶ
	void NoteFiringSelected(notnull AIAgent agent, AIActionBase action)
	{
		if (!LimitsWeapons(agent))
			return;

		SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(agent);
		EWeaponType type = EWeaponType.WT_NONE;
		if (soldier && soldier.m_UtilityComponent && soldier.m_UtilityComponent.m_CombatComponent)
			type = soldier.m_UtilityComponent.m_CombatComponent.GetSelectedWeaponType();

		if (SCR_AIAttackBehavior.Cast(action) && type == EWeaponType.WT_FRAGGRENADE)
			m_iGrenadeSelected++;
		else
			m_iOtherSelected++;

		SKMT_Log.Line(string.Format("GRENADESELECT,t=%1,action=%2,weapon=%3", m_iWatchedS, action.ClassName(), typename.EnumToString(EWeaponType, type)));
	}

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		m_bSmoke = m_sName == "EXPOSE_SMOKE";
		m_Group = SCR_AIGroup.Cast(SpawnAt(GROUP_USSR, GetSite()));
		if (!m_Group)
		{
			Fail("no group");
			return;
		}

		m_Queue.CallLater(StartWatch, 6000);
	}

	//------------------------------------------------------------------------------------------------
	protected void StartWatch()
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility)
		{
			Fail("no utility component");
			return;
		}

		KeepAwake(m_Group);
		if (utility.SKM_GetState().IsExposed() || utility.SKM_GetState().GetStage() >= SKM_EAlertStage.ENGAGED)
		{
			Fail("the squad did not start calm and unexposed");
			return;
		}

		if (!SquadCarriesGrenade())
		{
			Fail("the squad carries no grenade of the needed type");
			return;
		}

		// 敵には撃たせない。撃たれると、手りゅう弾と関わりなく、交戦に上がり、露呈する
		if (!SpawnApproachingEnemy(m_Group.GetCenterOfMass(), true))
			return;

		m_Queue.CallLater(Watch, STEP_S * 1000);
		m_Queue.CallLater(WatchHands, HANDS_STEP_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	//! 要る種類の手りゅう弾を、だれかが持っているか
	protected bool SquadCarriesGrenade()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			if (CarriesGrenade(SCR_ChimeraAIAgent.Cast(agent)))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool CarriesGrenade(SCR_ChimeraAIAgent soldier)
	{
		return soldier && soldier.m_UtilityComponent && soldier.m_UtilityComponent.m_CombatComponent && soldier.m_UtilityComponent.m_CombatComponent.HasWeaponOfType(GetGrenadeType());
	}

	//------------------------------------------------------------------------------------------------
	protected EWeaponType GetGrenadeType()
	{
		if (m_bSmoke)
			return EWeaponType.WT_SMOKEGRENADE;

		return EWeaponType.WT_FRAGGRENADE;
	}

	//------------------------------------------------------------------------------------------------
	//! 手に持った手りゅう弾が、手を離れた時点を、投げた時点と見る。
	// 本体の出来事 (EventHandlerManagerComponent の OnGrenadeThrown と OnProjectileShot) は、専用サーバーの AI の兵士では、
	// 投げても撃っても、届かなかった (1.9.0.42、2026-12-26 に、専用サーバーで確かめた)
	protected void WatchHands()
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility)
			return;

		for (int i = m_aHeldGrenades.Count() - 1; i >= 0; i--)
		{
			IEntity grenade = m_aHeldGrenades[i];
			if (grenade && grenade.GetRootParent() != grenade)
				continue;

			if (grenade)
				m_aReleased.Insert(grenade);

			// 倒れた兵士や、気を失った兵士が落としたものは、投げたと数えない
			if (grenade && m_aHolders[i] && IsConscious(m_aHolders[i]))
				OnThrown(utility, m_aHolders[i]);

			m_aHeldGrenades.Remove(i);
			m_aHolders.Remove(i);
		}

		EWeaponType type = GetGrenadeType();
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			IEntity soldier = agent.GetControlledEntity();
			if (!soldier)
				continue;

			BaseWeaponManagerComponent weapons = BaseWeaponManagerComponent.Cast(soldier.FindComponent(BaseWeaponManagerComponent));
			if (!weapons || !weapons.GetCurrentWeapon() || weapons.GetCurrentWeapon().GetWeaponType() != type)
				continue;

			IEntity held = weapons.GetCurrentWeapon().GetOwner();
			if (held && held.GetRootParent() != held && !m_aHeldGrenades.Contains(held))
			{
				m_aHeldGrenades.Insert(held);
				m_aHolders.Insert(soldier);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 本体の SCR_AIDamageHandling.IsAlive は、気を失った兵士でも真になる
	protected bool IsConscious(notnull IEntity soldier)
	{
		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(soldier.FindComponent(SCR_CharacterControllerComponent));
		return controller && controller.GetLifeState() == ECharacterLifeState.ALIVE;
	}

	//------------------------------------------------------------------------------------------------
	protected void OnThrown(notnull SCR_AIGroupUtilityComponent utility, notnull IEntity soldier)
	{
		m_iThrown++;
		SKMT_Log.Line(string.Format("GRENADETHROWN,t=%1,n=%2", m_iWatchedS, m_iThrown));
		if (m_iThrown > 1)
			return;

		SKM_SquadState state = utility.SKM_GetState();
		m_iThrownAtS = m_iWatchedS;
		m_bExposedAtThrow = state.IsExposed();
		m_eReasonAtThrow = state.GetExposeReason();
		m_eStageAtThrow = state.GetStage();
		m_fKnownEnemyAtThrowM = SKM_Exposure.GetNearestKnownEnemyM(utility, soldier.GetOrigin());
		m_bMayFireAtThrow = SKM_SquadAlertSensors.MayFire(utility);
	}

	//------------------------------------------------------------------------------------------------
	protected void Watch()
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility)
		{
			Fail("the squad vanished before the watch ended");
			return;
		}

		m_iWatchedS += STEP_S;
		KeepAwake(m_EnemyGroup);
		if (m_iWatchedS == ENEMY_MOVE_AT_S)
			SendEnemyTo(m_Group.GetCenterOfMass());

		SKM_SquadState state = utility.SKM_GetState();
		RememberReceived(state);
		if (state.IsExposed())
			m_bSawExposed = true;

		if (state.GetStage() >= SKM_EAlertStage.ENGAGED)
			m_bSawEngaged = true;

		if (m_iWatchedS % CONTACT_STEP_S == 0)
			SKMT_Log.Line(string.Format("GRENADEWATCH,t=%1,stage=%2,exposed=%3,enemy=%4,thrown=%5", m_iWatchedS, typename.EnumToString(SKM_EAlertStage, state.GetStage()), state.IsExposed(), Math.Round(NearestEnemySoldierM(m_Group.GetCenterOfMass())), m_iThrown));

		// 敵を知っている間に投げさせる。知らなければ、発煙弾を攻撃として数える誤りがあっても、露呈しない
		if (m_bSmoke && !m_bSmokeSent && Received(SKM_EAlertReason.ENEMY_FOUND))
			SendSmoke();

		bool settled = m_iThrown > 0;
		if (m_bSmoke)
			settled = settled && m_iWatchedS >= m_iThrownAtS + SMOKE_AFTER_S;

		if (settled || m_iWatchedS >= WATCH_LIMIT_S)
		{
			End();
			return;
		}

		m_Queue.CallLater(Watch, STEP_S * 1000);
	}

	//------------------------------------------------------------------------------------------------
	//! 本体が煙を張らせるとき (SCR_AIActivitySmokeCoverFeature) と同じ命令を、発煙弾を持つ兵士の1人に送る
	protected void SendSmoke()
	{
		AICommunicationComponent comms = m_Group.GetCommunicationComponent();
		if (!comms)
			return;

		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			if (!CarriesGrenade(SCR_ChimeraAIAgent.Cast(agent)))
				continue;

			vector target;
			if (!FindLandPoint(agent.GetControlledEntity().GetOrigin(), 20, target))
				return;

			SCR_AIMessage_ThrowGrenadeTo msg = SCR_AIMessage_ThrowGrenadeTo.Create(target, EWeaponType.WT_SMOKEGRENADE, 0);
			msg.m_fPriorityLevel = SCR_AIActionBase.PRIORITY_BEHAVIOR_THROW_GRENADE;
			msg.SetReceiver(agent);
			comms.RequestBroadcast(msg, agent);
			m_bSmokeSent = true;
			SKMT_Log.Line(string.Format("GRENADESENT,t=%1", m_iWatchedS));
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void End()
	{
		SKMT_Log.Line(string.Format("GRENADE,case=%1,thrown=%2,stageAtThrow=%3,exposedAtThrow=%4,reasonAtThrow=%5,grenadeSelected=%6,otherSelected=%7,knownEnemy=%8,mayFire=%9", m_sName, m_iThrown, typename.EnumToString(SKM_EAlertStage, m_eStageAtThrow), m_bExposedAtThrow, typename.EnumToString(SKM_EExposeReason, m_eReasonAtThrow), m_iGrenadeSelected, m_iOtherSelected, Math.Round(m_fKnownEnemyAtThrowM), m_bMayFireAtThrow));
		string problem = Judge();
		if (problem.IsEmpty())
			Finish();
		else
			Fail(problem);
	}

	//------------------------------------------------------------------------------------------------
	protected string Judge()
	{
		if (Received(SKM_EAlertReason.SHOT_AT))
			return "the squad was shot at although the enemy holds fire";

		if (m_iThrown == 0)
			return "no grenade was thrown";

		// 銃を撃つ行動でも、交戦に上がり、露呈する。混ざると、手りゅう弾で上がったのかを、見分けられない
		if (m_iOtherSelected > 0)
			return "the squad also fired something else, so the result does not show what the grenade does";

		if (m_bSmoke)
		{
			// 撃ってよい分隊で、知っている敵が、撃てば位置を知られる距離の中にいるのでなければ、攻撃として数える誤りがあっても、上がらない
			if (!m_bMayFireAtThrow || m_fKnownEnemyAtThrowM > SKM_AlertTuning.s_fExposeSmallArmsM)
				return "the squad held fire or knew no enemy in range, so the result shows nothing";

			if (m_bSawEngaged || Received(SKM_EAlertReason.FIRING))
				return "throwing smoke raised the squad to engaged";

			if (m_bSawExposed)
				return "throwing smoke exposed the squad";

			if (m_iWatchedS < m_iThrownAtS + SMOKE_AFTER_S)
				return "the smoke was thrown too late to watch what follows";

			return string.Empty;
		}

		if (m_iGrenadeSelected == 0)
			return "the grenade was thrown without the attack behavior, which the mod does not watch";

		if (m_eStageAtThrow != SKM_EAlertStage.ENGAGED || !Received(SKM_EAlertReason.FIRING))
			return "the squad was not engaged when it threw the grenade";

		if (!m_bExposedAtThrow || m_eReasonAtThrow != SKM_EExposeReason.FIRED)
			return "the squad was not exposed when it threw the grenade";

		return string.Empty;
	}
}
