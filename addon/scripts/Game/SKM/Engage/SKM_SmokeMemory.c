//! 兵士と敵の間に、視界を遮る煙があるか。敵ごとに、結果を1秒覚える
// 煙には、当たり判定がなく、線では分からない。知覚は煙でも遮られるが、自分の茂みに先に遮られると、その向こうの煙は値に出ない
// (1.9.0.42、2026-12-28)
class SKM_SmokeMemory
{
	// 煙は、数十秒は残る。探す範囲が敵までの長さになるので、見直すたびには探さない
	protected static const float KEEP_MS = 1000;
	protected static const float STEP_M = 2;

	// 3つの配列の同じ番号が、同じ敵
	protected ref array<IEntity> m_aEnemies = {};
	protected ref array<float> m_aUntilMs = {};
	protected ref array<bool> m_aResults = {};
	protected ref array<IEntity> m_aSmokes = {};

	//------------------------------------------------------------------------------------------------
	void Forget(float nowMs)
	{
		for (int i = m_aEnemies.Count() - 1; i >= 0; i--)
		{
			if (m_aEnemies[i] && nowMs < m_aUntilMs[i])
				continue;

			m_aEnemies.Remove(i);
			m_aUntilMs.Remove(i);
			m_aResults.Remove(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	bool IsBetween(vector from, vector to, notnull IEntity enemy, float nowMs)
	{
		int known = m_aEnemies.Find(enemy);
		if (known >= 0)
			return m_aResults[known];

		bool found = Search(from, to);
		m_aEnemies.Insert(enemy);
		m_aUntilMs.Insert(nowMs + KEEP_MS);
		m_aResults.Insert(found);
		return found;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Search(vector from, vector to)
	{
		vector mins, maxs;
		for (int i = 0; i < 3; i++)
		{
			mins[i] = Math.Min(from[i], to[i]);
			maxs[i] = Math.Max(from[i], to[i]);
		}

		GetGame().GetWorld().QueryEntitiesByAABB(mins, maxs, AddSmoke, null, EQueryEntitiesFlags.DYNAMIC);
		vector dir = vector.Direction(from, to).Normalized();
		bool found;
		foreach (IEntity smoke : m_aSmokes)
		{
			found = found || SKM_OwnBushSight.IsLineInBounds(smoke, from, dir, 0, vector.Distance(from, to), STEP_M);
		}

		m_aSmokes.Clear();
		return found;
	}

	//------------------------------------------------------------------------------------------------
	protected bool AddSmoke(IEntity entity)
	{
		if (!ParticleEffectEntity.Cast(entity) || !entity.GetVObject())
			return true;

		// 銃口や排気の煙も、名前に smoke が付く。視界を遮るための煙だけにする
		string effect = entity.GetVObject().GetResourceName();
		effect.ToLower();
		if (effect.Contains("smoke") && (effect.Contains("grenade") || effect.Contains("mortar") || effect.Contains("shell")))
			m_aSmokes.Insert(entity);

		return true;
	}
}
