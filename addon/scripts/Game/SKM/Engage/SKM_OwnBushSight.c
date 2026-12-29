//! 自分のそばの茂み越しに、敵を見て、撃てるようにする。兵士1人に1つ
// 本体の知覚は、どの茂みも、同じように視界を遮るとみる。茂みに隠れた兵士は、目の前の葉で、開けた所に立つ敵も見失う。
// さらに、見えない敵を撃つのは、遮る物が、敵までの半分より向こうにあるときだけなので、自分の茂みに隠れると、撃つこともできない
// (1.9.0.42、2026-12-28、専用サーバーで、茂みを出す前と後の見え方を比べた)。
// 顔のすぐ前の葉は、すき間から向こうが見えるので、そばの茂みだけ、ないものとして見直す。
// 茂みとの位置は兵士ごとに違うので、分隊でまとめられない。見えている扱いは 0.5秒で切れるので、結果を数秒使い回すこともできない。
// 重い処理 (茂みと煙の検索、線) は、近くで遮られた敵か、茂み越しに見失った敵がいる間だけにし、数と間隔を限る
class SKM_OwnBushSight
{
	//! 茂みと、兵士の目のすき間の上限。1、2歩
	static const float NEAR_M = 2;
	// 本体が「見えている」とみる長さ (0.5秒) より、短くする
	protected static const float UPDATE_MS = 250;
	// 兵士1人が、1回に調べる敵の数。このほかに、いちばん長く調べていない敵を、1人調べる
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
	// 草は、スクリプトの線に当たらない。草地の上を、これより低く通る視線は、本体の知覚でも、たいてい遮られる。
	// 茂みのない所で、姿勢と場所を変えて、本体の見え方と比べた。値を決めた 1037回では、88% が合い (草を見ないと 67%)、
	// 別の場所の 511回では、80% (同じく 61%) だった (1.9.0.42、2026-12-29、Arland の 30〜80 m)
	protected static const float GRASS_CLEAR_M = 0.9;
	// 目のそばの草では、ほとんど遮られない (値を決めた測定で、見えなかった 340回のうち、10 m 以内で遮られたのは 6回)。敵のそばでは、線は、敵の目の高さに近づくだけ
	protected static const float GRASS_FROM_M = 8;
	protected static const float GRASS_UNTIL_M = 3;
	protected static const float GRASS_STEP_M = 4;
	protected static const string GRASS_NAME = "Grass";

	// 目と銃口のずれを見込む。0.3 では、立った兵士の目からの線が、6 m 先の味方の頭のすぐ上を通ったときに、見落とした (2026-12-29)。
	// 遠くでの弾の散らばりまでは、見込まない
	protected static const float FRIEND_RADIUS_M = 0.5;
	// 撃ってよいかは、撃つ行動が続く間、何度も尋ねられる。走る味方 (秒速 5 m ほど) が、半径の分だけ動く時間は、前の答えを使う
	protected static const float FRIEND_CHECK_MS = 100;

	protected static const int SIGHT_LAYERS = EPhysicsLayerDefs.ViewGeometry | EPhysicsLayerDefs.Foliage | EPhysicsLayerDefs.Projectile;

	protected IEntity m_Body;
	protected PerceptionComponent m_Perception;
	protected float m_fNextMs;
	protected ref TraceParam m_Trace = new TraceParam();
	protected ref TraceSphere m_FriendTrace = new TraceSphere();
	protected ref TraceParam m_GroundTrace = new TraceParam();
	protected SCR_ChimeraAIAgent m_Agent;
	protected IEntity m_FriendCheckedFor;
	protected float m_fFriendCheckMs;
	protected bool m_bFriendTowards;
	//! 目から NEAR_M 以内の茂み。消えた物を指さないよう、見直すたびに探す
	protected ref array<IEntity> m_aBushes = {};
	protected ref array<BaseTarget> m_aTargets = {};
	//! 敵の今の場所と、最後に見た場所の、手前の煙。隠れた敵は、2つの場所が違う
	protected ref SKM_SmokeMemory m_SmokeToEnemy = new SKM_SmokeMemory();
	protected ref SKM_SmokeMemory m_SmokeToLastSeen = new SKM_SmokeMemory();
	//! 自分の茂み越しなら、最後に見た場所を撃てる敵
	protected ref array<IEntity> m_aFireThrough = {};
	//! 自分の茂み越しに、見えたか、最後に見た場所を撃てた後、まだ、じかに見えていない敵。兵士が茂みから外れても、戻ることがあるので、覚えておく
	protected ref array<IEntity> m_aSeenThrough = {};
	//! そのうち、撃つ向きに、今も自分の茂みがある敵
	protected ref array<IEntity> m_aBehindBush = {};
	//! 調べても見えなかった敵。先に調べたものが前
	protected ref array<IEntity> m_aNotSeen = {};
	//! 調べた敵。先に調べたものが前
	protected ref array<IEntity> m_aTurns = {};

	//------------------------------------------------------------------------------------------------
	void SKM_OwnBushSight(notnull IEntity body, notnull PerceptionComponent perception)
	{
		m_Body = body;
		m_Perception = perception;
		m_Trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		m_Trace.LayerMask = SIGHT_LAYERS;
		m_Trace.ExcludeArray = m_aBushes;
		m_FriendTrace.Flags = TraceFlags.ENTS;
		m_FriendTrace.LayerMask = EPhysicsLayerDefs.Projectile;
		m_FriendTrace.Radius = FRIEND_RADIUS_M;
		m_FriendTrace.Exclude = body;
		m_GroundTrace.Flags = TraceFlags.WORLD;
		m_GroundTrace.LayerMask = -1;
	}

	//------------------------------------------------------------------------------------------------
	//! 気づいている敵のうち、自分の茂みだけに遮られている敵を、見えていることにする
	void Update(float nowMs)
	{
		if (nowMs < m_fNextMs)
			return;

		m_fNextMs = nowMs + UPDATE_MS;
		ChimeraCharacter body = ChimeraCharacter.Cast(m_Body);
		if (!body || body.IsInVehicle())
		{
			m_aSeenThrough.Clear();
			ForgetBushes();
			return;
		}

		m_aTargets.Clear();
		m_Perception.GetTargetsList(m_aTargets, ETargetCategory.ENEMY);
		KeepCandidates();
		m_aSeenThrough = KeepListed(m_aSeenThrough);
		if (m_aTargets.IsEmpty())
		{
			ForgetBushes();
			return;
		}

		m_aBushes.Clear();
		FindBushes(body.EyePosition());
		if (m_aBushes.IsEmpty())
		{
			ForgetBushes();
			return;
		}

		m_SmokeToEnemy.Forget(nowMs);
		m_SmokeToLastSeen.Forget(nowMs);
		m_aBehindBush = KeepListed(m_aBehindBush);
		m_aFireThrough = KeepListed(m_aFireThrough);
		m_aNotSeen = KeepListed(m_aNotSeen);
		m_aTurns = KeepListed(m_aTurns);
		for (int i = 0; i < TARGETS_MAX && !m_aTargets.IsEmpty(); i++)
		{
			int first = 0;
			foreach (int index, BaseTarget candidate : m_aTargets)
			{
				if (IsBefore(candidate, m_aTargets[first]))
					first = index;
			}

			BaseTarget target = m_aTargets[first];
			m_aTargets.Remove(first);
			Look(body, target, nowMs);
		}

		// 近くの3人が見えている間も、待っている敵を、1人ずつは調べる。前に出した答えを、使い続けないため
		BaseTarget longest;
		foreach (BaseTarget waiting : m_aTargets)
		{
			if (!longest || m_aTurns.Find(waiting.GetTargetEntity()) < m_aTurns.Find(longest.GetTargetEntity()))
				longest = waiting;
		}

		if (longest)
			Look(body, longest, nowMs);
	}

	//------------------------------------------------------------------------------------------------
	protected void ForgetBushes()
	{
		m_aBehindBush.Clear();
		m_aFireThrough.Clear();
		m_aNotSeen.Clear();
		m_aTurns.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! m_aTargets にいる敵だけを、順番を変えずに残す
	protected array<IEntity> KeepListed(notnull array<IEntity> enemies)
	{
		array<IEntity> listed = {};
		foreach (BaseTarget target : m_aTargets)
		{
			listed.Insert(target.GetTargetEntity());
		}

		array<IEntity> kept = {};
		foreach (IEntity enemy : enemies)
		{
			if (enemy && listed.Contains(enemy))
				kept.Insert(enemy);
		}

		return kept;
	}

	//------------------------------------------------------------------------------------------------
	//! どちらの敵を先に調べるか
	// 見えなかった敵は、後に回し、その中では順番に調べる。壁の裏の敵が、上限を使い続けて、開けた所の敵を調べられなくなるのを防ぐ
	protected bool IsBefore(notnull BaseTarget one, notnull BaseTarget other)
	{
		int oneTurn = m_aNotSeen.Find(one.GetTargetEntity());
		int otherTurn = m_aNotSeen.Find(other.GetTargetEntity());
		if (oneTurn != otherTurn)
			return oneTurn < otherTurn;

		return GetLastSeenM(one) < GetLastSeenM(other);
	}

	//------------------------------------------------------------------------------------------------
	//! m_aTargets を、自分の茂み越しかもしれない敵だけにする
	protected void KeepCandidates()
	{
		for (int i = m_aTargets.Count() - 1; i >= 0; i--)
		{
			if (!SKM_Exposure.IsLiveTarget(m_aTargets[i]) || !IsCandidate(m_aTargets[i]))
				m_aTargets.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsCandidate(notnull BaseTarget target)
	{
		if (IsSeenOpenly(target) || target.GetTimeSinceSeen() >= SCR_AICombatComponent.TARGET_MAX_LAST_SEEN_INDIRECT_ATTACK_CLOSE)
			return false;

		// 茂み越しに見た敵を見失った後、どこへ動いたか、車両に乗ったかは、知らないはずのこと。最後に見た場所を撃つかは、それでは決めない
		return m_aSeenThrough.Contains(target.GetTargetEntity()) || IsBlockedNearby(target);
	}

	//------------------------------------------------------------------------------------------------
	//! 最後に見た場所までの長さ
	// 本体の GetDistance は、隠れた敵の、今の場所までの長さになる
	protected float GetLastSeenM(notnull BaseTarget target)
	{
		return vector.Distance(m_Body.GetOrigin(), target.GetLastSeenPosition());
	}

	//------------------------------------------------------------------------------------------------
	//! 徒歩の敵が、今、自分の茂みがありうる所で遮られているか
	// 見通しが 0 なのは、視野の外か、知覚の届く距離の外なので、見えることにしない
	protected bool IsBlockedNearby(notnull BaseTarget target)
	{
		return IsOnFoot(target) && target.GetTraceFraction() > 0 && GetBlockedM(target) <= NEAR_M + BUSH_DEPTH_MAX_M;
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
		if (IsGunSelected(combat) || IsGrenadeSelected(combat))
			return false;

		return m_aBehindBush.Contains(target.GetTargetEntity());
	}

	//------------------------------------------------------------------------------------------------
	//! 見えない敵を最後に見た場所を、自分の茂み越しに撃ってよいか。撃つ長さと速さの決め方は、本体に合わせる
	bool MayFireAtLastSeen(notnull BaseTarget target, notnull SCR_AICombatComponent combat, float threat, out float fireRate)
	{
		if (!m_aFireThrough.Contains(target.GetTargetEntity()) || !IsGunSelected(combat))
			return false;

		float distance = GetLastSeenM(target);
		bool directDamage;
		float minM, maxM;
		combat.GetSelectedWeaponProperties(minM, maxM, directDamage);
		if (distance < minM || distance > maxM || target.GetTimeSinceSeen() >= GetFireLimitS(combat.GetSelectedWeaponType(), distance, threat))
			return false;

		if (IsFireForbidden(combat, target))
			return false;

		fireRate = Math.Max(1, Math.Map(distance, 0, SCR_AICombatComponent.LONG_RANGE_COMBAT_DISTANCE, 2, 1)) * threat;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsFireForbidden(notnull SCR_AICombatComponent combat, notnull BaseTarget target)
	{
		return combat.GetCombatMode() == EAIGroupCombatMode.HOLD_FIRE || IsFriendAhead() || HasFriendTowards(combat, target);
	}

	//------------------------------------------------------------------------------------------------
	//! 本体が、射線に味方がいるとみているか
	protected bool IsFriendAhead()
	{
		return m_Perception.GetFriendlyInLineOfFire();
	}

	//------------------------------------------------------------------------------------------------
	//! 敵を最後に見た場所への線の近くに、味方がいるか。少しの間は、前の答えを使う
	protected bool HasFriendTowards(notnull SCR_AICombatComponent combat, notnull BaseTarget target)
	{
		float nowMs = GetGame().GetWorld().GetWorldTime();
		if (m_FriendCheckedFor == target.GetTargetEntity() && nowMs - m_fFriendCheckMs < FRIEND_CHECK_MS)
			return m_bFriendTowards;

		m_FriendCheckedFor = target.GetTargetEntity();
		m_fFriendCheckMs = nowMs;
		m_bFriendTowards = IsFriendTowards(combat, target.GetLastSeenPosition() + Vector(0, 1, 0));
		return m_bFriendTowards;
	}

	//------------------------------------------------------------------------------------------------
	//! 目から to への線の近くに、敵ではない、生きている人がいるか
	// 本体の GetFriendlyInLineOfFire は、今見ている向きで決まる。見失って横を見ている間は、味方がいないと答えるので、
	// 向き直って撃つと、次に確かめるまでに、数発が味方へ飛ぶ (1.9.0.42、2026-12-29、6 m 先に味方を立たせた15回のうち、5回)
	protected bool IsFriendTowards(notnull SCR_AICombatComponent combat, vector to)
	{
		m_Agent = combat.GetAiAgent();
		if (!m_Agent)
			return false;

		// 隣に並んだ味方まで、線の上にいるとみなさないよう、半径の分だけ前から始める
		vector eye = ChimeraCharacter.Cast(m_Body).EyePosition();
		m_FriendTrace.Start = eye + vector.Direction(eye, to).Normalized() * FRIEND_RADIUS_M;
		m_FriendTrace.End = to;
		return GetGame().GetWorld().TraceMove(m_FriendTrace, IsLivingFriend) < 1;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsLivingFriend(notnull IEntity entity)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(entity);
		return character && !character.GetCharacterController().IsDead() && !m_Agent.IsEnemy(character);
	}

	//------------------------------------------------------------------------------------------------
	//! 自分の茂み越しに、相手にしている敵がいるか。見失った敵も含む
	bool IsInUse()
	{
		return !m_aBehindBush.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsGrenadeSelected(notnull SCR_AICombatComponent combat)
	{
		return combat.GetSelectedWeaponType() == EWeaponType.WT_FRAGGRENADE;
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
		IEntity enemy = target.GetTargetEntity();
		m_aTurns.RemoveItemOrdered(enemy);
		m_aTurns.Insert(enemy);
		m_aNotSeen.RemoveItemOrdered(enemy);
		m_aFireThrough.RemoveItem(enemy);
		m_aBehindBush.RemoveItem(enemy);
		vector eye = body.EyePosition();
		if (IsBlockedNearby(target) && CanSee(eye, ChimeraCharacter.Cast(enemy), target.GetTimeSinceSeen(), GetBlockedM(target), nowMs))
		{
			target.UpdateLastSeenPosition(enemy.GetOrigin(), GetGame().GetPerceptionManager().GetTime());
			m_aBehindBush.Insert(enemy);
			RememberSeenThrough(enemy);
			return;
		}

		m_aNotSeen.Insert(enemy);
		// 見えていない敵の今の場所は、知らないはずのこと。撃つかは、最後に見た場所だけで決める
		vector lastSeen = target.GetLastSeenPosition() + Vector(0, 1, 0);
		if (!IsOwnBushTowards(eye, lastSeen, 0, Math.Min(NEAR_M + BUSH_DEPTH_MAX_M, vector.Distance(eye, lastSeen))))
			return;

		if (!m_SmokeToLastSeen.IsBetween(eye, lastSeen, enemy, nowMs) && ClearShare(eye, lastSeen) > FIRE_CLEAR_SHARE)
		{
			m_aFireThrough.Insert(enemy);
			RememberSeenThrough(enemy);
		}

		// 茂み越しに見ても撃ってもいない敵 (近くの壁の裏など) には、手りゅう弾を止めない。茂みを囲む箱は大きく、そばに茂みがあるだけで、投げられなくなる
		if (m_aSeenThrough.Contains(enemy))
			m_aBehindBush.Insert(enemy);
	}

	//------------------------------------------------------------------------------------------------
	protected void RememberSeenThrough(notnull IEntity enemy)
	{
		if (!m_aSeenThrough.Contains(enemy))
			m_aSeenThrough.Insert(enemy);
	}

	//------------------------------------------------------------------------------------------------
	protected bool CanSee(vector eye, notnull ChimeraCharacter enemy, float sinceSeenS, float blockedM, float nowMs)
	{
		// 見失って久しい敵を、見つけ直すことはしない。本体が、目標として持ち続ける長さに合わせる。
		// 伏せた敵は、足元の草に隠れる。途中の草だけを見る IsBehindGrass では、分からない
		if (sinceSeenS >= SCR_AICombatComponent.TARGET_MAX_LAST_SEEN || enemy.GetCharacterController().GetStance() == ECharacterStance.PRONE)
			return false;

		vector enemyEye = enemy.EyePosition();
		if (!IsBlockedByOwnBush(eye, enemyEye, blockedM) || m_SmokeToEnemy.IsBetween(eye, enemyEye, enemy, nowMs))
			return false;

		// 離れた茂みの向こうが見えるかは、この2本で、本体の知覚とほぼ合う。茂みを囲む箱で見ると、上や端から見える敵まで見えなくなる
		// (2026-12-29、離れた茂みだけを置いて、28か所で比べた)
		return ClearShare(eye, enemyEye) >= 1 && ClearShare(eye, vector.Lerp(enemy.GetOrigin(), enemyEye, 0.7)) >= 1 && !IsBehindGrass(eye, enemyEye);
	}

	//------------------------------------------------------------------------------------------------
	//! 敵の目への線が、途中の草に遮られそうか
	protected bool IsBehindGrass(vector eye, vector enemyEye)
	{
		float distance = vector.Distance(eye, enemyEye);
		for (float alongM = GRASS_FROM_M; alongM < distance - GRASS_UNTIL_M; alongM += GRASS_STEP_M)
		{
			vector point = vector.Lerp(eye, enemyEye, alongM / distance);
			float groundY = GetGame().GetWorld().GetSurfaceY(point[0], point[2]);
			if (point[1] - groundY < GRASS_CLEAR_M && IsGrassAt(Vector(point[0], groundY, point[2])))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 地面の材質が、草地か
	protected bool IsGrassAt(vector ground)
	{
		m_GroundTrace.Start = ground + Vector(0, 0.5, 0);
		m_GroundTrace.End = ground - Vector(0, 0.5, 0);
		return GetGame().GetWorld().TraceMove(m_GroundTrace, null) < 1 && m_GroundTrace.TraceMaterial.Contains(GRASS_NAME);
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
	// 切り株と倒木も、本体では、茂みと同じ Tree。幹は弾を止める (1.9.0.42、2026-12-29、島にある植物の種類を並べて確認)
	protected bool AddBush(IEntity entity)
	{
		if (!BaseTree.Cast(entity))
			return true;

		TreeClass data = TreeClass.Cast(entity.GetPrefabData());
		if (data && data.SoundType == ETreeSoundTypes.Stump)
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
		// 遮る所が分からない (0) のは、目が茂みの中にあるときだけのはず。茂みの脇で、霧などのために 0 になっても、茂みのせいにしない
		if (blockedM <= 0)
			return IsOwnBushTowards(eye, enemyEye, 0, 0);

		return IsOwnBushTowards(eye, enemyEye, Math.Max(0, blockedM - BLOCKED_SLACK_M), blockedM + BLOCKED_SLACK_M);
	}

	//------------------------------------------------------------------------------------------------
	//! from から to へ向かう線の、startM から endM までに、自分のそばの茂みがあるか
	protected bool IsOwnBushTowards(vector from, vector to, float startM, float endM)
	{
		vector dir = vector.Direction(from, to).Normalized();
		foreach (IEntity bush : m_aBushes)
		{
			if (IsLineInBounds(bush, from, dir, startM, endM, BUSH_STEP_M))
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
