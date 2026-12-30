//! 当てると被害の大きい部品と、砲手
enum SKM_EVehiclePart
{
	NONE,
	ENGINE,
	FUEL,
	AMMO,
	GUNNER
}

//! 車両を貫く線の上で、部品か砲手に届く所
class SKM_ArmorHit : Managed
{
	SKM_EVehiclePart m_ePart;
	// 同じ種類の部品を、2つ以上持つ車両がある
	string m_sZone;
	// 同じ線の手前にある、同じ種類の部品。壊れるまでは、そちらに当たる
	ref array<string> m_aBefore = {};
	// 車両から見た位置
	vector m_vLocal;
	// そこに届くまでの、装甲の厚さの合計
	float m_fKinetic;
	float m_fChemical;
}

//! 車両に線を通して、部品に届くまでの装甲を足し合わせる
class SKM_ArmorLine
{
	// 当たった面のすぐ先から、続きの線を引く
	protected static const float STEP_IN_M = 0.03;
	protected static const int MAX_PLATES = 40;
	// 浅い角度で当たる面を、際限なく厚くみない
	protected static const float MIN_SLOPE = 0.2;

	ref array<ref SKM_ArmorHit> m_aHits = {};
	// 厚さを読めた面があったか。読めない車両では、どこでも抜けるようにみえる
	bool m_bReadable;
	// 線の終わりまでの、装甲の厚さの合計
	float m_fKinetic;
	float m_fChemical;
	// 今の線が、これまでに当たった物
	protected ref array<IEntity> m_aMetEntities = {};
	protected ref array<int> m_aMetColliders = {};

	//------------------------------------------------------------------------------------------------
	//! \param aliveOnly 壊れた部品は、ないものとする
	void Trace(vector from, vector to, notnull IEntity vehicle, bool aliveOnly = false)
	{
		m_aHits.Clear();
		m_bReadable = false;
		TraceParam trace = new TraceParam();
		trace.Start = from;
		trace.End = to;
		trace.Flags = TraceFlags.ENTS;
		trace.LayerMask = EPhysicsLayerDefs.Projectile;
		trace.TargetLayers = EPhysicsLayerDefs.FireGeometry;
		vector dir = vector.Direction(from, to).Normalized();
		int plates;
		m_fKinetic = 0;
		m_fChemical = 0;
		m_aMetEntities.Clear();
		m_aMetColliders.Clear();
		while (plates < GetMaxPlates())
		{
			float part = GetGame().GetWorld().TraceMove(trace, null);
			if (part >= 1 || !trace.TraceEnt)
				return;

			// 中身の詰まった塊の中から引いた線は、進まずに、同じ塊に当たる (1.9.0.42、2026-12-30)。大きく進むと、塊のすぐ後ろの板を飛ばす。
			// 塊の中に別の塊があると、それを抜けた後に、また外の塊に当たる
			if (part <= 0 && HasMet(trace.TraceEnt, trace.ColliderIndex))
			{
				trace.Start = trace.Start + dir * STEP_IN_M;
				if (vector.Dot(to - trace.Start, dir) <= 0)
					return;

				continue;
			}

			plates++;
			m_aMetEntities.Insert(trace.TraceEnt);
			m_aMetColliders.Insert(trace.ColliderIndex);
			vector at = trace.Start + (to - trace.Start) * part;
			if (IsPartOf(trace.TraceEnt, vehicle))
			{
				HitZone zone = GetZone(trace.TraceEnt, trace.ColliderIndex);
				SKM_EVehiclePart kind = GetPart(zone, trace.TraceEnt == vehicle);
				if (kind != SKM_EVehiclePart.NONE && !(aliveOnly && IsBroken(zone)))
					AddHit(kind, zone.GetName(), vehicle.CoordToLocal(at), m_fKinetic, m_fChemical);

				// 乗っている兵士と装備は、装甲ではない。表は、乗員の違う車両でも使い回す
				if (!IsOnSoldier(trace.TraceEnt))
					AddPlate(trace, dir, m_fKinetic, m_fChemical);
			}

			trace.Start = at + dir * STEP_IN_M;
			if (vector.Dot(to - trace.Start, dir) <= 0)
				return;
		}

		// 終わりまで調べきれなかった。抜けるとはみない
		m_fKinetic = float.MAX;
		m_fChemical = float.MAX;
	}

	//------------------------------------------------------------------------------------------------
	protected int GetMaxPlates()
	{
		return MAX_PLATES;
	}

	//------------------------------------------------------------------------------------------------
	protected bool HasMet(IEntity entity, int collider)
	{
		foreach (int i, IEntity met : m_aMetEntities)
		{
			if (met == entity && m_aMetColliders[i] == collider)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 車両そのものか、付いた物か。車両も、ほかの物に付いていることがあるので、いちばん上の親とは比べない
	static bool IsPartOf(notnull IEntity entity, notnull IEntity vehicle)
	{
		for (IEntity part = entity; part; part = part.GetParent())
		{
			if (part == vehicle)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsOnSoldier(notnull IEntity entity)
	{
		for (IEntity part = entity; part; part = part.GetParent())
		{
			if (ChimeraCharacter.Cast(part))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void AddHit(SKM_EVehiclePart kind, string zone, vector local, float kinetic, float chemical)
	{
		SKM_ArmorHit hit = new SKM_ArmorHit();
		foreach (SKM_ArmorHit before : m_aHits)
		{
			if (before.m_ePart != kind)
				continue;

			// 1つの部品に、当たり判定がいくつもある
			if (before.m_sZone == zone)
				return;

			hit.m_aBefore.Insert(before.m_sZone);
		}

		hit.m_ePart = kind;
		hit.m_sZone = zone;
		hit.m_vLocal = local;
		hit.m_fKinetic = kinetic;
		hit.m_fChemical = chemical;
		m_aHits.Insert(hit);
	}

	//------------------------------------------------------------------------------------------------
	protected void AddPlate(notnull TraceParam trace, vector dir, inout float kinetic, inout float chemical)
	{
		GameMaterial material = trace.SurfaceProps;
		if (!material)
			return;

		BallisticInfo info = material.GetBallisticInfo();
		if (!info || info.GetThickness() <= 0)
			return;

		m_bReadable = true;
		float thickness = info.GetThickness() / Math.Max(Math.AbsFloat(vector.Dot(trace.TraceNorm, dir)), MIN_SLOPE);
		float againstKinetic = 1;
		float againstChemical = 1;
		info.Get("KineticPenetrationResistance", againstKinetic);
		info.Get("ChemicalPenetrationResistance", againstChemical);
		kinetic += thickness * againstKinetic;
		chemical += thickness * againstChemical;
	}

	//------------------------------------------------------------------------------------------------
	protected static HitZone GetZone(notnull IEntity entity, int collider)
	{
		HitZoneContainerComponent zones = HitZoneContainerComponent.Cast(entity.FindComponent(HitZoneContainerComponent));
		if (!zones)
			return null;

		return zones.GetHitZoneByColliderID(collider);
	}

	//------------------------------------------------------------------------------------------------
	//! 壊れた部品。機関部では、壊れた後に撃っても、車両は傷つかなかった (1.9.0.42、2026-12-30)
	static bool IsBroken(notnull HitZone zone)
	{
		return zone.GetDamageState() == EDamageState.DESTROYED;
	}

	//------------------------------------------------------------------------------------------------
	//! \param onHull 砲塔などの付いた物ではなく、車体にあるか
	static SKM_EVehiclePart GetPart(HitZone zone, bool onHull)
	{
		if (!zone)
			return SKM_EVehiclePart.NONE;

		if (SCR_EngineHitZone.Cast(zone))
			return SKM_EVehiclePart.ENGINE;

		if (SCR_FuelHitZone.Cast(zone))
			return SKM_EVehiclePart.FUEL;

		// 弾薬の部品には、専用のクラスがない。砲塔の弾薬は、爆風を外へ逃がす作りの戦車があり、当てても壊れないので、車体のものだけにする (1.9.0.42、2026-12-30)
		string name = zone.GetName();
		name.ToLower();
		if (onHull && name.Contains("ammo"))
			return SKM_EVehiclePart.AMMO;

		return SKM_EVehiclePart.NONE;
	}
}
