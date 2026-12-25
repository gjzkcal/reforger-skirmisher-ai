//! 使う敵の位置が、分隊の知っているものだけかを見る。敵がいても、知らない間は、位置を返さない。知った後は、知っている位置を返す
class SKMT_HideKnownCase : SKMT_Case
{
	protected static const int WATCH_MAX_S = 120;

	protected bool m_bUnknownChecked;

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		vector site = GetSite();
		m_Group = SCR_AIGroup.Cast(SpawnAt(GROUP_USSR, site));
		if (!GetUtility(m_Group))
		{
			Fail("no group");
			return;
		}

		if (!SpawnApproachingEnemy(site, true))
			return;

		m_Queue.CallLater(Watch, 1000, true, site);
	}

	//------------------------------------------------------------------------------------------------
	protected void Watch(vector site)
	{
		m_iWatchedS++;
		KeepAwake(m_Group);
		KeepAwake(m_EnemyGroup);
		if (m_iWatchedS == ENEMY_MOVE_AT_S)
			SendEnemyTo(site);

		SCR_AIGroupUtilityComponent utility = GetUtility(m_Group);
		if (!utility || m_iWatchedS > WATCH_MAX_S)
		{
			Fail("enemy was not found in time");
			return;
		}

		SKM_Threat threat = SKM_Threat.FromKnownEnemies(utility, m_Group.GetOrigin());
		array<vector> known = {};
		if (utility.m_Perception)
		{
			foreach (SCR_AIGroupTargetCluster cluster : utility.m_Perception.m_aTargetClusters)
			{
				foreach (SCR_AITargetInfo target : cluster.m_aTargets)
				{
					known.Insert(target.m_vWorldPos);
				}
			}
		}

		if (known.IsEmpty())
		{
			if (threat)
				Fail("position of an unknown enemy was used");
			else if (NearestEnemySoldierM(m_Group.GetOrigin()) < float.MAX)
				m_bUnknownChecked = true;

			return;
		}

		if (!threat)
			return;

		SKMT_Log.Line(string.Format("HIDEKNOWN,t=%1,unknownChecked=%2,pos=%3,known=%4,aboveGroundM=%5", m_iWatchedS, m_bUnknownChecked, threat.GetPos(), known.Count(), threat.GetPos()[1] - GetGame().GetWorld().GetSurfaceY(threat.GetPos()[0], threat.GetPos()[2])));
		if (!m_bUnknownChecked)
			Fail("never saw the squad without a known enemy");
		else if (!known.Contains(threat.GetPos()) || !AreKnown(threat, known))
			Fail("threat is not at a known position");
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	//! 隠れる相手の位置が、2つ目から後も、すべて、分隊の知っている位置か
	protected bool AreKnown(notnull SKM_Threat threat, notnull array<vector> known)
	{
		array<vector> eyes = {};
		threat.GetEyes(m_Group.GetOrigin(), false, eyes);
		foreach (vector eye : eyes)
		{
			bool found;
			foreach (vector pos : known)
			{
				if (vector.DistanceXZ(eye, pos) < 0.1)
					found = true;
			}

			if (!found)
				return false;
		}

		return true;
	}
}
