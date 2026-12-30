//! 弾が抜ける装甲の厚さ (mm)。弾の設定から読み、弾の種類ごとに覚える
class SKM_ShellPower
{
	// 装甲は、徹甲弾と成形炸薬弾で、効き方の倍率が違う
	float m_fKinetic;
	float m_fChemical;

	// 弾頭の prefab から、装甲を抜く噴流の prefab までの、参照の深さ (1.9.0.42、2026-12-30)
	protected static const int MAX_DEPTH = 3;
	// 計算の誤差と、抜けた後に部品を壊す余力の分。ちょうど抜ける厚さでは、抜けないことがあった (1.9.0.42、2026-12-30)
	protected static const float MARGIN = 1.3;

	protected static ref map<ResourceName, ref SKM_ShellPower> s_mKnown = new map<ResourceName, ref SKM_ShellPower>();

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
	float GetBest()
	{
		return Math.Max(m_fKinetic, m_fChemical);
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
			ResourceName next;
			if (effect.Get("Prefab", next) || effect.Get("EffectPrefab", next))
				Read(next, depth + 1);
		}
	}
}
