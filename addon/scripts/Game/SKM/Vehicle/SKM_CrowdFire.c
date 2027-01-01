//! 戦車の砲手が、徒歩の敵を、機関銃ではなく主砲で撃つかを決める
// 本体の AI は、見えている歩兵を、何人いても機関銃で撃つ。隠れた歩兵には、近くに味方がいても、主砲を撃つことがある
// (Mod の M1A1。1.9.0.42、2027-01-01)
class SKM_CrowdFire
{
	// 1〜2人なら、機関銃で足りる
	protected static const int MIN_ENEMIES = 3;
	// 本体が、見失った敵のいた所を撃ち続けたのも、10秒ほど。これより長いと、敵はもう移っている
	protected static const float MEMORY_S = 10;
	// 遠いほど、狙いのずれが大きく、外れた弾が、敵のはるか後ろで爆発する。300 m では、機関銃と差がなかった (Mod の M1A1。1.9.0.42、2027-01-01)
	protected static const float MAX_DISTANCE_M = 250;
	// 装甲の薄い車両と戦う分を残す
	protected static const float RESERVE_SHARE = 0.25;
	// 負傷は、全員が倒れる範囲の 1.5倍ほどまで届いた (1.9.0.42、2027-01-01)。弾が狙いからずれる分も見込む
	protected static const float FRIEND_SCALE = 2;
	// 機関砲は1秒に何発も撃ち、戦車砲は、次の弾まで4秒から6秒かかる (1.9.0.42、2027-01-01)
	protected static const float MAIN_GUN_SPAN_S = 2;
	// 破片が地面に遮られない高さ
	protected static const float BURST_M = 1;
	protected static const float SURFACE_GAP_M = 0.1;

	protected ref TraceParam m_Trace = new TraceParam();
	protected ref array<BaseTarget> m_aKnown = {};

	//------------------------------------------------------------------------------------------------
	void SKM_CrowdFire()
	{
		// 茂みは爆発を止めないので、葉のレイヤーは入れない
		m_Trace.LayerMask = EPhysicsLayerDefs.Projectile | EPhysicsLayerDefs.Terrain;
		m_Trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
	}

	//------------------------------------------------------------------------------------------------
	static bool IsOnFoot(BaseTarget target)
	{
		if (!target)
			return false;

		ChimeraCharacter character = ChimeraCharacter.Cast(target.GetTargetEntity());
		return character && !character.IsInVehicle();
	}

	//------------------------------------------------------------------------------------------------
	//! 機関砲も、武器の種類は同じ。撃つ間隔の長い砲を、主砲とみる
	// 連射のモードがあるかでは、見分けられない。Mod の戦車砲にも、連射のモードがある (M1A1、T-90M。1.9.0.42、2027-01-01)
	static bool IsMainGun(BaseWeaponComponent weapon)
	{
		if (!SKM_AmmoChoice.IsCannon(weapon))
			return false;

		array<BaseMuzzleComponent> muzzles = {};
		weapon.GetMuzzlesList(muzzles);
		if (muzzles.IsEmpty())
			return false;

		array<BaseFireMode> modes = {};
		muzzles[0].GetFireModesList(modes);
		foreach (BaseFireMode mode : modes)
		{
			if (mode.GetShotSpan() >= MAIN_GUN_SPAN_S)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 歩兵に使ってよい弾が、砲に残っているか
	// 1発ずつ装填する砲では、車両に積んだ残りを読めない。装填されている弾を使う
	static bool HasSpare(notnull BaseWeaponComponent gun)
	{
		BaseMagazineComponent magazine = gun.GetCurrentMagazine();
		if (!magazine)
			return false;

		int max = magazine.GetMaxAmmoCount();
		return max <= 1 || magazine.GetAmmoCount() > max * RESERVE_SHARE;
	}

	//------------------------------------------------------------------------------------------------
	//! \param target 撃つ敵。最後に見た所へ撃つとみる
	bool ShouldFire(notnull IEntity shooter, notnull BaseTarget target, notnull SKM_ShellPower shell)
	{
		float range = shell.GetBlastRange();
		vector burst;
		if (range <= 0 || target.GetTimeSinceSeen() > MEMORY_S || GetDistance(shooter, target) > MAX_DISTANCE_M || !FindBurst(shooter, target, burst) || !HasCrowd(shooter, burst, range))
			return false;

		return !HasFriendNear(shooter, burst, range * FRIEND_SCALE);
	}

	//------------------------------------------------------------------------------------------------
	protected float GetDistance(notnull IEntity shooter, notnull BaseTarget target)
	{
		return vector.Distance(shooter.GetOrigin(), target.GetLastSeenPosition());
	}

	//------------------------------------------------------------------------------------------------
	//! 爆発で、味方を傷つけるおそれがないか
	bool IsSafe(notnull IEntity shooter, notnull BaseTarget target, notnull SKM_ShellPower shell)
	{
		vector burst;
		return FindBurst(shooter, target, burst) && !HasFriendNear(shooter, burst, shell.GetBlastRange() * FRIEND_SCALE);
	}

	//------------------------------------------------------------------------------------------------
	//! 弾が爆発する所
	// 砲口は砲手の目より低いので、敵が見えていても、自分の前の土手に当たることがある。敵の手前に壁があれば、その前で爆発する
	protected bool FindBurst(notnull IEntity shooter, notnull BaseTarget target, out vector outBurst)
	{
		TurretControllerComponent turret = SKM_AimSpread.GetTurret(shooter);
		vector muzzle[4];
		if (!turret || !turret.GetWeaponManager().GetCurrentMuzzleTransform(muzzle))
			return false;

		m_Trace.Start = muzzle[3];
		m_Trace.End = target.GetLastSeenPosition() + Vector(0, BURST_M, 0);
		m_Trace.Exclude = shooter.GetRootParent();
		float open = ChimeraCharacter.TraceMoveWithoutCharacters(GetGame().GetWorld(), m_Trace);
		m_Trace.Exclude = null;
		// 当たった面から少し戻す。面の上からでは、そこから敵への線が、その面に当たる
		float length = vector.Distance(m_Trace.Start, m_Trace.End);
		if (open < 1)
			open = Math.Max(0, open - SURFACE_GAP_M / length);

		outBurst = vector.Lerp(m_Trace.Start, m_Trace.End, open);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasCrowd(notnull IEntity shooter, vector burst, float range)
	{
		PerceptionComponent perception = PerceptionComponent.Cast(shooter.FindComponent(PerceptionComponent));
		if (!perception)
			return false;

		m_aKnown.Clear();
		perception.GetTargetsList(m_aKnown, ETargetCategory.ENEMY);
		// 線を引くのは、距離だけで足りると分かってから
		for (int i = m_aKnown.Count() - 1; i >= 0; i--)
		{
			if (!IsCounted(m_aKnown[i], burst, range))
				m_aKnown.Remove(i);
		}

		if (m_aKnown.Count() < MIN_ENEMIES)
			return false;

		int reached;
		foreach (BaseTarget enemy : m_aKnown)
		{
			if (IsReached(burst, enemy.GetLastSeenPosition()))
				reached++;

			if (reached >= MIN_ENEMIES)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsCounted(notnull BaseTarget enemy, vector burst, float range)
	{
		return IsOnFoot(enemy) && SKM_Exposure.IsLiveTarget(enemy) && enemy.GetTimeSinceSeen() <= MEMORY_S && vector.Distance(enemy.GetLastSeenPosition(), burst) <= range;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsReached(vector burst, vector feet)
	{
		m_Trace.Start = burst;
		m_Trace.End = feet + Vector(0, BURST_M, 0);
		return ChimeraCharacter.TraceMoveWithoutCharacters(GetGame().GetWorld(), m_Trace) >= 1;
	}

	//------------------------------------------------------------------------------------------------
	// 壁の裏の味方も数える。弾が届くまでに、出てくるかもしれない
	protected bool HasFriendNear(notnull IEntity shooter, vector burst, float range)
	{
		SCR_ChimeraAIAgent agent = GetAgent(shooter);
		if (!agent)
			return true;

		array<AIAgent> agents = {};
		GetGame().GetAIWorld().GetAIAgents(agents);
		foreach (AIAgent other : agents)
		{
			if (IsFriendAtRisk(agent, other.GetControlledEntity(), burst, range))
				return true;
		}

		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		foreach (int player : players)
		{
			if (IsFriendAtRisk(agent, GetGame().GetPlayerManager().GetPlayerControlledEntity(player), burst, range))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_ChimeraAIAgent GetAgent(notnull IEntity shooter)
	{
		AIControlComponent control = AIControlComponent.Cast(shooter.FindComponent(AIControlComponent));
		if (!control)
			return null;

		return SCR_ChimeraAIAgent.Cast(control.GetControlAIAgent());
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsFriendAtRisk(notnull SCR_ChimeraAIAgent agent, IEntity entity, vector burst, float range)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(entity);
		if (!character || vector.Distance(character.GetOrigin(), burst) > range || character.GetCharacterController().IsDead() || agent.IsEnemy(character))
			return false;

		if (!character.IsInVehicle())
			return true;

		Vehicle vehicle = Vehicle.Cast(character.GetRootParent());
		return !vehicle || !SKM_ArmorMaps.IsArmored(vehicle);
	}
}
