//! 交戦の始まりの動きの間の、兵士1人の持ち場
class SKM_EngagePost : SKM_BoundLeg
{
	// 移る行動が終わったら、次に、待つ行動が選ばれるように、差を付ける。
	// 脅威を見る行動 (69) は、本体が選んだ別の遮蔽物へ走らせることがあるので、それより上にする。
	// 撃ってよい間の攻撃 (70 以上) には、負ける。敵を見つけた兵士は、隠れるのをやめて撃つ
	protected static const float MOVE_PRIORITY = SCR_AIActionBase.PRIORITY_BEHAVIOR_ATTACK_NOT_SELECTED - 0.2;
	protected static const float HOLD_PRIORITY = SCR_AIActionBase.PRIORITY_BEHAVIOR_ATTACK_NOT_SELECTED - 0.5;
	// 隠れている間の、自分の手当て。待つ行動のほうを下げると、脅威を見る行動 (69) にも負けて、遮蔽物から出ることがあるので、
	// 手当てのほうを上げる
	protected static const float SELF_AID_PRIORITY = SCR_AIActionBase.PRIORITY_BEHAVIOR_ATTACK_NOT_SELECTED - 0.4;
	// 撃ち始めた後、敵が見えていない兵士を、隊形の移動 (30) で歩き出させない。撃つ、制圧射撃をする、などには負ける
	protected static const float LINGER_PRIORITY = SCR_AIActionBase.PRIORITY_BEHAVIOR_MOVE_INDIVIDUALLY - 1;
	protected static const float SAME_PLACE_M = 0.3;
	// 移る行動は、0.4 m 手前で着いたとする。それより短い距離を移らせても、動かない
	protected static const float PEEK_STEP_M = 0.5;
	// 区切った移動 (5 m) より、ずっと狭くする。隠れる位置と撃つ位置は、1 m ほどしか離れていないことがあり、数メートル手前は、開けた所や、塀の裏でありうる
	protected static const float AT_POST_M = 1;
	// 進めなくなった兵士を待つ上限。区切った移動と同じ
	protected static const float MOVE_MAX_MS = 30000;
	protected static const int MOVE_TRIES = 2;

	// 分隊の割り当て (SKM_SquadHidingSpots) は、区切った移動の後始末でも手放される。使っている間は、ここでも持つ
	ref SKM_HidingSpot m_Spot;
	protected ECharacterStance m_eHoldStance = ECharacterStance.CROUCH;
	// 隠れている位置。伏せて待っているなら、伏せた位置。見に出た後、ここへ戻る
	protected vector m_vHidePos;
	// 場所が見つからないか、着けずに、その場で伏せて待っている
	protected bool m_bLying;
	protected bool m_bStuck;
	protected int m_iMoves;
	protected float m_fMoveMs;
	// 手当てが終わると、本体は行動を手放す。後で優先度を戻すので、持っておく
	protected ref SCR_AIHealBehavior m_Heal;

	//------------------------------------------------------------------------------------------------
	void SKM_EngagePost(notnull SCR_ChimeraAIAgent soldier)
	{
		m_Soldier = soldier;
		m_vPos = soldier.GetControlledEntity().GetOrigin();
	}

	//------------------------------------------------------------------------------------------------
	//! 今いる所で、敵のいるほうを見て待つ
	void HoldHere(ECharacterStance stance, vector watch)
	{
		m_vPos = m_Soldier.GetControlledEntity().GetOrigin();
		m_vHidePos = m_vPos;
		AddHold(stance, watch);
	}

	//------------------------------------------------------------------------------------------------
	//! 隠れる位置へ移って、待つ
	void GoHide(notnull SKM_HidingSpot spot, vector watch, bool sprint)
	{
		m_Spot = spot;
		m_vHidePos = spot.m_vPos;
		m_bLying = false;
		m_iMoves++;
		if (sprint)
			GoTo(spot.m_vPos, ECharacterStance.STAND, EMovementType.SPRINT);
		else
			GoTo(spot.m_vPos, ECharacterStance.CROUCH, EMovementType.RUN);

		AddHold(SKM_SquadBounds.HoldStance(spot), watch);
	}

	//------------------------------------------------------------------------------------------------
	//! 場所を手放す。次の場所が決まるまでは、今していることを続ける
	void LeaveSpot()
	{
		m_Spot = null;
		m_bLying = false;
		m_bStuck = false;
		m_iMoves = 0;
	}

	//------------------------------------------------------------------------------------------------
	//! 着けないまま終わった兵士を、もう一度移らせる。それでも着けないか、進めずにいる兵士は、開けた所に立たせておかず、その場で伏せさせる
	//! \return 場所を諦めたら、false
	bool KeepGoing(vector watch, float nowMs)
	{
		if (!m_Soldier || !m_Spot)
			return true;

		if (HasArrived())
		{
			// 手りゅう弾から逃げるなどで、後で離れたときも、戻らせる
			m_iMoves = 1;
			return true;
		}

		if (IsMoving() && nowMs - m_fMoveMs < MOVE_MAX_MS)
			return true;

		if (!IsMoving() && m_iMoves < MOVE_TRIES)
		{
			GoHide(m_Spot, watch, true);
			return true;
		}

		m_Spot = null;
		m_bStuck = true;
		LieDown(watch);
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 割り当てた場所に着けなかった。隠れる向きが変わるまでは、伏せたままにして、また走らせない
	bool IsStuck()
	{
		return m_bStuck;
	}

	//------------------------------------------------------------------------------------------------
	//! 隠れる場所があるか、その場で伏せているか
	bool IsPlaced()
	{
		return m_Spot || m_bLying;
	}

	//------------------------------------------------------------------------------------------------
	//! 自分の手当てをしているか、しようとしている
	bool IsTreatingSelf()
	{
		return m_Soldier && m_Soldier.m_UtilityComponent.HasActionOfType(SCR_AIHealBehavior);
	}

	//------------------------------------------------------------------------------------------------
	//! 場所が見つかるまで、その場で伏せて待つ。探し直すたびに呼ばれても、行動は作り直さない
	void LieDown(vector watch)
	{
		if (m_bLying)
			return;

		if (IsMoving())
			m_Move.Fail();

		HoldHere(ECharacterStance.PRONE, watch);
		m_bLying = true;
	}

	//------------------------------------------------------------------------------------------------
	//! 移るのも、立って見るのもやめて、その場でしゃがむ
	void CrouchHere(vector watch)
	{
		if (IsMoving())
			m_Move.Fail();

		HoldHere(ECharacterStance.CROUCH, watch);
	}

	//------------------------------------------------------------------------------------------------
	//! 撃つ位置へ出て、立って待つ。隠れる位置に着けなかった兵士は、今いる所から撃つ
	void StepOut(vector watch)
	{
		if (IsMoving())
		{
			// 場所を持ったままだと、途中の開けた所を、着いた場所とみなして、そこに立たせてしまう
			LeaveSpot();
			CrouchHere(watch);
			return;
		}

		if (!IsAtFirePost())
			return;

		if (vector.DistanceXZ(m_Soldier.GetControlledEntity().GetOrigin(), m_Spot.m_vFirePos) > SAME_PLACE_M)
			GoTo(m_Spot.m_vFirePos, ECharacterStance.STAND, EMovementType.RUN);

		AddHold(ECharacterStance.STAND, watch);
	}

	//------------------------------------------------------------------------------------------------
	//! 撃つ位置のある持ち場に、着いているか
	bool IsAtFirePost()
	{
		return m_Spot && m_Spot.m_vFirePos != vector.Zero && HasArrived();
	}

	//------------------------------------------------------------------------------------------------
	//! 隠れる位置に着いているか、その場で伏せている
	bool IsHidden()
	{
		return m_bLying || (m_Spot && HasArrived());
	}

	//------------------------------------------------------------------------------------------------
	vector GetHidePos()
	{
		return m_vHidePos;
	}

	//------------------------------------------------------------------------------------------------
	//! 隠れている所から、少しの間だけ、pos へ出て立ち、敵のいるほうを見る
	void Peek(vector pos)
	{
		ShiftTo(pos, ECharacterStance.STAND);
	}

	//------------------------------------------------------------------------------------------------
	void HideAgain()
	{
		ShiftTo(m_vHidePos, m_eHoldStance);
	}

	//------------------------------------------------------------------------------------------------
	protected void ShiftTo(vector pos, ECharacterStance stance)
	{
		if (!m_Soldier || !m_Hold || m_Hold.HasEnded())
			return;

		if (vector.DistanceXZ(m_Soldier.GetControlledEntity().GetOrigin(), pos) > PEEK_STEP_M)
		{
			GoTo(pos, stance, EMovementType.RUN);
		}
		else
		{
			if (IsMoving())
				m_Move.Fail();

			m_vPos = pos;
		}

		m_Hold.ChangeStance(stance);
	}

	//------------------------------------------------------------------------------------------------
	//! 移るのをやめ、ほかにすることがない間だけ、その場で待つようにする
	//! \return 待つ行動。呼んだ側で終わらせる
	SKM_HoldSpotBehavior Linger()
	{
		if (IsMoving())
			m_Move.Fail();

		if (!m_Soldier || !m_Hold || m_Hold.HasEnded())
			return null;

		m_Hold.SetPriority(LINGER_PRIORITY);
		return m_Hold;
	}

	//------------------------------------------------------------------------------------------------
	// 本体の手当ては、脅威を強く感じている間は、始まらない (評価が 0。SCR_AIHealBehavior.CustomEvaluate)。その間は、待つ行動が勝ち、隠れたままになる
	void LetSelfAid()
	{
		if (!m_Soldier)
			return;

		SCR_AIHealBehavior heal = SCR_AIHealBehavior.Cast(m_Soldier.m_UtilityComponent.FindActionOfType(SCR_AIHealBehavior));
		if (!heal || heal == m_Heal)
			return;

		m_Heal = heal;
		m_Heal.SetPriority(SELF_AID_PRIORITY);
	}

	//------------------------------------------------------------------------------------------------
	override protected float GetArrivedM()
	{
		return AT_POST_M;
	}

	//------------------------------------------------------------------------------------------------
	override void Clear()
	{
		if (m_Soldier && m_Heal)
			m_Heal.SetPriority(SCR_AIActionBase.PRIORITY_BEHAVIOR_HEAL);

		m_Heal = null;
		super.Clear();
	}

	//------------------------------------------------------------------------------------------------
	protected void GoTo(vector pos, ECharacterStance stance, EMovementType speed)
	{
		if (m_Move && !m_Move.HasEnded())
			m_Move.Fail();

		pos[1] = Math.Max(pos[1], GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]));
		m_vPos = pos;
		m_fMoveMs = GetGame().GetWorld().GetWorldTime();
		m_Move = new SKM_MoveToSpotBehavior(m_Soldier.m_UtilityComponent, null, pos, MOVE_PRIORITY, SCR_AIActionBase.PRIORITY_LEVEL_NORMAL, null, 0.4);
		m_Move.SetPriority(MOVE_PRIORITY);
		m_Move.SetPace(stance, speed);
		m_Soldier.m_UtilityComponent.AddAction(m_Move);
	}

	//------------------------------------------------------------------------------------------------
	protected void AddHold(ECharacterStance stance, vector watch)
	{
		if (m_Hold && !m_Hold.HasEnded())
			m_Hold.Complete();

		m_eHoldStance = stance;
		m_Hold = new SKM_HoldSpotBehavior(m_Soldier.m_UtilityComponent, null);
		m_Hold.SetHold(stance, watch);
		m_Hold.SetPriority(HOLD_PRIORITY);
		m_Soldier.m_UtilityComponent.AddAction(m_Hold);
	}
}
