//! 検索と、隠れる相手の、部品ごとの決まりを確かめる。ほかの HIDE_ のケースでは、場所や敵の並びによって、たまたま通ることがあるもの
class SKMT_HidePartsCase : SKMT_HideSiteCase
{
	protected static const ResourceName VEHICLE = "{259EE7B78C51B624}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469.et";
	protected static const float VEHICLE_SPOT_M = 8;
	protected static const float EYE_M = 1.6;
	protected static const float LEVEL_M = 0.05;
	// 近い順に、この数の候補が見えても、その奥の場所を見つける
	protected static const int REJECTED = 60;

	protected vector m_vForest;
	protected vector m_vTown;
	protected vector m_vOpen;
	protected ref array<IEntity> m_aBuildings = {};
	protected ref array<vector> m_aOpenSpots = {};
	// SCR_AIGroupTargetCluster は、敵の情報を、弱い参照で持つ
	protected ref array<ref SCR_AITargetInfo> m_aInfos = {};

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		if (!FindSite("FOREST", m_vForest) || !FindSite("TOWN", m_vTown))
		{
			Fail("no site");
			return;
		}

		m_Group = SpawnHoldingFire(GROUP_US, m_vForest);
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
		KeepAwake(m_Group);
		if (!GetBody())
		{
			Fail("no soldiers");
			return;
		}

		LoadNavmesh(m_vForest, GetBody());
		LoadNavmesh(m_vTown, GetBody());
		m_Queue.CallLater(CheckForest, LOAD_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected IEntity GetBody()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		if (agents.IsEmpty())
			return null;

		return agents[0].GetControlledEntity();
	}

	//------------------------------------------------------------------------------------------------
	protected SKMT_HidingSpotSearch NewSearch(SKM_EHidePurpose purpose, SKM_Threat threat, vector center)
	{
		return new SKMT_HidingSpotSearch(purpose, threat, center, AIPathfindingComponent.Cast(GetBody().FindComponent(AIPathfindingComponent)));
	}

	//------------------------------------------------------------------------------------------------
	protected vector OnGround(vector pos)
	{
		pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
		return pos;
	}

	//------------------------------------------------------------------------------------------------
	protected vector Around(vector center, float angle, float distanceM)
	{
		return OnGround(center + Vector(Math.Sin(angle * Math.DEG2RAD), 0, Math.Cos(angle * Math.DEG2RAD)) * distanceM);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckForest()
	{
		if (!CheckKnown() || !CheckDirection() || !CheckSideEyes() || !CheckWater() || !CheckCorners() || !CheckBehindRejected() || !CheckStandingFire())
			return;

		vector transform[4];
		IEntity body = GetBody();
		body.GetTransform(transform);
		transform[3] = m_vTown;
		BaseGameEntity.Cast(body).Teleport(transform);
		if (!FindOpenField())
		{
			Fail("no open field");
			return;
		}

		CountOpenSpots();
		if (!SpawnAt(VEHICLE, m_vOpen))
		{
			Fail("no vehicle");
			return;
		}

		LoadNavmesh(m_vTown, body);
		m_Queue.CallLater(CheckTown, LOAD_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckTown()
	{
		if (CheckVehicle() && CheckCovers() && CheckWayToFire())
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected void AddInfo(notnull SCR_AIGroupTargetCluster cluster, vector pos, EAITargetInfoCategory category, float ageS = 0)
	{
		SCR_AITargetInfo info = new SCR_AITargetInfo();
		info.Init(null, null, pos, GetGame().GetPerceptionManager().GetTime() - ageS, category);
		m_aInfos.Insert(info);
		cluster.AddTarget(info, 0, 0);
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_Threat FromCluster(notnull SCR_AIGroupTargetCluster cluster)
	{
		array<ref SCR_AIGroupTargetCluster> clusters = GetUtility(m_Group).m_Perception.m_aTargetClusters;
		clusters.Insert(cluster);
		SKM_Threat threat = SKM_Threat.FromKnownEnemies(GetUtility(m_Group));
		clusters.RemoveItem(cluster);
		return threat;
	}

	//------------------------------------------------------------------------------------------------
	//! 隠れる相手の位置を、数と、先頭と、含まれるはずの1つで確かめる
	protected bool IsThreatAt(SKM_Threat threat, int count, vector main, vector included)
	{
		if (!threat || threat.GetPos() != main)
			return false;

		array<vector> eyes = {};
		threat.GetEyes(m_vForest, false, eyes);
		bool found;
		foreach (vector eye : eyes)
		{
			if (vector.DistanceXZ(eye, included) < 0.1)
				found = true;
		}

		return found && eyes.Count() == count;
	}

	//------------------------------------------------------------------------------------------------
	//! 知っている敵のうち、どれから隠れるか
	protected bool CheckKnown()
	{
		if (!GetUtility(m_Group).m_Perception || !GetUtility(m_Group).m_Perception.m_aTargetClusters.IsEmpty())
		{
			Fail("squad already knows an enemy");
			return false;
		}

		vector squad = m_vForest;
		vector near = squad + "30 0 0";
		vector far = squad + "0 0 200";
		SCR_AIGroupTargetCluster dead = new SCR_AIGroupTargetCluster();
		AddInfo(dead, near, EAITargetInfoCategory.DESTROYED);
		AddInfo(dead, near, EAITargetInfoCategory.DISARMED);
		if (FromCluster(dead))
		{
			Fail("hides from a dead enemy");
			return false;
		}

		SCR_AIGroupTargetCluster seen = new SCR_AIGroupTargetCluster();
		AddInfo(seen, squad + "0 0 300", EAITargetInfoCategory.IDENTIFIED);
		AddInfo(seen, squad + "0 0 250", EAITargetInfoCategory.IDENTIFIED);
		AddInfo(seen, far, EAITargetInfoCategory.IDENTIFIED);
		AddInfo(seen, squad + "0 0 350", EAITargetInfoCategory.IDENTIFIED);
		if (!IsThreatAt(FromCluster(seen), 3, far, squad + "0 0 300"))
		{
			Fail("did not take the three nearest enemies");
			return false;
		}

		AddInfo(seen, near, EAITargetInfoCategory.LOST, 100);
		if (!IsThreatAt(FromCluster(seen), 3, far, squad + "0 0 300"))
		{
			Fail("an enemy lost long ago came first");
			return false;
		}

		AddInfo(seen, near, EAITargetInfoCategory.LOST, 11);
		if (!IsThreatAt(FromCluster(seen), 3, far, near))
		{
			Fail("a near enemy was forgotten just after it was lost");
			return false;
		}

		SCR_AIGroupTargetCluster crowd = new SCR_AIGroupTargetCluster();
		AddInfo(crowd, near, EAITargetInfoCategory.IDENTIFIED);
		AddInfo(crowd, near + "4 0 0", EAITargetInfoCategory.IDENTIFIED);
		AddInfo(crowd, near + "0 0 4", EAITargetInfoCategory.IDENTIFIED);
		AddInfo(crowd, far, EAITargetInfoCategory.IDENTIFIED);
		if (IsThreatAt(FromCluster(crowd), 2, near, far))
			return true;

		Fail("enemies standing together were not merged");
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 方向だけの敵は、分隊が少し動いても、同じ敵とみなす。撃つための場所では、主な敵が替わったら、同じ条件とみなさない
	protected bool CheckDirection()
	{
		SKM_Threat threat = SKM_Threat.FromDirection(m_vForest, Vector(0, 0, 1));
		SKM_Threat again = SKM_Threat.FromDirection(OnGround(m_vForest + "2 0 0"), Vector(Math.Sin(6 * Math.DEG2RAD), 0, Math.Cos(6 * Math.DEG2RAD)));
		SKM_Threat other = SKM_Threat.FromDirection(m_vForest, Vector(Math.Sin(40 * Math.DEG2RAD), 0, Math.Cos(40 * Math.DEG2RAD)));
		if (!threat.IsSamePlace(again, 10) || !threat.IsSameMain(again, 10) || threat.IsSamePlace(other, 10) || threat.IsSameMain(other, 10))
		{
			Fail("directions are compared wrongly");
			return false;
		}

		vector east = m_vForest + "60 0 0";
		vector north = m_vForest + "0 0 60";
		if (IsSameBasis(SKM_EHidePurpose.HIDE, {east, north}, {north, east}) && !IsSameBasis(SKM_EHidePurpose.HIDE_AND_FIRE, {east, north}, {north, east}))
			return true;

		Fail("the main enemy is compared wrongly");
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsSameBasis(SKM_EHidePurpose purpose, notnull array<vector> positions, notnull array<vector> others)
	{
		SKM_HidingBasis basis = new SKM_HidingBasis(purpose, SKMT_Threat.AtAll(positions), m_vForest);
		return basis.IsSame(new SKM_HidingBasis(purpose, SKMT_Threat.AtAll(others), m_vForest), 10);
	}

	//------------------------------------------------------------------------------------------------
	//! 敵が左右に動いた位置の目が、斜面でも、地面からの高さを保つか
	protected bool CheckSideEyes()
	{
		vector mins, maxs;
		GetGame().GetWorldEntity().GetWorldBounds(mins, maxs);
		int slopes;
		for (int x = 1; x < SITE_GRID; x++)
		{
			for (int z = 1; z < SITE_GRID; z++)
			{
				vector enemy = OnGround(Vector(maxs[0] * x / SITE_GRID, 0, maxs[2] * z / SITE_GRID));
				if (enemy[1] < 15 || Math.AbsFloat(OnGround(enemy + "10 0 0")[1] - OnGround(enemy - "10 0 0")[1]) < 6)
					continue;

				slopes++;
				array<vector> eyes = {};
				SKMT_Threat.At(enemy).GetEyes(enemy + "0 0 100", true, eyes);
				if (eyes.Count() != 3)
				{
					Fail("eyes to the sides are missing");
					return false;
				}

				foreach (vector eye : eyes)
				{
					if (Math.AbsFloat(eye[1] - OnGround(eye)[1] - EYE_M) > LEVEL_M)
					{
						Fail(string.Format("eye is not at the standing height,enemy=%1,eye=%2", enemy, eye));
						return false;
					}
				}
			}
		}

		if (slopes > 0)
			return true;

		Fail("no slope");
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 水の中を、隠れる場所にしない
	protected bool CheckWater()
	{
		SKMT_HidingSpotSearch search = NewSearch(SKM_EHidePurpose.HIDE, SKMT_Threat.At(m_vForest), m_vForest);
		vector mins, maxs;
		GetGame().GetWorldEntity().GetWorldBounds(mins, maxs);
		int waters;
		for (int x = 1; x < SITE_GRID; x++)
		{
			for (int z = 1; z < SITE_GRID; z++)
			{
				vector pos = OnGround(Vector(maxs[0] * x / SITE_GRID, 0, maxs[2] * z / SITE_GRID));
				if (pos[1] > -2)
					continue;

				waters++;
				if (search.FindFloor(pos))
				{
					Fail(string.Format("hides under water,pos=%1", pos));
					return false;
				}
			}
		}

		if (waters > 0 && search.FindFloor(m_vForest))
			return true;

		Fail("no water or no floor");
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool AddBuilding(IEntity entity)
	{
		vector mins, maxs;
		entity.GetBounds(mins, maxs);
		float widthM = maxs[0] - mins[0];
		float depthM = maxs[2] - mins[2];
		// 細い建物では、角の内側に入ると、反対の端からはみ出す。大きい建物では、角が、検索の範囲から出る
		if (BaseBuilding.Cast(entity) && maxs[1] - mins[1] > 2 && Math.Min(widthM, depthM) > 4 && widthM + depthM < 50)
			m_aBuildings.Insert(entity);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 敵がどの向きにいても、建物の左右の両方に、撃つための候補ができるか
	protected bool CheckCorners()
	{
		GetGame().GetWorld().QueryEntitiesBySphere(m_vTown, SITE_RADIUS_M, AddBuilding);
		int missing;
		foreach (IEntity building : m_aBuildings)
		{
			vector mins, maxs;
			building.GetBounds(mins, maxs);
			vector center = building.CoordToParent((mins + maxs) * 0.5);
			for (int angle = 0; angle < 360; angle++)
			{
				if (!NewSearch(SKM_EHidePurpose.HIDE_AND_FIRE, SKMT_Threat.At(Around(center, angle, 60)), center).HasBothCorners(building))
						missing++;
			}
		}

		SKMT_Log.Line(string.Format("HIDECORNERS,buildings=%1,missing=%2", m_aBuildings.Count(), missing));
		if (!m_aBuildings.IsEmpty() && missing == 0)
			return true;

		Fail("a corner of a building has no firing position");
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 近くの多くの候補が見える場所でも、その奥を探すか。すべてが見える場合の、時間の上限も測る
	protected bool CheckBehindRejected()
	{
		SKM_Threat threat = SKMT_Threat.At(Around(m_vForest, 7, 60));
		SKMT_HidingSpotSearch search = NewSearch(SKM_EHidePurpose.HIDE, threat, m_vForest);
		search.m_iRejected = REJECTED;
		array<ref SKM_HidingSpot> spots = {};
		search.Run(12, spots);
		int found = spots.Count();
		spots.Clear();

		SKM_Threat threats = SKMT_Threat.AtAll({Around(m_vForest, 7, 60), Around(m_vForest, 97, 60), Around(m_vForest, 187, 60)});
		SKMT_HidingSpotSearch worst;
		int startMs = System.GetTickCount();
		for (int i = 0; i < TIMES; i++)
		{
			worst = NewSearch(SKM_EHidePurpose.HIDE, threats, m_vForest);
			worst.m_bRejectAll = true;
			worst.Run(12, spots);
		}

		int elapsedMs = System.GetTickCount() - startMs;
		startMs = System.GetTickCount();
		SKMT_HidingSpotSearch cheap;
		for (int j = 0; j < TIMES; j++)
		{
			cheap = NewSearch(SKM_EHidePurpose.HIDE, threats, m_vForest);
			cheap.m_iRejected = 10000;
			cheap.Run(12, spots);
		}

		int cheapMs = System.GetTickCount() - startMs;
		SKMT_Log.Line(string.Format("HIDEWORST,tried=%1,lines=%2,cut=%3,x%4=%5ms,cheapTried=%6,cheapLines=%7,cheapMs=%8,foundBehind=%9", worst.m_iTried, worst.GetLines(), worst.IsCut(), TIMES, elapsedMs, cheap.m_iTried, cheap.GetLines(), cheapMs, found));
		if (search.m_iTried > REJECTED && found > 0 && worst.IsCut())
			return true;

		Fail("the search does not reach past the candidates that are in sight");
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 立っていても隠れる場所を、その場で立って撃つ場所として、持ち続けない
	protected bool CheckStandingFire()
	{
		for (int angle = 0; angle < 360; angle += 15)
		{
			SKM_Threat threat = SKMT_Threat.At(Around(m_vForest, angle, 60));
			array<ref SKM_HidingSpot> spots = {};
			NewSearch(SKM_EHidePurpose.HIDE, threat, m_vForest).Run(12, spots);
			foreach (SKM_HidingSpot spot : spots)
			{
				if (spot.m_eHideStance != ECharacterStance.STAND)
					continue;

				spot.m_vFirePos = spot.m_vPos;
				// 頭の高さだけが隠れ、胸の高さで射線が通る隙間は、まれなので、射線は通ることにして見る
				SKMT_HidingSpotSearch search = NewSearch(SKM_EHidePurpose.HIDE_AND_FIRE, threat, m_vForest);
				search.m_bAlwaysFires = true;
				if (!search.StillFits(spot))
					return true;

				Fail("fires from where it hides standing");
				return false;
			}
		}

		Fail("no spot hides a standing soldier");
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 木も茂みも建物もない、平らな場所
	protected bool FindOpenField()
	{
		vector mins, maxs;
		GetGame().GetWorldEntity().GetWorldBounds(mins, maxs);
		for (int x = 1; x < SITE_GRID; x++)
		{
			for (int z = 1; z < SITE_GRID; z++)
			{
				m_vOpen = OnGround(Vector(maxs[0] * x / SITE_GRID, 0, maxs[2] * z / SITE_GRID));
				Score("TOWN", m_vOpen);
				if (m_vOpen[1] < 3 || m_iTrees + m_iBushes + m_iBuildings > 0)
					continue;

				CountOpenSpots();
				if (m_aOpenSpots.Count() == 8)
					return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void CountOpenSpots()
	{
		m_aOpenSpots.Clear();
		for (int angle = 0; angle < 360; angle += 45)
		{
			vector pos = Around(m_vOpen, angle, VEHICLE_SPOT_M);
			if (!NewSearch(SKM_EHidePurpose.HIDE, SKMT_Threat.At(m_vOpen), m_vOpen).IsHidden(pos))
				m_aOpenSpots.Insert(pos);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 近くの敵の車両の車体を、敵の目を遮る物と見ないか
	protected bool CheckVehicle()
	{
		int hidden;
		int blocked;
		foreach (vector pos : m_aOpenSpots)
		{
			if (NewSearch(SKM_EHidePurpose.HIDE, SKMT_Threat.At(m_vOpen), m_vOpen).IsHidden(pos))
				hidden++;

			TraceParam trace = new TraceParam();
			trace.Start = m_vOpen + Vector(0, EYE_M, 0);
			trace.End = pos + Vector(0, 0.4, 0);
			trace.LayerMask = EPhysicsLayerDefs.ViewGeometry | EPhysicsLayerDefs.Foliage | EPhysicsLayerDefs.Projectile;
			trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
			if (GetGame().GetWorld().TraceMove(trace, null) < 1)
				blocked++;
		}

		SKMT_Log.Line(string.Format("HIDEVEHICLE,spots=%1,hidden=%2,blockedByBody=%3", m_aOpenSpots.Count(), hidden, blocked));
		// 車体が線を遮っていなければ、何も確かめていない
		if (hidden == 0 && blocked == m_aOpenSpots.Count())
			return true;

		Fail("the body of the enemy vehicle hides the soldier");
		return false;
	}

	//------------------------------------------------------------------------------------------------
	// 呼び出し元のローカル変数に場所を入れると、一覧を空にしても、その変数が持ち続ける。そのため、位置だけを返す
	protected bool FindCover(notnull array<ref SKM_HidingSpot> spots, out vector pos)
	{
		foreach (SKM_HidingSpot spot : spots)
		{
			if (spot.m_eKind != SKM_EHideKind.COVER)
				continue;

			pos = spot.m_vPos;
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 本体の遮蔽物を、場所を持っている間だけ、占有するか
	protected bool CheckCovers()
	{
		for (int angle = 7; angle < 360; angle += 30)
		{
			SKM_Threat threat = SKMT_Threat.At(Around(m_vTown, angle, 60));
			array<ref SKM_HidingSpot> spots = {};
			NewSearch(SKM_EHidePurpose.HIDE, threat, m_vTown).Run(12, spots);
			vector pos;
			if (!FindCover(spots, pos))
				continue;

			bool whileTaken = NewSearch(SKM_EHidePurpose.HIDE, threat, m_vTown).ReturnsCover(pos);
			spots.Clear();
			bool afterwards = NewSearch(SKM_EHidePurpose.HIDE, threat, m_vTown).ReturnsCover(pos);
			if (!whileTaken && afterwards)
				return true;

			Fail(string.Format("cover is not held,whileTaken=%1,afterwards=%2", whileTaken, afterwards));
			return false;
		}

		Fail("no cover");
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 隠れる位置と撃つ位置の間を、壁や塀が隔てないか。高さも、大きく違わないか
	protected bool CheckWayToFire()
	{
		int checked;
		int blocked;
		int steep;
		for (int angle = 0; angle < 360; angle += 5)
		{
			array<ref SKM_HidingSpot> spots = {};
			NewSearch(SKM_EHidePurpose.HIDE_AND_FIRE, SKMT_Threat.At(Around(m_vTown, angle, 50)), m_vTown).Run(12, spots);
			foreach (SKM_HidingSpot spot : spots)
			{
				if (spot.m_vFirePos == spot.m_vPos)
					continue;

				checked++;
				if (Math.AbsFloat(spot.m_vFirePos[1] - spot.m_vPos[1]) > 1.05)
					steep++;

				TraceParam trace = new TraceParam();
				trace.Start = spot.m_vPos + "0 1.1 0";
				trace.End = spot.m_vFirePos + "0 1.1 0";
				trace.LayerMask = EPhysicsLayerDefs.Static;
				trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
				if (ChimeraCharacter.TraceMoveWithoutCharacters(GetGame().GetWorld(), trace) < 1)
					blocked++;
			}
		}

		SKMT_Log.Line(string.Format("HIDEWAY,checked=%1,blocked=%2,steep=%3", checked, blocked, steep));
		if (checked >= 10 && blocked == 0 && steep == 0)
			return true;

		Fail("cannot step out to the firing position");
		return false;
	}
}
