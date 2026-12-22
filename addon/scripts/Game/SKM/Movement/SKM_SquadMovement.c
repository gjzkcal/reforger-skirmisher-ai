//! 警戒以上の段階の分隊に、道路を避けさせる。分隊ごとに1つ持つ。
//! ウェイポイントには触れない。兵士の経路探索に渡す、場所の種類ごとのコストだけを変えるので、目的地も、着く順番も、変わらない
class SKM_SquadMovement
{
	static const ResourceName COSTS_AVOID_ROADS = "{6B2E8D41A7C35FC0}Configs/SKM/AreaCosts_AvoidRoads.conf";
	// 本体の既定のコストと、同じ値。空の設定や、項目のない設定を渡しても、既定のコストには戻らず、最短の道筋になった
	// (1.9.0.37、2026-12-22、専用サーバー)。値は、本体の ArmaReforger.gproj の、NavmeshProjectConfig Soldiers から取った
	static const ResourceName COSTS_VANILLA = "{6B2E8D41A7C35FC1}Configs/SKM/AreaCosts_Vanilla.conf";

	// 分隊に後から加わった兵士と、構えを変えられない行動をしていた兵士のために、段階が変わらない間も、見直す
	protected static const float UPDATE_INTERVAL_MS = 2000;

	protected float m_fNextUpdateMs;
	protected bool m_bAvoidsRoads;
	protected ref SCR_AIGroupFormationSetting m_Formation;
	// 変える前から、同じ隊形だったか。シナリオが指定した隊形を、戻すときに消さないため
	protected bool m_bSameFormationBefore;
	protected bool m_bSameHandlerFormationBefore;

	//------------------------------------------------------------------------------------------------
	bool AvoidsRoads()
	{
		return m_bAvoidsRoads;
	}

	//------------------------------------------------------------------------------------------------
	//! 本体が、分隊の行動を選び直すたびに呼ぶ (1秒に数回)。
	//! \param starting 本体が、これから、この行動を最初から始めるか
	//! \return 今の移動を、最初から組み立て直す必要があるか
	bool Update(notnull SCR_AIGroupUtilityComponent utility, SCR_AIActionBase activity, bool starting, float nowMs)
	{
		// 行動が始まるときは、間引かない。道筋を計算する前にコストを渡せば、組み立て直さずに済む
		if ((nowMs < m_fNextUpdateMs && !starting) || !Replication.IsServer() || !utility.m_Owner)
			return false;

		m_fNextUpdateMs = nowMs + UPDATE_INTERVAL_MS;

		bool avoid = ShouldAvoidRoads(utility, activity);
		array<AIAgent> agents = {};
		utility.m_Owner.GetAgents(agents);
		bool anyInVehicle = false;
		foreach (AIAgent agent : agents)
		{
			SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(agent);
			if (!soldier)
				continue;

			// 休止している兵士にも渡す。切り替わるときの1回だけで、起きてから渡すと、最初の道筋に間に合わない
			if (soldier.m_SKM_bAvoidsRoads != avoid)
				SetAvoidsRoads(soldier, avoid);

			if (soldier.m_InfoComponent && soldier.m_InfoComponent.HasUnitState(EUnitState.IN_VEHICLE))
				anyInVehicle = true;
			else
				UpdateWeapon(soldier, avoid);
		}

		if (avoid == m_bAvoidsRoads)
			return false;

		m_bAvoidsRoads = avoid;
		SetFormation(utility, avoid);

		// 移動の途中でコストを変えても、今の道筋は変わらない。移動を組み立て直すと、道筋も計算し直される。
		// 車両に乗っている兵士がいる間は、組み立て直さない。本体は、移動を組み立てるときに、車両の乗り降りも決め直す。
		// 後で全員が降りても、やり直さない。降りた分隊を、また車両に乗せることがあるため
		bool restart = !starting && !anyInVehicle && activity && activity.IsInherited(SCR_AIMoveActivity) && activity.GetActionState() == EAIActionState.RUNNING;
		SKM_Log.Line(string.Format("MOVEMENT,AVOID_ROADS,on=%1,restart=%2,squad=%3", avoid, restart, utility.m_Owner));
		return restart;
	}

	//------------------------------------------------------------------------------------------------
	protected bool ShouldAvoidRoads(notnull SCR_AIGroupUtilityComponent utility, SCR_AIActionBase activity)
	{
		if (!SKM_Settings.Get().m_bMovement || utility.SKM_GetState().GetStage() < SKM_EAlertStage.WARY)
			return false;

		// プレイヤーの分隊の AI は、移動を命じられている間だけ、道筋を選ぶ。プレイヤーに付いて歩いている間に道路を避けると、
		// 道路を歩くプレイヤーから、離れてしまう
		if (utility.m_Owner.IsSlave() || utility.m_Owner.GetPlayerCount(true) > 0)
			return activity && activity.IsInherited(SCR_AIMoveActivity);

		// AI だけの分隊が、護衛などで、プレイヤーに付いて歩く間も、同じ理由で、本体のままにする
		SCR_AIFollowActivity follow = SCR_AIFollowActivity.Cast(activity);
		return !follow || !IsPlayer(follow.m_Entity.m_Value);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsPlayer(IEntity entity)
	{
		return entity && SCR_PossessingManagerComponent.GetPlayerIdFromControlledEntity(entity) > 0;
	}

	//------------------------------------------------------------------------------------------------
	protected void SetAvoidsRoads(notnull SCR_ChimeraAIAgent soldier, bool avoid)
	{
		IEntity body = soldier.GetControlledEntity();
		if (!body)
			return;

		AIPathfindingComponent pathfinding = AIPathfindingComponent.Cast(body.FindComponent(AIPathfindingComponent));
		if (!pathfinding)
			return;

		if (avoid)
			pathfinding.SetAreaCosts(COSTS_AVOID_ROADS);
		else
			pathfinding.SetAreaCosts(FindOriginalCosts(body));

		soldier.m_SKM_bAvoidsRoads = avoid;
	}

	//------------------------------------------------------------------------------------------------
	// 隊形の移動の Behavior Tree (KeepInFormation.bt) は、武器の構えを決めない (1.9.0.37、2026-12-22 に読んで確かめた)。
	// その前の行動が下ろしたままになるので、移動している間に、何度か見直す。
	// ほかの行動 (治療、乗車など) は、自分で構えを決めるので、触らない
	protected void UpdateWeapon(notnull SCR_ChimeraAIAgent soldier, bool raise)
	{
		if ((!raise && !soldier.m_SKM_bRaisedWeapon) || !soldier.m_UtilityComponent || !soldier.m_InfoComponent)
			return;

		// 休止している兵士と、意識のない兵士には、最後に選んだ行動が残っている。それを読むと、倒れた兵士に、構えさせようとする
		if (soldier.GetLOD() >= AIAgent.GetMaxLOD() || soldier.m_InfoComponent.HasUnitState(EUnitState.UNCONSCIOUS))
			return;

		// ゲームマスターが乗り移った兵士の構えは、操作している人が決める
		ChimeraCharacter body = ChimeraCharacter.Cast(soldier.GetControlledEntity());
		if (!body || !body.GetCharacterController() || IsPlayer(body))
			return;

		CharacterControllerComponent controller = body.GetCharacterController();
		if (!raise && !controller.IsWeaponRaised())
		{
			soldier.m_SKM_bRaisedWeapon = false;
			return;
		}

		AIActionBase action = soldier.m_UtilityComponent.GetCurrentAction();
		if (!action)
			return;

		// 下ろすのは、待機の間にも行う。段階が下がったときに、待機や、ほかの行動をしていた兵士が、構えたまま歩き続けるため
		bool inFormation = action.IsInherited(SCR_AIMoveInFormationBehavior);
		if (!inFormation && (raise || !action.IsInherited(SCR_AIIdleBehavior)))
			return;

		if (controller.IsWeaponRaised() != raise)
			SetWeaponRaised(soldier, controller, raise);

		// 下ろすときは、印を残す。頼んだとおりに下りたことを、次の見直しで見てから、消す
		if (raise)
			soldier.m_SKM_bRaisedWeapon = true;
	}

	//------------------------------------------------------------------------------------------------
	protected void SetWeaponRaised(notnull SCR_ChimeraAIAgent soldier, notnull CharacterControllerComponent controller, bool raise)
	{
		controller.SetWeaponRaised(raise);
	}

	//------------------------------------------------------------------------------------------------
	//! 平時に戻すときのコスト。今のコストを読む手段が、本体のスクリプトにないため (1.9.0.37、2026-12-22)、兵士の prefab から読む。
	//! 本体の兵士の prefab には書かれていないが、ほかの Mod が書いていることがある
	protected ResourceName FindOriginalCosts(notnull IEntity body)
	{
		EntityPrefabData prefabData = body.GetPrefabData();
		if (!prefabData)
			return COSTS_VANILLA;

		IEntityComponentSource source = SCR_BaseContainerTools.FindComponentSource(IEntitySource.Cast(prefabData.GetPrefab()), AIPathfindingComponent);
		ResourceName costs;
		if (source)
			source.Get("AreaCosts", costs);

		if (costs.IsEmpty())
			return COSTS_VANILLA;

		return costs;
	}

	//------------------------------------------------------------------------------------------------
	// 縦に並び、道の両側に分かれる隊形。ウェイポイント、命令、シナリオ、ゲームマスターの設定が隊形を指定していれば、
	// そちらが優先される (BEHAVIOR は、それらより低い)
	protected void SetFormation(notnull SCR_AIGroupUtilityComponent utility, bool staggered)
	{
		SCR_AIGroupSettingsComponent settings = SCR_AIGroupSettingsComponent.Cast(utility.m_Owner.FindComponent(SCR_AIGroupSettingsComponent));
		if (!settings)
			return;

		if (m_Formation)
			settings.RemoveSetting(m_Formation);

		m_Formation = null;
		AIFormationComponent formation = AIFormationComponent.Cast(utility.m_Owner.FindComponent(AIFormationComponent));
		AIGroupMovementComponent movement = AIGroupMovementComponent.Cast(utility.m_Owner.FindComponent(AIGroupMovementComponent));
		if (!staggered)
		{
			RestoreFormation(settings, formation, movement);
			return;
		}

		m_bSameFormationBefore = formation && IsStaggered(formation.GetFormation());
		m_bSameHandlerFormationBefore = movement && IsStaggered(movement.GetFormationDefinition(AIGroupMovementComponent.DEFAULT_HANDLER_ID));
		m_Formation = SCR_AIGroupFormationSetting.Create(SCR_EAISettingOrigin.BEHAVIOR, SCR_EAIGroupFormation.StaggeredColumn);
		settings.AddSetting(m_Formation, false);
	}

	//------------------------------------------------------------------------------------------------
	// 設定を外すだけでは、隊形は戻らない。本体が設定を隊形に写すのは、移動の行動が始まるときだけ (SCR_AISetGroupFormation) なので、
	// 移動の後に、付いて歩く、守る、などの行動に移った分隊では、変えた隊形が残る (1.9.0.37、2026-12-22 に読んで確かめた)。
	// 書き戻すのは、本体の移動の行動が書くのと同じ値
	protected void RestoreFormation(notnull SCR_AIGroupSettingsComponent settings, AIFormationComponent formation, AIGroupMovementComponent movement)
	{
		SCR_AIGroupFormationSettingBase current = SCR_AIGroupFormationSettingBase.Cast(settings.GetCurrentSetting(SCR_AIGroupFormationSettingBase));
		if (formation && !m_bSameFormationBefore && IsStaggered(formation.GetFormation()))
			formation.SetFormation(VanillaFormation(current, 0));

		if (!movement || m_bSameHandlerFormationBefore)
			return;

		for (int id = 0; movement.GetMoveHandlerAgentCount(id) != -1; id++)
		{
			if (IsStaggered(movement.GetFormationDefinition(id)))
				movement.SetFormationDefinition(id, VanillaFormation(current, id));
		}
	}

	//------------------------------------------------------------------------------------------------
	protected string VanillaFormation(SCR_AIGroupFormationSettingBase setting, int handlerId)
	{
		SCR_EAIGroupFormation formation = SCR_EAIGroupFormation.Wedge;
		if (setting)
			formation = setting.GetFormation(handlerId, formation);

		return typename.EnumToString(SCR_EAIGroupFormation, formation);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsStaggered(AIFormationDefinition formation)
	{
		return formation && formation.GetName() == typename.EnumToString(SCR_EAIGroupFormation, SCR_EAIGroupFormation.StaggeredColumn);
	}
}
