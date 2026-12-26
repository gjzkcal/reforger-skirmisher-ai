//! 敵が2つの方向にいるときに、見つけた場所が、どちらの敵からも見えないかを確かめる。
//! AI の目ではなく、線で確かめる。まばらな林では、2つ目の敵の側から見えない場所が、もともと多く、AI の目で見た割合では、
//! 2つ目の敵を忘れた検索と、差が付かなかった (2026-12-23)。線の調べ方が AI の目と合うかは、ほかの HIDE_ のケースで見ている
class SKMT_HideSidesCase : SKMT_HideSiteCase
{
	protected static const float ENEMY_M = 50;
	protected static const float EYE_M = 1.6;
	protected static const float HALF_WIDTH_M = 0.2;
	// 検索は、敵のすぐ前の物を、遮る物に数えない (SKM_HidingSpotSearch の NEAR_THREAT_M)
	protected static const float NEAR_ENEMY_M = 5;
	protected static const int CHECKED_MIN = 40;

	protected ref array<vector> m_aSites = {};
	protected int m_iSite;
	protected int m_iChecked;
	protected int m_iSeenByFirst;
	protected int m_iSeenBySecond;
	protected int m_iSeenFromSides;
	protected int m_iUpright;

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		// 1か所では、2つの方向から隠れられる場所が、数か所しか見つからない
		array<string> kinds = {"GROVE", "BUSH", "FOREST"};
		foreach (string kind : kinds)
		{
			vector site;
			if (!FindSite(kind, site))
			{
				Fail("no site");
				return;
			}

			m_aSites.Insert(site);
		}

		m_Group = SpawnHoldingFire(GROUP_US, m_aSites[0]);
		if (!GetUtility(m_Group))
		{
			Fail("no group");
			return;
		}

		m_Queue.CallLater(Load, 12000);
	}

	//------------------------------------------------------------------------------------------------
	protected void Load()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		if (agents.IsEmpty() || !agents[0].GetControlledEntity())
		{
			Fail("no soldiers");
			return;
		}

		LoadNavmesh(m_aSites[m_iSite], agents[0].GetControlledEntity());
		m_Queue.CallLater(Check, LOAD_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void Check()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		if (agents.IsEmpty() || !agents[0].GetControlledEntity())
		{
			Fail("no soldiers");
			return;
		}

		vector site = m_aSites[m_iSite];
		IEntity body = agents[0].GetControlledEntity();
		AIPathfindingComponent pathfinding = AIPathfindingComponent.Cast(body.FindComponent(AIPathfindingComponent));
		// 調べる線の数は、敵の数に比例する。SKM_Threat が持つ、最大の3か所で測る
		LogSearchTime(SKM_EHidePurpose.HIDE, SKMT_Threat.AtAll({EnemyAt(site, 7), EnemyAt(site, 97), EnemyAt(site, 187)}), site, body);
		for (int angle = 7; angle < 360; angle += 45)
		{
			CheckSpots(site, angle, pathfinding);
		}

		m_iSite++;
		if (m_iSite < m_aSites.Count())
		{
			// 兵士が近くに行ったことのない場所では、検索が何も返さなかった (1.9.0.37、2026-12-23)
			vector transform[4];
			body.GetTransform(transform);
			transform[3] = m_aSites[m_iSite];
			BaseGameEntity.Cast(body).Teleport(transform);
			m_Queue.CallLater(Load, 2000);
			return;
		}

		SKMT_Log.Line(string.Format("HIDESIDES,checked=%1,seenByFirst=%2,seenBySecond=%3,seenFromSides=%4,upright=%5", m_iChecked, m_iSeenByFirst, m_iSeenBySecond, m_iSeenFromSides, m_iUpright));
		if (m_iChecked < CHECKED_MIN)
			Fail("too few places checked");
		else if (m_iSeenByFirst > 0 || m_iSeenBySecond > 0 || m_iSeenFromSides > 0)
			Fail("hiding spots are visible");
		else if (m_iUpright == 0)
			Fail("every soldier has to lie down");
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckSpots(vector site, float angle, notnull AIPathfindingComponent pathfinding)
	{
		vector first = EnemyAt(site, angle);
		vector second = EnemyAt(site, angle + 90);
		array<ref SKM_HidingSpot> spots = {};
		SKM_HidingSpotSearch search = new SKM_HidingSpotSearch(SKM_EHidePurpose.HIDE, SKMT_Threat.AtAll({first, second}), site, pathfinding);
		search.SKMT_Run(12, spots);
		foreach (SKM_HidingSpot spot : spots)
		{
			m_iChecked++;
			if (IsSeenFrom(first, spot))
				m_iSeenByFirst++;

			if (IsSeenFrom(second, spot))
				m_iSeenBySecond++;

			// 敵が数歩動いても見えない場所を選んでいるか。ずらす幅は、検索と同じ、距離の 10%
			if (IsSeenFrom(Beside(first, spot.m_vPos, 0.1), spot) || IsSeenFrom(Beside(first, spot.m_vPos, -0.1), spot))
				m_iSeenFromSides++;

			if (spot.m_eHideStance != ECharacterStance.PRONE)
				m_iUpright++;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected vector EnemyAt(vector site, float angle)
	{
		vector pos = site + Vector(Math.Sin(angle * Math.DEG2RAD), 0, Math.Cos(angle * Math.DEG2RAD)) * ENEMY_M;
		pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
		return pos;
	}

	//------------------------------------------------------------------------------------------------
	protected vector Beside(vector enemy, vector target, float ratio)
	{
		vector sight = target - enemy;
		vector pos = enemy + Vector(-sight[2], 0, sight[0]) * ratio;
		pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
		return pos;
	}

	//------------------------------------------------------------------------------------------------
	//! 体の中心と両側のどれかが、敵の目から見えるか。両側は、その敵の視線に対して真横に取る
	protected bool IsSeenFrom(vector enemy, notnull SKM_HidingSpot spot)
	{
		float heightM = 1.7;
		if (spot.m_eHideStance == ECharacterStance.CROUCH)
			heightM = 1.1;
		else if (spot.m_eHideStance == ECharacterStance.PRONE)
			heightM = 0.4;

		vector sight = spot.m_vPos - enemy;
		sight[1] = 0;
		sight.Normalize();
		vector side = Vector(-sight[2], 0, sight[0]) * HALF_WIDTH_M;
		vector eye = enemy + Vector(0, EYE_M, 0);
		// 頭だけでなく、足もとから、姿勢の高さまでを調べる
		array<float> heights = {0.2, 0.4, 0.7, 1.1, 1.4, 1.7};
		foreach (float partM : heights)
		{
			vector body = spot.m_vPos + Vector(0, partM, 0);
			if (partM <= heightM + 0.01 && (IsLineClear(eye, body) || IsLineClear(eye, body + side) || IsLineClear(eye, body - side)))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsLineClear(vector eye, vector target)
	{
		TraceParam trace = new TraceParam();
		trace.Start = eye + vector.Direction(eye, target).Normalized() * NEAR_ENEMY_M;
		trace.End = target;
		trace.LayerMask = EPhysicsLayerDefs.ViewGeometry | EPhysicsLayerDefs.Foliage | EPhysicsLayerDefs.Projectile;
		trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		return ChimeraCharacter.TraceMoveWithoutCharacters(GetGame().GetWorld(), trace) >= 1;
	}
}
