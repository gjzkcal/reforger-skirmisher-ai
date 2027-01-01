//! 弾が抜ける装甲の厚さ (mm) と、炸薬の量。弾の設定から読み、弾の種類ごとに覚える
class SKM_ShellPower
{
	// 装甲は、徹甲弾と成形炸薬弾で、効き方の倍率が違う
	float m_fKinetic;
	float m_fChemical;
	// TNT に換算した炸薬の量 (g)。炸薬の種類で威力が違うので、重さでは比べない
	float m_fTnt;
	// 爆発で飛び散る破片の数
	int m_iFragments;

	// 弾頭の prefab から、装甲を抜く噴流の prefab までの、参照の深さ (1.9.0.42、2026-12-30)
	protected static const int MAX_DEPTH = 3;
	// 計算の誤差と、抜けた後に部品を壊す余力の分。ちょうど抜ける厚さでは、抜けないことがあった (1.9.0.42、2026-12-30)
	protected static const float MARGIN = 1.3;

	// 成形炸薬弾は、同じ炸薬の榴弾より、破片の届く範囲が狭い
	protected static const float BLAST_SCALE = 0.55;
	protected static const float BLAST_SCALE_SHAPED = 0.32;
	protected static const float BLAST_FRAGMENTS = 2500;

	protected static ref map<ResourceName, ref SKM_ShellPower> s_mKnown = new map<ResourceName, ref SKM_ShellPower>();

	//------------------------------------------------------------------------------------------------
	//! 弾帯に混ざった弾を合わせたもの。徹甲弾と成形炸薬弾は、装甲への効き方が違って比べられないので、それぞれの最大を持つ。
	//! 炸薬は、1発あたりの平均。炸薬のない弾が混ざった弾帯を、榴弾だけの弾帯と同じには見ない
	//! \param ammo 弾倉の弾を、並んだ順に。同じ弾が何度あってもよい。読めなかった所は、空でよい
	static SKM_ShellPower OfAll(notnull array<ResourceName> ammo)
	{
		SKM_ShellPower power = new SKM_ShellPower();
		int count;
		foreach (ResourceName round : ammo)
		{
			if (round.IsEmpty())
				continue;

			SKM_ShellPower one = Of(round);
			power.m_fKinetic = Math.Max(power.m_fKinetic, one.m_fKinetic);
			power.m_fChemical = Math.Max(power.m_fChemical, one.m_fChemical);
			power.m_fTnt += one.m_fTnt;
			power.m_iFragments = Math.Max(power.m_iFragments, one.m_iFragments);
			count++;
		}

		power.m_fTnt = power.m_fTnt / Math.Max(count, 1);
		return power;
	}

	//------------------------------------------------------------------------------------------------
	// 砲塔に付いたミサイルでは、弾倉として返るものがミサイル自体で、中の弾の名前は空になる (1.9.0.42、2026-12-31)
	static SKM_ShellPower OfMagazine(notnull BaseMagazineComponent magazine)
	{
		array<ResourceName> rounds = {};
		for (int i = 0, max = magazine.GetMaxAmmoCount(); i < max; i++)
		{
			ResourceName round = magazine.GetAmmoType(i);
			if (!round.IsEmpty())
				rounds.Insert(round);
		}

		if (rounds.IsEmpty())
			return Of(SCR_ResourceNameUtils.GetPrefabName(magazine.GetOwner()));

		return OfAll(rounds);
	}

	//------------------------------------------------------------------------------------------------
	static SKM_ShellPower Of(ResourceName ammo)
	{
		SKM_ShellPower power = s_mKnown.Get(ammo);
		if (power)
			return power;

		power = new SKM_ShellPower();
		power.Read(ammo, 0);
		s_mKnown.Set(ammo, power);
		return power;
	}

	//------------------------------------------------------------------------------------------------
	bool IsKnown()
	{
		return m_fKinetic > 0 || m_fChemical > 0;
	}

	//------------------------------------------------------------------------------------------------
	float GetReach()
	{
		return Math.Max(m_fKinetic, m_fChemical);
	}

	//------------------------------------------------------------------------------------------------
	//! 開けた所で、立った兵士が全員倒れる、爆発の範囲 (m)
	// ゲームが使う計算は、外から読めない。検証用の弾16種と実物2種を爆発させ、15種で合った式 (1.9.0.42、2027-01-01)
	float GetBlastRange()
	{
		float scale = BLAST_SCALE;
		if (m_fChemical > 0)
			scale = BLAST_SCALE_SHAPED;

		return scale * Math.Sqrt(m_fTnt) * Math.Pow(m_iFragments / BLAST_FRAGMENTS, 0.25);
	}

	//------------------------------------------------------------------------------------------------
	bool IsSame(notnull SKM_ShellPower other)
	{
		return m_fKinetic == other.m_fKinetic && m_fChemical == other.m_fChemical;
	}

	//------------------------------------------------------------------------------------------------
	bool Pierces(float kineticArmor, float chemicalArmor)
	{
		return m_fKinetic >= kineticArmor * MARGIN && m_fKinetic > 0 || m_fChemical >= chemicalArmor * MARGIN && m_fChemical > 0;
	}

	//------------------------------------------------------------------------------------------------
	protected void Read(ResourceName prefab, int depth)
	{
		if (prefab.IsEmpty() || depth > MAX_DEPTH)
			return;

		Resource resource = Resource.Load(prefab);
		if (!resource || !resource.IsValid())
			return;

		IEntitySource source = resource.GetResource().ToEntitySource();
		if (!source)
			return;

		for (int i = 0, count = source.GetComponentCount(); i < count; i++)
		{
			IEntityComponentSource component = source.GetComponent(i);
			bool enabled = true;
			component.Get("Enabled", enabled);
			if (!enabled)
				continue;

			float reach;
			if (component.Get("PenetrationDepth", reach))
				Note(component, reach);

			ReadEffects(component, "ProjectileEffects", depth);
			ReadEffects(component, "PROJECTILE_EFFECTS", depth);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Note(notnull BaseContainer mover, float reach)
	{
		// 列挙の名前がスクリプトに出ていない。0 が徹甲弾、1 が成形炸薬弾 (1.9.0.42、2026-12-30 に、本体の弾の設定で確かめた)
		int type;
		mover.Get("PenetratorType", type);
		if (type == 0)
			m_fKinetic = Math.Max(m_fKinetic, reach);
		else
			m_fChemical = Math.Max(m_fChemical, reach);
	}

	//------------------------------------------------------------------------------------------------
	protected void ReadEffects(notnull BaseContainer owner, string list, int depth)
	{
		BaseContainerList effects = owner.GetObjectArray(list);
		if (!effects)
			return;

		for (int i = 0, count = effects.Count(); i < count; i++)
		{
			BaseContainer effect = effects.Get(i);
			// 弾は、継いだ効果を、消さずに切ることがある
			bool enabled = true;
			effect.Get("Enabled", enabled);
			if (!enabled)
				continue;

			// 係数が書かれていない弾頭では、読むと 1 が返る (1.9.0.42、2026-12-31)。ゲームの計算に合わせて、そのまま使う
			float charge, factor;
			if (effect.Get("ChargeWeight", charge) && effect.Get("TntEquivalent", factor))
				m_fTnt += charge * factor;

			ReadFragments(effect);

			ResourceName next;
			if (effect.Get("Prefab", next) || effect.Get("EffectPrefab", next))
				Read(next, depth + 1);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void ReadFragments(notnull BaseContainer effect)
	{
		BaseContainerList parts = effect.GetObjectArray("ExplosionEffects");
		if (!parts)
			return;

		for (int i = 0, count = parts.Count(); i < count; i++)
		{
			int fragments;
			if (parts.Get(i).Get("DamageFragmentCount", fragments))
				m_iFragments += fragments;
		}
	}
}
