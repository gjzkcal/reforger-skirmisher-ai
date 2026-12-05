//! 車内に留めている銃手の記録。留めたときの車両を一緒に覚える。兵士は、その後に、別の車両に乗り換えることがある
class SKM_HeldGunner
{
	AIAgent m_Gunner;
	IEntity m_Vehicle;
	// 降車を、最後に伝えた時刻。まだ伝えていなければ、負の値
	float m_fLastDismountMs = -1;
	// 降車を伝えていないのに、銃座の外にいるのを、最初に見た時刻。銃座にいる間は、負の値
	float m_fOutsideSinceMs = -1;
}

//! 動けなくなった、武装のある車両の銃手を、分隊の警戒の段階が高い間、車内に留める。分隊ごとに1つ持つ。
//! 本体は、分隊が移動を組み立てるときに、動けない車両の全員に、降車を伝える (SCR_AILeaveStaticVehicles)。
//! この Mod は、その依頼を、銃手にだけ届けない。運転手と、運ばれている歩兵は、本体のとおりに降りて、分隊と進む。
//! 留めた後は、2秒おきに、留める条件を見直す。車両が燃え始めたら、段階に関わらず降ろす。
//! 段階が、警戒以下に下がり、分隊が車両から離れていたら (ほかに、意識のある兵士がいないときも)、降ろして、分隊のところへ向かわせる。
//! 銃手が、敵のいない場所に、1人で残り続けないようにするため。分隊が車両のそばにいる間は、銃座に残す
class SKM_VehicleGunnerHold
{
	// 分隊が、車両から、これより離れていたら、「分隊は先へ進んだ」と見る。降りた銃手を、分隊長のところへ向かわせるかも、同じ距離で決める
	static const float SQUAD_AWAY_M = 15;
	// 降車を伝えても、車内にいる銃手に、伝え直すまでの時間。意識のない兵士は、依頼を受け取れない
	protected static const float RESEND_MS = 10000;
	// 自分で銃座を降りた銃手が、戻るのを待つ時間
	protected static const float OUTSIDE_KEEP_MS = 60000;

	// 本体の「動けない車両から降ろす」処理が、依頼を送っている間に、届けなかった兵士。その処理が、待つ相手から外すのに使う
	protected static ref array<AIAgent> s_aRefused = {};

	protected ref array<ref SKM_HeldGunner> m_aHeld = {};
	protected string m_sLastReleaseReason;
	protected int m_iRejoinCount;

	//------------------------------------------------------------------------------------------------
	//! この兵士が、今、銃手として車内に残るべきか
	static bool ShouldStay(AIAgent agent)
	{
		if (!agent || !Replication.IsServer() || !SKM_Settings.Get().m_bVehicle)
			return false;

		// 意識のない兵士は、留めない。依頼を受け取れないので、留めても、解くときに降ろせない
		SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(agent);
		if (!soldier || !soldier.m_InfoComponent || !soldier.m_InfoComponent.HasUnitState(EUnitState.IN_TURRET) || soldier.m_InfoComponent.HasUnitState(EUnitState.UNCONSCIOUS))
			return false;

		SCR_AIGroupUtilityComponent utility = FindSquadOf(agent);
		if (!utility || !IsAiOnlySquad(utility) || utility.SKM_GetState().GetStage() < SKM_EAlertStage.CONTACT_NEAR)
			return false;

		return IsImmobileButArmed(FindVehicleOf(utility, agent));
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士に、本体の「動けない車両から降りる」依頼を、届けないか。届けないときは、後で条件を見直せるように、分隊に覚えさせる
	static bool RefuseLeaveOrder(AIAgent agent)
	{
		if (!ShouldStay(agent))
			return false;

		SCR_AIGroupUtilityComponent utility = FindSquadOf(agent);
		SCR_AIGroupVehicle vehicle = FindVehicleOf(utility, agent);
		utility.SKM_GetGunnerHold().Note(agent, vehicle.GetEntity());
		s_aRefused.Insert(agent);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 前に呼んでから今までに、依頼を届けなかった兵士を、渡して、忘れる
	static void TakeRefused(notnull array<AIAgent> outRefused)
	{
		outRefused.Copy(s_aRefused);
		s_aRefused.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊が、この車両に、今、銃手を留めているか。留めるべき銃手が、実際に銃座にいるときだけ、真
	static bool IsHolding(notnull SCR_AIGroupUtilityComponent utility, SCR_AIGroupVehicle vehicle)
	{
		// 本体は、運転手を送る処理が動く間、0.1秒おきに、車両ごとに、これを呼ぶ。
		// ほとんどの車両は、動けるので、先に車両の側を見て、兵士を1人ずつ調べずに済ませる
		if (!utility.m_Owner || !IsImmobileButArmed(vehicle))
			return false;

		array<AIAgent> agents = {};
		utility.m_Owner.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			if (ShouldStay(agent) && FindVehicleOf(utility, agent) == vehicle)
				return true;
		}

		// 本体が、留めている銃手を、一時的に銃座から降ろしている間 (下の Review のコメント) も、運転手を送らせない。
		// その間に、分隊が移動を組み立てると、降りた兵士が、動けない車両の運転席へ送られて、また降ろされる
		return utility.SKM_GetState().GetStage() >= SKM_EAlertStage.CONTACT_NEAR && utility.SKM_GetGunnerHold().IsAwaitingReturn(vehicle.GetEntity());
	}

	//------------------------------------------------------------------------------------------------
	//! この車両に留めた銃手が、降車を伝えられていないのに、銃座の外にいて、戻るのを待っているか
	protected bool IsAwaitingReturn(IEntity vehicle)
	{
		foreach (SKM_HeldGunner held : m_aHeld)
		{
			if (held.m_Vehicle == vehicle && held.m_fLastDismountMs < 0 && held.m_fOutsideSinceMs >= 0)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	bool HasHeld()
	{
		return !m_aHeld.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	//! この Mod が、留めた銃手に、最後に降車を伝えた理由。伝えたことがなければ、空の文字列。
	//! 銃手が降りた、という結果だけでは、本体が別の理由 (火のダメージなど) で降ろした場合と、見分けられない
	string GetLastReleaseReason()
	{
		return m_sLastReleaseReason;
	}

	//------------------------------------------------------------------------------------------------
	//! この Mod が、降りた銃手を、分隊のところへ向かわせた回数。
	//! 銃手が分隊のそばに来た、という結果だけでは、本体の隊形の移動で付いて行った場合と、見分けられない
	int GetRejoinCount()
	{
		return m_iRejoinCount;
	}

	//------------------------------------------------------------------------------------------------
	protected void Note(AIAgent gunner, IEntity vehicle)
	{
		foreach (SKM_HeldGunner known : m_aHeld)
		{
			if (known.m_Gunner == gunner)
			{
				// 留め直した。降車を伝えた後に、段階が上がり直したときに通る
				known.m_Vehicle = vehicle;
				known.m_fLastDismountMs = -1;
				known.m_fOutsideSinceMs = -1;
				return;
			}
		}

		SKM_HeldGunner held = new SKM_HeldGunner();
		held.m_Gunner = gunner;
		held.m_Vehicle = vehicle;
		m_aHeld.Insert(held);
		SKM_Log.Line("VEHICLE,GUNNER_STAY");
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊の段階を更新した後に、2秒おきに呼ぶ。留めている銃手ごとに、留める条件を見直す
	void Update(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadState state, float nowMs)
	{
		if (m_aHeld.IsEmpty() || !utility.m_Owner)
			return;

		// 留めた後に、設定が切られたら、本体の動きに戻す。降車は、伝えない
		if (!SKM_Settings.Get().m_bVehicle)
		{
			m_aHeld.Clear();
			return;
		}

		AICommunicationComponent comms = utility.m_Owner.GetCommunicationComponent();
		if (!comms)
			return;

		for (int i = m_aHeld.Count() - 1; i >= 0; i--)
		{
			if (!Review(utility, state, comms, m_aHeld[i], nowMs))
				m_aHeld.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 留めている銃手の1人を見直す。覚えておく必要がなくなったら、偽を返す
	protected bool Review(notnull SCR_AIGroupUtilityComponent utility, notnull SKM_SquadState state, notnull AICommunicationComponent comms, notnull SKM_HeldGunner held, float nowMs)
	{
		SCR_ChimeraAIAgent gunner = SCR_ChimeraAIAgent.Cast(held.m_Gunner);
		if (!gunner || !gunner.m_InfoComponent || !held.m_Vehicle)
			return false;

		// 死んだ兵士と、分隊を移った兵士は、忘れる。意識を失っただけの兵士は、覚えておく (意識が戻ったときに、降ろせるように)
		IEntity soldier = gunner.GetControlledEntity();
		if (!soldier || !SCR_AIDamageHandling.IsAlive(soldier) || gunner.GetParentGroup() != utility.m_Owner)
			return false;

		// プレイヤーが加わった分隊は、プレイヤーに任せる。銃座を出た後の銃手にも、移動を伝えない
		if (!IsAiOnlySquad(utility))
			return false;

		bool lowStage = state.GetStage() < SKM_EAlertStage.CONTACT_NEAR;
		if (!IsInTurretOf(gunner, held.m_Vehicle))
		{
			// 別の車両や、別の席に移った兵士は、もう、この Mod が留めている銃手ではない
			if (gunner.m_InfoComponent.HasUnitState(EUnitState.IN_VEHICLE))
				return false;

			if (held.m_fLastDismountMs >= 0)
			{
				SendToSquad(utility, comms, gunner, soldier);
				return false;
			}

			// 本体は、運転手のいない車両の銃手を、敵が銃座の向けられる範囲の外にいるときに、一度降ろして、同じ銃座に戻らせる
			// (SCR_AICombatComponent.TryAddDismountTurretActions。1.9.0.37、2026-12-03 に読んで確かめた)。
			// この Mod は、運転手を先に降ろすので、その動きが起きる条件 (運転席に人がいない) を、自分で作っている。
			// 降りている間に忘れると、戻った銃手を、後で降ろせない。段階に関わらず、しばらく覚えておく。
			// 段階が下がっていたら、分隊のところへ向かわせて、忘れる。この Mod でない出し元に降ろされた銃手は、
			// 分隊が移動を終えていると、途中で止まった (2026-12-04 に、専用サーバーの記録で見た。分隊長から 34 m)
			if (lowStage && SendToSquad(utility, comms, gunner, soldier))
				return false;

			if (held.m_fOutsideSinceMs < 0)
				held.m_fOutsideSinceMs = nowMs;

			return nowMs - held.m_fOutsideSinceMs < OUTSIDE_KEEP_MS;
		}

		held.m_fOutsideSinceMs = -1;

		// 直って動けるようになった車両は、本体が降ろさないので、何もしない
		if (SCR_AIVehicleUsability.VehicleCanMove(held.m_Vehicle))
			return false;

		// 分隊の記録から外れた車両 (壊れた車両など) は、本体の「動けない車両から降ろす」処理が、もう見ない。ここで降ろす
		bool unusable = SKM_VehicleFire.IsAboutToBurn(held.m_Vehicle) || !utility.m_VehicleMgr || !utility.m_VehicleMgr.FindVehicle(held.m_Vehicle);
		if (unusable)
			Dismount(comms, held, "unusable", nowMs);
		else if (lowStage && IsSquadAway(utility, held.m_Vehicle, soldier))
			Dismount(comms, held, "calm", nowMs);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void Dismount(notnull AICommunicationComponent comms, notnull SKM_HeldGunner held, string reason, float nowMs)
	{
		if (held.m_fLastDismountMs >= 0 && nowMs - held.m_fLastDismountMs < RESEND_MS)
			return;

		if (held.m_fLastDismountMs < 0)
			SKM_Log.Line("VEHICLE,GUNNER_RELEASE,reason=" + reason);

		m_sLastReleaseReason = reason;

		held.m_fLastDismountMs = nowMs;
		SCR_AIMessageHandling.SendDismountMessage(held.m_Gunner, held.m_Vehicle, 0, null, comms, "SKM_VehicleGunnerHold");
	}

	//------------------------------------------------------------------------------------------------
	// 降りた銃手を、分隊のところへ向かわせる。向かわせたら、真。分隊が、すでに目的地に着いて、移動を終えていると、後から降りた兵士は、
	// 車両のそばに立ったままになる (2026-12-03 に、専用サーバーで起きた。40秒の間、車両から 2 m)。
	// 車内にいる間は、伝えない。本体は、車内の兵士への移動の依頼を、「降りて、用が済んだら、同じ席に戻る」に組み替える
	// (SCR_AIUtilityComponent.WrapBehaviorOutsideOfVehicle。1.9.0.37、2026-12-03 に読んで確かめた)
	protected bool SendToSquad(notnull SCR_AIGroupUtilityComponent utility, notnull AICommunicationComponent comms, notnull AIAgent gunner, notnull IEntity soldier)
	{
		IEntity destination = FindSquadAnchor(utility, soldier);
		if (!destination || vector.DistanceXZ(soldier.GetOrigin(), destination.GetOrigin()) < SQUAD_AWAY_M)
			return false;

		SCR_AIMessageHandling.SendMoveMessage(gunner, destination, null, comms, "SKM_VehicleGunnerHold");
		SKM_Log.Line("VEHICLE,GUNNER_REJOIN");
		m_iRejoinCount++;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊の位置を代表する兵士。分隊長。分隊長がいないか、その兵士自身が分隊長か、分隊長に意識がなければ、
	//! 意識のある、ほかの兵士。いなければ、null。
	//! 銃手が分隊長のときも、分隊の残りは、先へ進む (2026-12-03 に、専用サーバーで2回流して確かめた)。
	//! 意識のない分隊長は、倒れた場所に残るので、分隊の位置にならない。本体は、分隊長が意識を失うと、分隊長を別の兵士に替えた
	//! (1.9.0.37、2026-12-04 に、専用サーバーで1回見た。5秒後には、替わっていた)。替わるまでの間と、替わらない場合に備えている。
	//! この分隊が銃座に留めている、ほかの銃手も、分隊の位置にならない。車両に残っているので、
	//! 降りた兵士が先へ進んでも、「離れていない」と見てしまう (銃座が2つある車両、並んだ2台の車両)
	protected IEntity FindSquadAnchor(notnull SCR_AIGroupUtilityComponent utility, notnull IEntity soldier)
	{
		IEntity leader = utility.m_Owner.GetLeaderEntity();
		if (leader && leader != soldier && SCR_AIDamageHandling.IsConscious(leader) && !IsHeldInTurret(leader))
			return leader;

		return FindOtherMember(utility, soldier);
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊の、その兵士でない、意識のある兵士。この分隊が銃座に留めている兵士は、除く。いなければ、null
	protected IEntity FindOtherMember(notnull SCR_AIGroupUtilityComponent utility, notnull IEntity soldier)
	{
		array<AIAgent> agents = {};
		utility.m_Owner.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			IEntity other = agent.GetControlledEntity();
			if (other && other != soldier && SCR_AIDamageHandling.IsConscious(other) && !IsHeldInTurret(other))
				return other;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! この分隊が留めていて、今も、その銃座にいる兵士か
	protected bool IsHeldInTurret(notnull IEntity soldier)
	{
		foreach (SKM_HeldGunner held : m_aHeld)
		{
			SCR_ChimeraAIAgent gunner = SCR_ChimeraAIAgent.Cast(held.m_Gunner);
			if (gunner && gunner.m_InfoComponent && held.m_Vehicle && gunner.GetControlledEntity() == soldier && IsInTurretOf(gunner, held.m_Vehicle))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 分隊が、車両から離れているか。分隊の位置を代表する兵士 (FindSquadAnchor) の位置で見る。
	//! 兵士の位置の平均 (GetCenterOfMass) は、使わない。車両にいる銃手が平均に入るので、人数の少ない分隊ほど、
	//! 離れたと見るまでの距離が延びる (2人の分隊で、2倍)。
	//! 分隊の位置を代表する兵士がいなければ、真。向かわせる先はないが、銃手が、敵のいない場所の銃座に、
	//! 1人で残り続けないように、降ろす
	protected bool IsSquadAway(notnull SCR_AIGroupUtilityComponent utility, notnull IEntity vehicle, notnull IEntity gunner)
	{
		IEntity squad = FindSquadAnchor(utility, gunner);
		return !squad || vector.DistanceXZ(squad.GetOrigin(), vehicle.GetOrigin()) >= SQUAD_AWAY_M;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsInTurretOf(notnull SCR_ChimeraAIAgent soldier, notnull IEntity vehicle)
	{
		if (!soldier.m_InfoComponent.HasUnitState(EUnitState.IN_TURRET))
			return false;

		return FindVehicleEntityOf(soldier) == vehicle;
	}

	//------------------------------------------------------------------------------------------------
	protected static SCR_AIGroupUtilityComponent FindSquadOf(notnull AIAgent agent)
	{
		SCR_AIGroup group = SCR_AIGroup.Cast(agent.GetParentGroup());
		if (!group)
			return null;

		return group.GetGroupUtilityComponent();
	}

	//------------------------------------------------------------------------------------------------
	// プレイヤーが入っている分隊と、プレイヤーが指揮する AI の分隊では、留めない。
	// プレイヤーが移動を命じたのに、銃手だけが残ると、プレイヤーの命令を、この Mod が変えたことになる
	protected static bool IsAiOnlySquad(notnull SCR_AIGroupUtilityComponent utility)
	{
		SCR_AIGroup group = utility.m_Owner;
		return group && !group.IsSlave() && group.GetPlayerCount(true) == 0;
	}

	//------------------------------------------------------------------------------------------------
	//! 動けないが、銃座があり、燃え始めてもいない車両か。
	//! 「武装が使えるか」を判定する仕組みは、本体に見つかっていない (1.9.0.37、2026-12-03 に、本体のスクリプトを検索して確かめた)。
	//! 銃座があることと、銃手が席にいることで、代えている。銃手が席にいることは、呼び出す側が見る
	protected static bool IsImmobileButArmed(SCR_AIGroupVehicle vehicle)
	{
		if (!vehicle || vehicle.IsStatic() || !vehicle.HasWeapon())
			return false;

		// AI が操縦できない車両 (ヘリコプターなど) は、対象にしない。乗組員を留める側 (SKM_VehicleCrewHold) と、そろえている
		SCR_AIVehicleUsageComponent usage = vehicle.GetVehicleUsageComponent();
		IEntity entity = vehicle.GetEntity();
		if (!entity || !usage || !usage.CanBePiloted())
			return false;

		// 「動けない」は、移動系の損傷だけで見る。本体の CanMove は、煙が出ているだけの車両でも、偽になる
		if (SCR_AIVehicleUsability.VehicleCanMove(entity))
			return false;

		// 火は、着火しかけから見る。本体の「燃えている」(VehicleIsOnFire) は、既定で、軽い煙から真になる
		// (SCR_DamageManagerComponent の m_iMinimumBurningState。1.9.0.37、2026-12-03 に読んで確かめた)。
		// この Mod は、軽い煙と濃い煙を、降りる理由にしない (SKM_VehicleFire)
		return !SKM_VehicleFire.IsAboutToBurn(entity);
	}

	//------------------------------------------------------------------------------------------------
	//! 兵士が乗っている車両の、分隊の側の記録。車両に乗っていないか、分隊が使っている車両でなければ、null
	protected static SCR_AIGroupVehicle FindVehicleOf(notnull SCR_AIGroupUtilityComponent utility, notnull AIAgent agent)
	{
		IEntity vehicle = FindVehicleEntityOf(agent);
		if (!vehicle || !utility.m_VehicleMgr)
			return null;

		return utility.m_VehicleMgr.FindVehicle(vehicle);
	}

	//------------------------------------------------------------------------------------------------
	protected static IEntity FindVehicleEntityOf(notnull AIAgent agent)
	{
		BaseCompartmentSlot slot;
		IEntity seatOwner = SCR_AICompartmentHandling.GetAgentVehicleAndCompartment(agent, slot);
		if (!seatOwner)
			return null;

		// 銃座の席は、車体ではなく、銃座のエンティティに付いていることがある。本体と同じ探し方で、車両まで上る
		IEntity vehicle;
		if (!SCR_AIVehicleUsageComponent.FindOnNearestParent(seatOwner, vehicle))
			return null;

		return vehicle;
	}
}
