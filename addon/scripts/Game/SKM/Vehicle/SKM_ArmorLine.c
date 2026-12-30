//! 壊すと被害の大きい部品
enum SKM_EVehiclePart
{
	NONE,
	ENGINE,
	FUEL,
	AMMO
}

//! 車両を貫く線の上で、部品に届く所
class SKM_ArmorHit : Managed
{
	SKM_EVehiclePart m_ePart;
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

	//------------------------------------------------------------------------------------------------
	void Trace(vector from, vector to, notnull IEntity vehicle)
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
		int seen;
		float kinetic, chemical;
		for (int i = 0; i < MAX_PLATES; i++)
		{
			float part = GetGame().GetWorld().TraceMove(trace, null);
			if (part >= 1 || !trace.TraceEnt)
				return;

			vector at = trace.Start + (to - trace.Start) * part;
			if (trace.TraceEnt.GetRootParent() == vehicle)
			{
				SKM_EVehiclePart kind = GetPart(trace.TraceEnt, trace.ColliderIndex, vehicle);
				if (kind != SKM_EVehiclePart.NONE && !(seen & (1 << kind)))
				{
					seen |= 1 << kind;
					AddHit(kind, vehicle.CoordToLocal(at), kinetic, chemical);
				}

				// 乗っている兵士と装備は、装甲ではない。表は、乗員の違う車両でも使い回す
				if (!IsOnSoldier(trace.TraceEnt))
					AddPlate(trace, dir, kinetic, chemical);
			}

			trace.Start = at + dir * STEP_IN_M;
			if (vector.Dot(to - trace.Start, dir) <= 0)
				return;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsOnSoldier(notnull IEntity entity)
	{
		for (IEntity part = entity; part; part = part.GetParent())
		{
			if (ChimeraCharacter.Cast(part))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void AddHit(SKM_EVehiclePart kind, vector local, float kinetic, float chemical)
	{
		SKM_ArmorHit hit = new SKM_ArmorHit();
		hit.m_ePart = kind;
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
	static SKM_EVehiclePart GetPart(notnull IEntity entity, int collider, notnull IEntity vehicle)
	{
		HitZoneContainerComponent zones = HitZoneContainerComponent.Cast(entity.FindComponent(HitZoneContainerComponent));
		if (!zones)
			return SKM_EVehiclePart.NONE;

		HitZone zone = zones.GetHitZoneByColliderID(collider);
		if (!zone)
			return SKM_EVehiclePart.NONE;

		if (SCR_EngineHitZone.Cast(zone))
			return SKM_EVehiclePart.ENGINE;

		if (SCR_FuelHitZone.Cast(zone))
			return SKM_EVehiclePart.FUEL;

		// 弾薬の部品には、専用のクラスがない。砲塔の弾薬は、爆風を外へ逃がす作りの戦車があり、当てても壊れないので、車体のものだけにする
		string name = zone.GetName();
		name.ToLower();
		if (entity == vehicle && name.Contains("ammo"))
			return SKM_EVehiclePart.AMMO;

		return SKM_EVehiclePart.NONE;
	}
}
