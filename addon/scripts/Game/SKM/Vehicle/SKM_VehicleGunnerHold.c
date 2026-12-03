//! 動けなくなった、武装のある車両の銃手を、分隊の警戒の段階が高い間、車内に留める。
//! 本体は、分隊が移動を組み立てるときに、動けない車両の全員に、降車を伝える (SCR_AILeaveStaticVehicles)。
//! この Mod は、その依頼を、銃手だけが断る。運転手と、運ばれている歩兵は、本体のとおりに降りて、分隊と進む。
//! 段階が、警戒以下に下がったら、断った依頼を出し直して、銃手も降ろす。銃手が、敵のいない場所に、1人で残り続けないようにするため
class SKM_VehicleGunnerHold
{
	// 降りた銃手が、分隊長から、これより離れていたら、分隊長のところへ向かわせる
	protected static const float REJOIN_MIN_M = 15;
	// 降車を出し直してから、この時間がたっても車内にいる銃手は、追うのをやめる
	protected static const float REJOIN_GIVE_UP_MS = 30000;

	//------------------------------------------------------------------------------------------------
	//! この兵士が、今、銃手として車内に残るべきか
	static bool ShouldStay(AIAgent agent)
	{
		if (!agent || !Replication.IsServer() || !SKM_Settings.Get().m_bVehicle)
			return false;

		SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(agent);
		if (!soldier || !soldier.m_InfoComponent || !soldier.m_InfoComponent.HasUnitState(EUnitState.IN_TURRET))
			return false;

		SCR_AIGroup group = SCR_AIGroup.Cast(agent.GetParentGroup());
		if (!group)
			return false;

		SCR_AIGroupUtilityComponent utility = group.GetGroupUtilityComponent();
		if (!utility || utility.SKM_GetState().GetStage() < SKM_EAlertStage.CONTACT_NEAR)
			return false;

		return IsImmobileButArmed(FindVehicleOf(utility, agent));
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊が、この車両に、銃手を留める状態か。兵士ごとではなく、車両について答える
	static bool IsHolding(notnull SCR_AIGroupUtilityComponent utility, SCR_AIGroupVehicle vehicle)
	{
		if (!Replication.IsServer() || !SKM_Settings.Get().m_bVehicle)
			return false;

		return utility.SKM_GetState().GetStage() >= SKM_EAlertStage.CONTACT_NEAR && IsImmobileButArmed(vehicle);
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士が、降車の依頼を断るか。断るときは、段階が下がった後で出し直せるように、分隊に覚えさせる
	static bool RefuseLeaveOrder(AIAgent agent)
	{
		if (!ShouldStay(agent))
			return false;

		SCR_AIGroup group = SCR_AIGroup.Cast(agent.GetParentGroup());
		if (group.GetGroupUtilityComponent().SKM_GetState().NoteHeldGunner(agent))
			SKM_Log.Line("VEHICLE,GUNNER_STAY");

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊の段階を更新した後に呼ぶ。段階が、警戒以下に下がっていれば、留めていた銃手に、降車を出し直す
	static void Update(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadState state, float nowMs)
	{
		if (!utility.m_Owner)
			return;

		AICommunicationComponent comms = utility.m_Owner.GetCommunicationComponent();
		if (!comms)
			return;

		SendToSquad(utility, state, comms, nowMs);
		if (!state.HasHeldGunners() || state.GetStage() >= SKM_EAlertStage.CONTACT_NEAR)
			return;

		array<AIAgent> gunners = {};
		state.TakeHeldGunners(gunners);

		int released;
		foreach (AIAgent gunner : gunners)
		{
			// 留めた後に、倒れた兵士と、ほかの理由で降りた兵士には、出さない
			if (!gunner)
				continue;

			SCR_AIGroupVehicle vehicle = FindVehicleOf(utility, gunner);
			if (!vehicle || !vehicle.GetEntity())
				continue;

			SCR_AIMessageHandling.SendDismountMessage(gunner, vehicle.GetEntity(), released, null, comms, "SKM_VehicleGunnerHold");
			state.NoteRejoiningGunner(gunner, nowMs);
			released++;
		}

		if (released > 0)
			SKM_Log.Line(string.Format("VEHICLE,GUNNER_RELEASE,reason=calm,gunners=%1", released));
	}

	//------------------------------------------------------------------------------------------------
	// 降りた銃手を、分隊長のところへ向かわせる。分隊が、すでに目的地に着いて、移動を終えていると、後から降りた兵士は、
	// 車両のそばに立ったままになる (2026-12-03 に、専用サーバーで起きた。40秒の間、車両から 2 m)。
	// 車内にいる間は、伝えない。本体は、車内の兵士への移動の依頼を、「降りて、用が済んだら、同じ席に戻る」に組み替える
	// (SCR_AIUtilityComponent.WrapBehaviorOutsideOfVehicle。1.9.0.37、2026-12-03 に読んで確かめた)
	protected static void SendToSquad(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadState state, notnull AICommunicationComponent comms, float nowMs)
	{
		array<AIAgent> gunners = state.GetRejoiningGunners();
		if (gunners.IsEmpty())
			return;

		bool giveUp = nowMs - state.GetRejoinSinceMs() > REJOIN_GIVE_UP_MS;
		IEntity leader = utility.m_Owner.GetLeaderEntity();
		for (int i = gunners.Count() - 1; i >= 0; i--)
		{
			SCR_ChimeraAIAgent gunner = SCR_ChimeraAIAgent.Cast(gunners[i]);
			if (!gunner || !gunner.m_InfoComponent || giveUp)
			{
				gunners.Remove(i);
				continue;
			}

			if (gunner.m_InfoComponent.HasUnitState(EUnitState.IN_VEHICLE))
				continue;

			gunners.Remove(i);
			IEntity soldier = gunner.GetControlledEntity();
			if (!soldier || !leader || soldier == leader)
				continue;

			if (vector.DistanceXZ(soldier.GetOrigin(), leader.GetOrigin()) < REJOIN_MIN_M)
				continue;

			SCR_AIMessageHandling.SendMoveMessage(gunner, leader, null, comms, "SKM_VehicleGunnerHold");
			SKM_Log.Line("VEHICLE,GUNNER_REJOIN");
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 動けないが、銃座があり、燃えてもいない車両か。
	//! 「武装が使えるか」を判定する仕組みは、本体に見つかっていない (1.9.0.37、2026-12-03 に、本体のスクリプトを検索して確かめた)。
	//! 銃座があることと、銃手が席にいることで、代えている。銃手が席にいることは、呼び出す側が見る
	protected static bool IsImmobileButArmed(SCR_AIGroupVehicle vehicle)
	{
		if (!vehicle || vehicle.IsStatic() || !vehicle.HasWeapon())
			return false;

		IEntity entity = vehicle.GetEntity();
		if (!entity)
			return false;

		// 「動けない」は、移動系の損傷だけで見る。本体の CanMove は、燃えている車両でも偽になる。
		// 燃えている車両と、着火しかけの車両には、留めない
		if (SCR_AIVehicleUsability.VehicleCanMove(entity))
			return false;

		return !SCR_AIVehicleUsability.VehicleIsOnFire(entity) && !SKM_VehicleFire.IsAboutToBurn(entity);
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士が乗っている車両の、分隊の側の記録。車両に乗っていないか、分隊が使っている車両でなければ、null
	protected static SCR_AIGroupVehicle FindVehicleOf(notnull SCR_AIGroupUtilityComponent utility, notnull AIAgent agent)
	{
		if (!utility.m_VehicleMgr)
			return null;

		BaseCompartmentSlot slot;
		IEntity seatOwner = SCR_AICompartmentHandling.GetAgentVehicleAndCompartment(agent, slot);
		if (!seatOwner)
			return null;

		// 銃座の席は、車体ではなく、銃座のエンティティに付いていることがある。本体と同じ探し方で、車両まで上る
		IEntity vehicleEntity;
		SCR_AIVehicleUsageComponent usage = SCR_AIVehicleUsageComponent.FindOnNearestParent(seatOwner, vehicleEntity);
		if (!usage)
			return null;

		return utility.m_VehicleMgr.FindVehicle(usage);
	}
}
