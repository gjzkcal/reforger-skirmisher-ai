//! 主砲で歩兵を撃つときに、狙う高さを決める
// 本体は、胸を狙う。150 m で、腕前50の砲手の弾は、1 m ほどずれ、体の横か上を通り抜けて、遠くで爆発する。5発撃っても、
// 誰も倒れなかった (Mod の M1A1。1.9.0.42、2027-01-01)。地面や後ろの壁に当たりやすい高さを狙えば、外れても、近くで爆発する
class SKM_CrowdAim
{
	// ずれの標準偏差を、何段に分けるか
	protected static const int STEPS_PER_SIGMA = 4;
	// 狙う高さの候補。足元から上下に、この段数まで
	protected static const int AIM_STEPS = 6;
	// ずれは、標準偏差の1.5倍まで見込む
	protected static const int MISS_STEPS = 6;
	protected static const float MIN_STEP_M = 0.1;
	// 正規分布の、標準偏差1つ分のずれの起きやすさ。中心を 1 とする
	protected static const float GAUSS_AT_SIGMA = 0.6065;

	protected ref TraceParam m_Trace = new TraceParam();
	protected ref array<float> m_aNear = {};
	// 見えている敵を最後に狙ったときの、ずれの標準偏差を、敵までの距離で割ったもの。まだなければ -1
	protected float m_fSpreadShare = -1;

	//------------------------------------------------------------------------------------------------
	void SKM_CrowdAim()
	{
		m_Trace.LayerMask = EPhysicsLayerDefs.Projectile | EPhysicsLayerDefs.Terrain;
		m_Trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
	}

	//------------------------------------------------------------------------------------------------
	//! \param spread 狙いのずれの標準偏差 (m)
	//! \param range 爆発の範囲 (m)
	//! \return 狙う所。本体が選んだ点のままにするなら、false
	bool FindSpot(notnull IEntity shooter, notnull BaseTarget target, float spread, float range, out vector outSpot)
	{
		vector muzzle;
		if (!GetMuzzle(shooter, muzzle))
			return false;

		vector feet = target.GetLastSeenPosition();
		m_fSpreadShare = spread / GetDistance(muzzle, feet);
		outSpot = feet + Vector(0, GetHeight(shooter, muzzle, feet, spread, range), 0);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 隠れた敵を撃てるか。狙いのずれの大きさは、砲手が、見えている敵を一度狙うまで分からない。どの敵を狙ったかは問わない
	bool CanFireAtHidden()
	{
		return m_fSpreadShare >= 0;
	}

	//------------------------------------------------------------------------------------------------
	//! 隠れた敵を撃つときに、狙う所。腕前によるずれを含む
	// 本体は、隠れた敵のいるあたりを、横に掃くように撃つ。1発ずつ撃つ主砲では、ほとんどが、上か横へ外れる (1.9.0.42、2027-01-01)
	bool FindHiddenSpot(notnull IEntity shooter, notnull BaseTarget target, float range, out vector outSpot)
	{
		vector muzzle;
		if (!CanFireAtHidden() || !GetMuzzle(shooter, muzzle))
			return false;

		vector feet = target.GetLastSeenPosition();
		float spread = m_fSpreadShare * GetDistance(muzzle, feet);
		outSpot = feet + Vector(0, GetHeight(shooter, muzzle, feet, spread, range), 0);
		vector ahead = vector.Direction(muzzle, outSpot).Normalized();
		vector right = Vector(ahead[2], 0, -ahead[0]).Normalized();
		outSpot = outSpot + right * Math.RandomGaussFloat(spread, 0) + vector.Up * Math.RandomGaussFloat(spread, 0);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool GetMuzzle(notnull IEntity shooter, out vector outMuzzle)
	{
		TurretControllerComponent turret = SKM_AimSpread.GetTurret(shooter);
		vector muzzle[4];
		if (!turret || !turret.GetWeaponManager().GetCurrentMuzzleTransform(muzzle))
			return false;

		outMuzzle = muzzle[3];
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static float GetDistance(vector muzzle, vector feet)
	{
		return Math.Max(1, vector.Distance(muzzle, feet));
	}

	//------------------------------------------------------------------------------------------------
	//! \return 狙う高さ。足元から上に何 m か
	protected float GetHeight(notnull IEntity shooter, vector muzzle, vector feet, float spread, float range)
	{
		float step = Math.Max(MIN_STEP_M, spread / STEPS_PER_SIGMA);
		m_Trace.Exclude = shooter.GetRootParent();
		m_aNear.Clear();
		int last = AIM_STEPS + MISS_STEPS;
		for (int i = -last; i <= last; i++)
		{
			m_aNear.Insert(GetNearness(muzzle, feet, i * step, range));
		}

		int best;
		float bestScore = -1;
		for (int aim = -AIM_STEPS; aim <= AIM_STEPS; aim++)
		{
			float score = GetScore(aim + last);
			if (score <= bestScore)
				continue;

			bestScore = score;
			best = aim;
		}

		return best * step;
	}

	//------------------------------------------------------------------------------------------------
	protected float GetScore(int center)
	{
		float score;
		for (int miss = -MISS_STEPS; miss <= MISS_STEPS; miss++)
		{
			float sigmas = miss * 1.0 / STEPS_PER_SIGMA;
			score += m_aNear[center + miss] * Math.Pow(GAUSS_AT_SIGMA, sigmas * sigmas);
		}

		return score;
	}

	//------------------------------------------------------------------------------------------------
	//! \return その高さへ撃った弾が、敵のどれだけ近くで爆発するか。0 (範囲の外) から 1
	protected float GetNearness(vector muzzle, vector feet, float height, float range)
	{
		vector path = feet + Vector(0, height, 0) - muzzle;
		m_Trace.Start = muzzle;
		m_Trace.End = muzzle + path * (1 + range / path.Length());
		float hit = ChimeraCharacter.TraceMoveWithoutCharacters(GetGame().GetWorld(), m_Trace);
		if (hit >= 1)
			return 0;

		vector burst = vector.Lerp(m_Trace.Start, m_Trace.End, hit);
		return Math.Max(0, 1 - vector.Distance(burst, feet) / range);
	}
}
