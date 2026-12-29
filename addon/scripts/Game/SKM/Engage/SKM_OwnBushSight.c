//! 自分のそばの茂み越しに、敵を見て、撃てるようにする。兵士1人に1つ
// 本体の知覚は、どの茂みも、同じように視界を遮るとみる。茂みに隠れた兵士は、目の前の葉で、開けた所に立つ敵も見失う。
// さらに、見えない敵を撃つのは、遮る物が、敵までの半分より向こうにあるときだけなので、自分の茂みに隠れると、撃つこともできない
// (1.9.0.42、2026-12-28、専用サーバーで、茂みを出す前と後の見え方を比べた)。
// 顔のすぐ前の葉は、すき間から向こうが見えるので、そばの茂みだけ、ないものとして見直す。
// 茂みとの位置は兵士ごとに違うので、分隊でまとめられない。重い処理 (茂みと煙の検索、線) は、遮られた敵がいる間だけにし、数と間隔を限る
class SKM_OwnBushSight
{
	//! 茂みと、兵士の目のすき間の上限。1、2歩
	static const float NEAR_M = 2;
	// 本体が「見えている」とみる長さ (0.5秒) より、短くする
	protected static const float UPDATE_MS = 250;
	// 兵士1人が、1回に線を引く敵の数
	protected static const int TARGETS_MAX = 3;
	// 茂みの奥行きの上限。知覚の見通しから、遮る物がこれより遠いと分かる敵は、線を引かずに飛ばす
	protected static const float BUSH_DEPTH_MAX_M = 8;
	// 高い木は、葉ではなく、幹に隠れている
	protected static const float BUSH_HEIGHT_MAX_M = 6;
	// 知覚が何本も引く線と、こちらの1本の線のずれを見込む
	protected static const float BLOCKED_SLACK_M = 1;
	protected static const float BUSH_STEP_M = 0.5;
	// 本体が、見えない敵を撃つときに、遮る物との間に求める長さの割合と同じ
	protected static const float FIRE_CLEAR_SHARE = 0.5;

	protected static const int SIGHT_LAYERS = EPhysicsLayerDefs.ViewGeometry | EPhysicsLayerDefs.Foliage | EPhysicsLayerDefs.Projectile;

	protected IEntity m_Body;
	protected PerceptionComponent m_Perception;
	protected float m_fNextMs;
	protected ref TraceParam m_Trace = new TraceParam();
	//! 目から NEAR_M 以内の茂み。消えた物を指さないよう、見直すたびに探す
	protected ref array<IEntity> m_aBushes = {};
	protected ref array<BaseTarget> m_aTargets = {};
	//! 敵の今の場所と、最後に見た場所の、手前の煙。隠れた敵は、2つの場所が違う
	protected ref SKM_SmokeMemory m_SmokeToEnemy = new SKM_SmokeMemory();
	protected ref SKM_SmokeMemory m_SmokeToLastSeen = new SKM_SmokeMemory();
	//! 自分の茂み越しに見えている敵
	protected ref array<IEntity> m_aSeenThrough = {};
	//! 自分の茂み越しなら、最後に見た場所を撃てる敵
	protected ref array<IEntity> m_aFireThrough = {};
	//! 自分の茂み越しに見た後、まだ、じかに見えていない敵。見失った直後も、撃つ向きには茂みがある
	protected ref array<IEntity> m_aLastSeenThrough = {};

	//------------------------------------------------------------------------------------------------
	void SKM_OwnBushSight(notnull IEntity body, notnull PerceptionComponent perception)
	{
		m_Body = body;
		m_Perception = perception;
		m_Trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		m_Trace.LayerMask = SIGHT_LAYERS;
		m_Trace.ExcludeArray = m_aBushes;
	}

	//------------------------------------------------------------------------------------------------
	//! 気づいている敵のうち、自分の茂みだけに遮られている敵を、見えていることにする
	void Update(float nowMs)
	{
		if (nowMs < m_fNextMs)
			return;

		m_fNextMs = nowMs + UPDATE_MS;
		m_aSeenThrough.Clear();
		m_aFireThrough.Clear();
		m_aTargets.Clear();
		ChimeraCharacter body = ChimeraCharacter.Cast(m_Body);
		if (!body || body.IsInVehicle())
		{
			m_aLastSeenThrough.Clear();
			return;
		}

		m_Perception.GetTargetsList(m_aTargets, ETargetCategory.ENEMY);
		ForgetSeenOpenly();
		KeepBlocked();
		if (m_aTargets.IsEmpty())
			return;

		m_aBushes.Clear();
		FindBushes(body.EyePosition());
		if (m_aBushes.IsEmpty())
			return;

		m_SmokeToEnemy.Forget(nowMs);
		m_SmokeToLastSeen.Forget(nowMs);
		// 多いときは、最近見た敵を先にする。壁の裏などで見えないままの敵が、上限を使い続けないように
		for (int i = 0; i < TARGETS_MAX && !m_aTargets.IsEmpty(); i++)
		{
			int latest = 0;
			foreach (int index, BaseTarget candidate : m_aTargets)
			{
				if (candidate.GetTimeSinceSeen() < m_aTargets[latest].GetTimeSinceSeen())
					latest = index;
			}

			BaseTarget target = m_aTargets[latest];
			m_aTargets.Remove(latest);
			Look(body, target, nowMs);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void ForgetSeenOpenly()
	{
		array<IEntity> kept = {};
		foreach (BaseTarget target : m_aTargets)
		{
			if (target && m_aLastSeenThrough.Contains(target.GetTargetEntity()) && !IsSeenOpenly(target))
				kept.Insert(target.GetTargetEntity());
		}

		m_aLastSeenThrough = kept;
	}

	//------------------------------------------------------------------------------------------------
	//! m_aTargets を、手前で遮られている、自分の茂み越しかもしれない、徒歩の敵だけにする
	protected void KeepBlocked()
	{
		for (int i = m_aTargets.Count() - 1; i >= 0; i--)
		{
			BaseTarget target = m_aTargets[i];
			if (!SKM_Exposure.IsLiveTarget(target) || !IsOnFoot(target) || !IsBlocked(target) || GetBlockedM(target) > NEAR_M + BUSH_DEPTH_MAX_M)
				m_aTargets.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsOnFoot(notnull BaseTarget target)
	{
		ChimeraCharacter enemy = ChimeraCharacter.Cast(target.GetTargetEntity());
		return enemy && !enemy.IsInVehicle();
	}

	//------------------------------------------------------------------------------------------------
	//! 選んだ武器では、自分の茂み越しの敵を、撃たせないか
	// 手りゅう弾は、選ぶ前に止める (SCR_AIGroupInfoComponent)。選んだ後は、投げている途中かもしれないので、止めない
	bool MustHoldFire(notnull BaseTarget target, notnull SCR_AICombatComponent combat)
	{
		if (IsGunSelected(combat) || combat.GetSelectedWeaponType() == EWeaponType.WT_FRAGGRENADE)
			return false;

		IEntity enemy = target.GetTargetEntity();
		return m_aLastSeenThrough.Contains(enemy) || m_aFireThrough.Contains(enemy);
	}

	//------------------------------------------------------------------------------------------------
	//! 見えない敵を最後に見た場所を、自分の茂み越しに撃ってよいか。撃つ長さと速さの決め方は、本体に合わせる
	bool MayFireAtLastSeen(notnull BaseTarget target, notnull SCR_AICombatComponent combat, float threat, out float fireRate)
	{
		if (!m_aFireThrough.Contains(target.GetTargetEntity()) || !IsGunSelected(combat))
			return false;

		if (combat.GetCombatMode() == EAIGroupCombatMode.HOLD_FIRE || m_Perception.GetFriendlyInLineOfFire())
			return false;

		float distance = target.GetDistance();
		bool directDamage;
		float minM, maxM;
		combat.GetSelectedWeaponProperties(minM, maxM, directDamage);
		if (distance < minM || distance > maxM || target.GetTimeSinceSeen() >= GetFireLimitS(combat.GetSelectedWeaponType(), distance, threat))
			return false;

		fireRate = Math.Max(1, Math.Map(distance, 0, SCR_AICombatComponent.LONG_RANGE_COMBAT_DISTANCE, 2, 1)) * threat;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 自分の茂み越しに、相手にしている敵がいるか
	bool IsInUse()
	{
		return !m_aSeenThrough.IsEmpty() || !m_aFireThrough.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsGunSelected(notnull SCR_AICombatComponent combat)
	{
		BaseWeaponComponent weapon;
		int muzzleId;
		combat.GetSelectedWeapon(weapon, muzzleId);
		return IsGun(weapon, muzzleId);
	}

	//------------------------------------------------------------------------------------------------
	//! 自分の茂み越しに撃ってよい武器か。榴弾やロケットを、葉に当てて自分のそばで爆発させない
	// 小銃の下のグレネードランチャーは、武器の種類では小銃になるので、銃口の種類も見る
	static bool IsGun(BaseWeaponComponent weapon, int muzzleId)
	{
		if (!weapon)
			return false;

		EWeaponType type = weapon.GetWeaponType();
		if (type != EWeaponType.WT_RIFLE && type != EWeaponType.WT_SNIPERRIFLE && type != EWeaponType.WT_MACHINEGUN && type != EWeaponType.WT_HANDGUN)
			return false;

		array<BaseMuzzleComponent> muzzles = {};
		weapon.GetMuzzlesList(muzzles);
		return muzzles.IsIndexValid(muzzleId) && muzzles[muzzleId] && muzzles[muzzleId].GetMuzzleType() == EMuzzleType.MT_BaseMuzzle;
	}

	//------------------------------------------------------------------------------------------------
	//! 最後に見てから、何秒の間、撃ってよいか。本体が、見えない敵を撃つ長さに合わせる
	protected static float GetFireLimitS(EWeaponType weapon, float distance, float threat)
	{
		float limitS = SCR_AICombatComponent.TARGET_MAX_LAST_SEEN_INDIRECT_ATTACK;
		if (weapon == EWeaponType.WT_MACHINEGUN)
			limitS = SCR_AICombatComponent.TARGET_MAX_LAST_SEEN_INDIRECT_ATTACK_MG;
		else if (distance < SCR_AICombatComponent.CLOSE_RANGE_COMBAT_DISTANCE)
			limitS = SCR_AICombatComponent.TARGET_MAX_LAST_SEEN_INDIRECT_ATTACK_CLOSE;

		return Math.Max(SCR_AICombatComponent.TARGET_MIN_LAST_SEEN_INDIRECT_ATTACK, limitS * threat);
	}

	//------------------------------------------------------------------------------------------------
	//! 本体の知覚が、何にも遮られずに見ているか
	protected bool IsSeenOpenly(notnull BaseTarget target)
	{
		return target.GetTraceFraction() >= 1 && target.GetExposure() > 0;
	}

	//------------------------------------------------------------------------------------------------
	// 見通しが 0 なのは、視野の外か、知覚の届く距離の外なので、見えることにしない
	protected bool IsBlocked(notnull BaseTarget target)
	{
		if (target.GetTraceFraction() <= 0 || IsSeenOpenly(target))
			return false;

		return target.GetTimeSinceSeen() < SCR_AICombatComponent.TARGET_MAX_LAST_SEEN_INDIRECT_ATTACK_CLOSE;
	}

	//------------------------------------------------------------------------------------------------
	//! 目から、知覚の視線を遮る所までの長さ
	// 目が茂みの中にあると、見通しは 1 (通っている) のまま、体の見える割合だけが 0 になる (1.9.0.42、2026-12-28)
	protected float GetBlockedM(notnull BaseTarget target)
	{
		float share = target.GetTraceFraction();
		if (share >= 1 && target.GetExposure() <= 0)
			return 0;

		return share * target.GetDistance();
	}

	//------------------------------------------------------------------------------------------------
	//! 自分の茂み越しに、見えるか、最後に見た場所を撃てるかを確かめて、覚える
	protected void Look(notnull ChimeraCharacter body, notnull BaseTarget target, float nowMs)
	{
		ChimeraCharacter enemy = ChimeraCharacter.Cast(target.GetTargetEntity());
		vector eye = body.EyePosition();
		float blockedM = GetBlockedM(target);
		if (CanSee(eye, enemy, target.GetTimeSinceSeen(), blockedM, nowMs))
		{
			target.UpdateLastSeenPosition(enemy.GetOrigin(), GetGame().GetPerceptionManager().GetTime());
			m_aSeenThrough.Insert(enemy);
			if (!m_aLastSeenThrough.Contains(enemy))
				m_aLastSeenThrough.Insert(enemy);

			return;
		}

		// 見えていない敵の今の場所は、知らないはずのこと。撃つかは、最後に見た場所だけで決める
		vector lastSeen = target.GetLastSeenPosition() + Vector(0, 1, 0);
		if (IsBlockedByOwnBush(eye, lastSeen, blockedM) && !m_SmokeToLastSeen.IsBetween(eye, lastSeen, enemy, nowMs) && ClearShare(eye, lastSeen) > FIRE_CLEAR_SHARE)
			m_aFireThrough.Insert(enemy);
	}

	//------------------------------------------------------------------------------------------------
	protected bool CanSee(vector eye, notnull ChimeraCharacter enemy, float sinceSeenS, float blockedM, float nowMs)
	{
		// 見失って久しい敵を、見つけ直すことはしない。本体が、目標として持ち続ける長さに合わせる。
		// 伏せた敵は、草に隠れる。スクリプトの線は草に当たらないので、見えるとは言えない
		if (sinceSeenS >= SCR_AICombatComponent.TARGET_MAX_LAST_SEEN || enemy.GetCharacterController().GetStance() == ECharacterStance.PRONE)
			return false;

		vector enemyEye = enemy.EyePosition();
		if (!IsBlockedByOwnBush(eye, enemyEye, blockedM) || m_SmokeToEnemy.IsBetween(eye, enemyEye, enemy, nowMs))
			return false;

		// 離れた茂みの向こうが見えるかは、この2本で、本体の知覚とほぼ合う。茂みを囲む箱で見ると、上や端から見える敵まで見えなくなる
		// (2026-12-29、離れた茂みだけを置いて、28か所で比べた)
		return ClearShare(eye, enemyEye) >= 1 && ClearShare(eye, vector.Lerp(enemy.GetOrigin(), enemyEye, 0.7)) >= 1;
	}

	//------------------------------------------------------------------------------------------------
	//! from から to へ、自分のそばの茂みを飛ばして、何かに当たるまでの割合 (0〜1)
	protected float ClearShare(vector from, vector to)
	{
		m_Trace.Start = from;
		m_Trace.End = to;
		return ChimeraCharacter.TraceMoveWithoutCharacters(GetGame().GetWorld(), m_Trace);
	}

	//------------------------------------------------------------------------------------------------
	// 茂みは、線を当てずに、囲む箱で見分ける。知覚が遮られたとみる茂みでも、スクリプトの1本の線は、葉のすき間を抜けることがある
	// (1.9.0.42、2026-12-28、しゃがんだ兵士の 1 m 先の茂みで確認)
	protected void FindBushes(vector eye)
	{
		GetGame().GetWorld().QueryEntitiesBySphere(eye, NEAR_M, AddBush, null, EQueryEntitiesFlags.STATIC);
	}

	//------------------------------------------------------------------------------------------------
	protected bool AddBush(IEntity entity)
	{
		if (!BaseTree.Cast(entity))
			return true;

		vector mins, maxs;
		entity.GetWorldBounds(mins, maxs);
		if (maxs[1] - entity.GetOrigin()[1] < BUSH_HEIGHT_MAX_M)
			m_aBushes.Insert(entity);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 敵への線を遮っている所が、自分のそばの茂みの中か。茂みの手前や向こうの、草や別の物に遮られているなら、透けて見えない
	protected bool IsBlockedByOwnBush(vector eye, vector enemyEye, float blockedM)
	{
		vector dir = vector.Direction(eye, enemyEye).Normalized();
		float startM = Math.Max(0, blockedM - BLOCKED_SLACK_M);
		float endM = blockedM + BLOCKED_SLACK_M;
		// 遮る所が分からない (0) のは、目が茂みの中にあるときだけのはず。茂みの脇で、霧などのために 0 になっても、茂みのせいにしない
		if (blockedM <= 0)
			endM = 0;

		foreach (IEntity bush : m_aBushes)
		{
			if (IsLineInBounds(bush, eye, dir, startM, endM, BUSH_STEP_M))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! from から dir へ伸ばした線の、startM から endM までが、エンティティを囲む箱に入るか
	static bool IsLineInBounds(notnull IEntity entity, vector from, vector dir, float startM, float endM, float stepM)
	{
		vector mins, maxs;
		entity.GetWorldBounds(mins, maxs);
		for (float alongM = startM; alongM <= endM; alongM += stepM)
		{
			vector point = from + dir * alongM;
			if (point[0] >= mins[0] && point[0] <= maxs[0] && point[1] >= mins[1] && point[1] <= maxs[1] && point[2] >= mins[2] && point[2] <= maxs[2])
				return true;
		}

		return false;
	}
}
