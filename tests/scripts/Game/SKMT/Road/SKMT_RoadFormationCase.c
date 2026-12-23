//! 平時に戻った分隊の隊形が、次の3つの場合に、正しく戻るかを見る。
//! KEPT: 警戒に上がる前から、直接書かれた StaggeredColumn だった (残す)。EXPIRED: 警戒に上がる前は、設定が StaggeredColumn を
//! 指定していて、警戒の間に外れた (Wedge に戻す)。ADDED: 警戒の間に、別の隊形を指定する設定が足された (その隊形に戻す)。
//! 分隊は歩かせない。移動の行動が始まると、本体が隊形を書くので、この Mod が戻したのかを、見分けられないため
class SKMT_RoadFormationCase : SKMT_Case
{
	static const int SPAWN_WAIT_MS = 6000;
	static const int WARY_HOLD_MS = 5000;
	static const int MIDDLE_WAIT_MS = 3500;
	static const int CALM_WAIT_MS = 9000;
	static const string WEDGE = "Wedge";
	static const string LINE = "Line";

	protected ref array<string> m_aSteps = {"KEPT", "EXPIRED", "ADDED"};
	protected int m_iStep;
	protected ref SCR_AIGroupFormationSetting m_Setting;

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		m_Group = SCR_AIGroup.Cast(SpawnAt(GROUP_US, GetSite()));
		if (!m_Group)
		{
			Fail("no group");
			return;
		}

		m_Queue.CallLater(Prepare, SPAWN_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void Prepare()
	{
		KeepAwake(m_Group);
		SaveHoldTimes();
		SKM_AlertTuning.s_iWaryHoldMs = WARY_HOLD_MS;
		StartStep();
	}

	//------------------------------------------------------------------------------------------------
	protected void StartStep()
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility || !GetSettings())
		{
			Fail("no utility or settings");
			return;
		}

		string step = m_aSteps[m_iStep];
		if (step == "ADDED")
			WriteFormation(WEDGE);
		else
			WriteFormation(AVOID_FORMATION);

		if (step == "EXPIRED")
			AddSetting(SCR_EAIGroupFormation.StaggeredColumn);

		utility.SKM_Stimulate(SKM_EAlertStage.WARY, SKM_EAlertReason.GUNSHOT_FAR);
		m_Queue.CallLater(ChangeWhileWary, MIDDLE_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void ChangeWhileWary()
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility || utility.SKM_GetMovement().AvoidsRoads() != SKM_Settings.Get().m_bMovement)
		{
			Fail("unexpected route choice while wary: " + m_aSteps[m_iStep]);
			return;
		}

		string step = m_aSteps[m_iStep];
		if (step == "EXPIRED")
		{
			RemoveSetting();
		}
		else if (step == "ADDED")
		{
			// 本体の移動の行動が、この Mod の指定を写した後の状態にする
			WriteFormation(AVOID_FORMATION);
			AddSetting(SCR_EAIGroupFormation.Line);
		}

		m_Queue.CallLater(Judge, CALM_WAIT_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void Judge()
	{
		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility)
		{
			Fail("squad gone");
			return;
		}

		string step = m_aSteps[m_iStep];
		// 無効の回は、だれも書き戻さない
		string expected = AVOID_FORMATION;
		if (SKM_Settings.Get().m_bMovement && step == "EXPIRED")
			expected = WEDGE;
		else if (SKM_Settings.Get().m_bMovement && step == "ADDED")
			expected = LINE;

		string squadFormation = "-";
		AIFormationComponent formation = AIFormationComponent.Cast(m_Group.FindComponent(AIFormationComponent));
		if (formation && formation.GetFormation())
			squadFormation = formation.GetFormation().GetName();

		SKM_EAlertStage stage = utility.SKM_GetState().GetStage();
		SKMT_Log.Line(string.Format("ROADFORMATION,step=%1,stage=%2,formation=%3,squadFormation=%4,expected=%5", step, stage, FormationName(), squadFormation, expected));
		if (stage != SKM_EAlertStage.CALM || utility.SKM_GetMovement().AvoidsRoads())
		{
			Fail("did not calm down: " + step);
			return;
		}

		if (FormationName() != expected || squadFormation != expected)
		{
			Fail("unexpected formation: " + step);
			return;
		}

		RemoveSetting();
		m_iStep++;
		if (m_iStep < m_aSteps.Count())
			StartStep();
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_AIGroupSettingsComponent GetSettings()
	{
		return SCR_AIGroupSettingsComponent.Cast(m_Group.FindComponent(SCR_AIGroupSettingsComponent));
	}

	//------------------------------------------------------------------------------------------------
	protected void AddSetting(SCR_EAIGroupFormation formation)
	{
		m_Setting = SCR_AIGroupFormationSetting.Create(SCR_EAISettingOrigin.WAYPOINT, formation);
		GetSettings().AddSetting(m_Setting, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void RemoveSetting()
	{
		if (m_Setting)
			GetSettings().RemoveSetting(m_Setting);

		m_Setting = null;
	}

	//------------------------------------------------------------------------------------------------
	protected void WriteFormation(string name)
	{
		AIFormationComponent formation = AIFormationComponent.Cast(m_Group.FindComponent(AIFormationComponent));
		if (formation)
			formation.SetFormation(name);

		AIGroupMovementComponent movement = AIGroupMovementComponent.Cast(m_Group.FindComponent(AIGroupMovementComponent));
		if (movement)
			movement.SetFormationDefinition(0, name);
	}
}
