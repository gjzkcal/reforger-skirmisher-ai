//! 身を隠す場所のケースの基になるクラス。森、町、茂みだけの場所などを、ワールドの中から探す
class SKMT_HideSiteCase : SKMT_Case
{
	protected static const int SITE_GRID = 24;
	protected static const float SITE_RADIUS_M = 30;
	protected static const int TIMES = 20;
	protected static const int LOAD_MS = 3000;

	protected int m_iTrees;
	protected int m_iBushes;
	protected int m_iBuildings;

	//------------------------------------------------------------------------------------------------
	protected vector OnGround(vector pos)
	{
		pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
		return pos;
	}

	//------------------------------------------------------------------------------------------------
	//! 種類 ("FOREST"、"GROVE"、"TOWN"、"BUSH") に、いちばん合う場所を探す
	// 座標を決め打ちすると、ワールドの更新で使えなくなるので、毎回、数えて選ぶ
	protected bool FindSite(string kind, out vector site)
	{
		vector mins, maxs;
		GetGame().GetWorldEntity().GetWorldBounds(mins, maxs);
		int best;
		for (int x = 1; x < SITE_GRID; x++)
		{
			for (int z = 1; z < SITE_GRID; z++)
			{
				vector pos = Vector(maxs[0] * x / SITE_GRID, 0, maxs[2] * z / SITE_GRID);
				pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
				if (pos[1] < 3)
					continue;

				int score = Score(kind, pos);
				if (score > best)
				{
					best = score;
					site = pos;
				}
			}
		}

		if (best > 0)
			Score(kind, site);

		SKMT_Log.Line(string.Format("HIDESITE,%1,kind=%2,pos=%3,trees=%4,bushes=%5,buildings=%6", m_sName, kind, site, m_iTrees, m_iBushes, m_iBuildings));
		return best > 0;
	}

	//------------------------------------------------------------------------------------------------
	protected int Score(string kind, vector pos)
	{
		m_iTrees = 0;
		m_iBushes = 0;
		m_iBuildings = 0;
		GetGame().GetWorld().QueryEntitiesBySphere(pos, SITE_RADIUS_M, CountEntity);
		if (kind == "TOWN")
			return m_iBuildings;

		if (m_iBuildings > 0)
			return 0;

		if (kind == "FOREST")
			return m_iTrees;

		// 木がまばらな林。密な森では、どこにいても見えないので、隠れる場所の良し悪しを見分けられない
		if (kind == "GROVE")
		{
			if (m_iTrees > 25)
				return 0;

			return Math.Max(m_iTrees * 2 - m_iBushes, 0);
		}

		// 茂みがいくつかあり、木がほとんどない場所
		if (m_iTrees > 3)
			return 0;

		return m_iBushes;
	}

	//------------------------------------------------------------------------------------------------
	protected bool CountEntity(IEntity entity)
	{
		vector mins, maxs;
		entity.GetBounds(mins, maxs);
		float heightM = maxs[1] - mins[1];
		if (BaseBuilding.Cast(entity) && heightM > 2)
			m_iBuildings++;
		else if (BaseTree.Cast(entity) && heightM > 6)
			m_iTrees++;
		else if (BaseTree.Cast(entity) && heightM > 1.5)
			m_iBushes++;

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 撃たない分隊を出す。出した直後の撃ち合いで、見る側の兵士が倒れるのを防ぐ
	protected SCR_AIGroup SpawnHoldingFire(ResourceName res, vector pos)
	{
		SCR_AIGroup group = SCR_AIGroup.Cast(SpawnAt(res, pos));
		if (GetUtility(group))
			GetUtility(group).SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);

		return group;
	}

	//------------------------------------------------------------------------------------------------
	protected void SetWary(SCR_AIGroup group)
	{
		GetUtility(group).SKM_GetState().Stimulate(SKM_EAlertStage.WARY, SKM_EAlertReason.GUNSHOT_FAR, GetGame().GetWorld().GetWorldTime());
	}

	//------------------------------------------------------------------------------------------------
	//! 検索の範囲の、歩ける場所のデータを読み込ませる。終わるまで、LOAD_MS ほどかかる。
	//! 兵士が立っているだけでは、周りの 30 m 四方ほどしか読み込まれない (1.9.0.37、2026-12-23)
	protected void LoadNavmesh(vector center, notnull IEntity body)
	{
		array<ref SKM_HidingSpot> spots = {};
		SKM_HidingSpotSearch search = new SKM_HidingSpotSearch(SKM_EHidePurpose.HIDE, SKMT_Threat.At(center + "0 0 60"), center, AIPathfindingComponent.Cast(body.FindComponent(AIPathfindingComponent)));
		search.SKMT_Run(1, spots);
	}

	//------------------------------------------------------------------------------------------------
	//! 検索にかかる時間を測る。1回ずつでは、時計の細かさ (1 ms) より短いことがある
	protected void LogSearchTime(SKM_EHidePurpose purpose, notnull SKM_Threat threat, vector center, notnull IEntity body)
	{
		AIPathfindingComponent pathfinding = AIPathfindingComponent.Cast(body.FindComponent(AIPathfindingComponent));
		int found;
		array<ref SKM_HidingSpot> spots = {};
		SKMT_HidingSpotSearch search;
		int startMs = System.GetTickCount();
		for (int i = 0; i < TIMES; i++)
		{
			spots.Clear();
			search = new SKMT_HidingSpotSearch(purpose, threat, center, pathfinding);
			search.SKMT_Run(12, spots);
			found = spots.Count();
		}

		int elapsedMs = System.GetTickCount() - startMs;
		int lines = search.GetLines();
		// 兵士1人の場所を調べ直す時間
		int recheckMs = -1;
		if (!spots.IsEmpty())
		{
			startMs = System.GetTickCount();
			for (int j = 0; j < TIMES * 10; j++)
			{
				search.StillFits(spots[0]);
			}

			recheckMs = System.GetTickCount() - startMs;
		}

		SKMT_Log.Line(string.Format("HIDETIME,%1,purpose=%2,found=%3,x%4=%5ms,recheck_x%6=%7ms,lines=%8,incomplete=%9", m_sName, typename.EnumToString(SKM_EHidePurpose, purpose), found, TIMES, elapsedMs, TIMES * 10, recheckMs, lines, search.IsIncomplete()));
	}
}
