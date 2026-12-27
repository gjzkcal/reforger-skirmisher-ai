//! 分隊の移動の途中で、兵士を、身を隠せる場所へ、1人ずつ動かす行動。隊形の移動より優先され、撃つ行動や、危険から逃げる行動には負ける。
//! 区切った移動では、分隊の移動の行動に結び付けて作る。移動が終わるか、命令で取り消されると、本体が、この行動も取り消す。
//! 交戦の始まりの動きでは、何にも結び付けずに作る。だれも取り消さないので、足した側 (SKM_SquadEngage) が、必ず終わらせる
class SKM_MoveToSpotBehavior : SCR_AIMoveIndividuallyBehavior
{
	protected ECharacterStance m_eStance = ECharacterStance.CROUCH;
	protected EMovementType m_eSpeed = EMovementType.RUN;
	protected ref SCR_AICharacterStanceSetting m_StanceSetting;
	protected ref SCR_AICharacterMovementSpeedSetting m_SpeedSetting;
	protected SCR_AICharacterSettingsComponent m_Settings;
	// GetActionState は、終わった後にも、本体が EVALUATED に戻す (OnActionDeselected) ので、見直すまでの間に、見逃す (1.9.0.37、2026-12-24)
	protected bool m_bEnded;

	//------------------------------------------------------------------------------------------------
	//! 着いたか、着けずに終わったか
	bool HasEnded()
	{
		return m_bEnded;
	}

	//------------------------------------------------------------------------------------------------
	void SetPace(ECharacterStance stance, EMovementType speed)
	{
		m_eStance = stance;
		m_eSpeed = speed;
	}

	//------------------------------------------------------------------------------------------------
	void CopyPace(notnull SKM_MoveToSpotBehavior other)
	{
		SetPace(other.m_eStance, other.m_eSpeed);
	}

	//------------------------------------------------------------------------------------------------
	// 姿勢と速さは、Behavior Tree が、立って走る、に決めている。この行動をしている間だけ、設定を足して変える。
	// 設定にするのは、ウェイポイントやシナリオの指定を、こちらより優先させるため
	override void OnActionSelected()
	{
		super.OnActionSelected();
		if (m_StanceSetting || !m_Utility)
			return;

		m_Settings = SCR_AICharacterSettingsComponent.Cast(m_Utility.GetOwner().FindComponent(SCR_AICharacterSettingsComponent));
		if (!m_Settings)
			return;

		m_StanceSetting = SCR_AICharacterStanceSetting.Create(SCR_EAISettingOrigin.BEHAVIOR, SCR_EAIBehaviorCause.SAFE, m_eStance);
		m_SpeedSetting = SCR_AICharacterMovementSpeedSetting.Create(SCR_EAISettingOrigin.BEHAVIOR, SCR_EAIBehaviorCause.SAFE, m_eSpeed);
		m_Settings.AddCharacterSetting(m_StanceSetting, false);
		m_Settings.AddCharacterSetting(m_SpeedSetting, false);
	}

	//------------------------------------------------------------------------------------------------
	override void OnActionDeselected()
	{
		super.OnActionDeselected();
		RemoveSettings();
	}

	//------------------------------------------------------------------------------------------------
	override void OnActionCompleted()
	{
		super.OnActionCompleted();
		m_bEnded = true;
		RemoveSettings();
	}

	//------------------------------------------------------------------------------------------------
	override void OnActionFailed()
	{
		super.OnActionFailed();
		m_bEnded = true;
		RemoveSettings();
	}

	//------------------------------------------------------------------------------------------------
	protected void RemoveSettings()
	{
		if (m_Settings && m_StanceSetting)
			m_Settings.RemoveSetting(m_StanceSetting);

		if (m_Settings && m_SpeedSetting)
			m_Settings.RemoveSetting(m_SpeedSetting);

		m_StanceSetting = null;
		m_SpeedSetting = null;
	}
}

//! 着いた場所に隠れたまま、敵のいるほうを見て待つ行動
class SKM_HoldSpotBehavior : SCR_AIWaitBehavior
{
	protected ECharacterStance m_eStance = ECharacterStance.CROUCH;
	protected vector m_vWatch;
	protected bool m_bEnded;

	//------------------------------------------------------------------------------------------------
	bool HasEnded()
	{
		return m_bEnded;
	}

	//------------------------------------------------------------------------------------------------
	void SetHold(ECharacterStance stance, vector watch)
	{
		m_eStance = stance;
		m_vWatch = watch;
		// 移る行動 (SKM_MoveToSpotBehavior) が終わったら、次に選ばれるように、1つだけ下げる
		SetPriority(PRIORITY_BEHAVIOR_MOVE_INDIVIDUALLY - 1);
	}

	//------------------------------------------------------------------------------------------------
	override void OnActionCompleted()
	{
		super.OnActionCompleted();
		m_bEnded = true;
	}

	//------------------------------------------------------------------------------------------------
	override void OnActionFailed()
	{
		super.OnActionFailed();
		m_bEnded = true;
	}

	//------------------------------------------------------------------------------------------------
	// 伏せられるかは、体の向きや、着いた後に少し動いたことで変わる。本体は、行動を選び直すたびに、これを呼ぶので、姿勢が違えば、変え直す
	override float CustomEvaluate()
	{
		if (m_Utility && m_Utility.m_OwnerEntity && m_Utility.GetCurrentAction() == this)
		{
			CharacterControllerComponent controller = CharacterControllerComponent.Cast(m_Utility.m_OwnerEntity.FindComponent(CharacterControllerComponent));
			if (controller)
				TakeStance(controller);
		}

		return super.CustomEvaluate();
	}

	//------------------------------------------------------------------------------------------------
	// 物のすぐ陰では、本体が、伏せるのを断り、立ったままになる (CanChangeStance が偽。1.9.0.37、2026-12-25 に、専用サーバーで確かめた)。
	// 断られるなら、せめて、しゃがませる
	protected void TakeStance(notnull CharacterControllerComponent controller)
	{
		// 伏せている途中で、断られたとみなして、しゃがませない
		if (controller.IsChangingStance())
			return;

		ECharacterStance stance = AllowedStance();
		if (stance == ECharacterStance.PRONE && controller.GetStance() != stance && !controller.CanChangeStance(ECharacterStanceChange.STANCECHANGE_TOPRONE))
			stance = ECharacterStance.CROUCH;

		if (controller.GetStance() != stance)
			SCR_AIStanceHandling.SetStance(controller, stance);
	}

	//------------------------------------------------------------------------------------------------
	//! 待っている途中で、姿勢を変え、敵のいるほうを見直す
	void ChangeStance(ECharacterStance stance)
	{
		m_eStance = stance;
		if (m_Utility && m_Utility.GetCurrentAction() == this)
			ApplyHold();
	}

	//------------------------------------------------------------------------------------------------
	// 待つ行動の Behavior Tree (Wait.bt) は、姿勢も構えも決めない。途中で別の行動 (銃声のほうを見るなど) を挟んだ後も、ここで戻す
	override void OnActionSelected()
	{
		super.OnActionSelected();
		ApplyHold();
	}

	//------------------------------------------------------------------------------------------------
	protected void ApplyHold()
	{
		if (!m_Utility || !m_Utility.m_OwnerEntity)
			return;

		CharacterControllerComponent controller = CharacterControllerComponent.Cast(m_Utility.m_OwnerEntity.FindComponent(CharacterControllerComponent));
		if (!controller)
			return;

		TakeStance(controller);
		controller.SetWeaponRaised(true);
		// 平時に戻ったときに、SKM_SquadMovement が下ろすための印
		SCR_ChimeraAIAgent soldier = SCR_ChimeraAIAgent.Cast(m_Utility.GetOwner());
		if (soldier)
			soldier.m_SKM_bRaisedWeapon = true;

		m_Utility.m_LookAction.LookAt(m_vWatch, SCR_AILookAction.PRIO_DANGER_EVENT, 3);
	}

	//------------------------------------------------------------------------------------------------
	// 本体の、姿勢を変えるノード (SCR_AISetStance) と、同じ順に、分隊の制限と、設定を見る
	protected ECharacterStance AllowedStance()
	{
		ECharacterStance stance = m_eStance;
		AIAgent agent = m_Utility.GetOwner();
		AIGroup group = agent.GetParentGroup();
		if (group)
		{
			SCR_AIGroupInfoComponent info = SCR_AIGroupInfoComponent.Cast(group.FindComponent(SCR_AIGroupInfoComponent));
			if (info)
				stance = info.GetAllowedStance(stance);
		}

		SCR_AICharacterSettingsComponent settings = SCR_AICharacterSettingsComponent.Cast(agent.FindComponent(SCR_AICharacterSettingsComponent));
		if (settings)
		{
			SCR_AICharacterStanceSettingBase setting = SCR_AICharacterStanceSettingBase.Cast(settings.GetCurrentSetting(SCR_AICharacterStanceSettingBase, GetCause()));
			if (setting)
				stance = setting.GetStance(stance);
		}

		return stance;
	}
}
