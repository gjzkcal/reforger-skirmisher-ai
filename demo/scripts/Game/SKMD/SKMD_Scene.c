enum SKMD_EScene
{
	ATTACK,
	MEET,
	GUN_TRUCK
}

//! 戦わせる場所。どちらの側も、中心から、向きに沿って半分の距離だけ離れた所から始める
class SKMD_Site
{
	vector m_vCenter;
	vector m_vForward;
	float m_fLengthM;

	//------------------------------------------------------------------------------------------------
	//! \param angle 攻める側から、守る側への向き (北が 0、東が 90)
	void SKMD_Site(float x, float z, float angle, float lengthM)
	{
		m_vCenter = SKMD_Site.OnGround(Vector(x, 0, z));
		m_vForward = Vector(Math.Sin(angle * Math.DEG2RAD), 0, Math.Cos(angle * Math.DEG2RAD));
		m_fLengthM = lengthM;
	}

	//------------------------------------------------------------------------------------------------
	static vector OnGround(vector pos)
	{
		pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
		return pos;
	}

	//------------------------------------------------------------------------------------------------
	//! \param along 中心からの、守る側への割合。-0.5 が攻める側の出発点、0.5 が守る側
	//! \param acrossM 攻める側から見て、右への距離
	vector At(float along, float acrossM = 0)
	{
		vector right = Vector(m_vForward[2], 0, -m_vForward[0]);
		return OnGround(m_vCenter + m_vForward * along * m_fLengthM + right * acrossM);
	}
}

//! 場面ごとの場所。
//! 座標は、GM_Arland を 40 m ごとに区切って、高さ、木、建物、道路までの距離を調べ、専用サーバーで戦わせて選んだ (1.9.0.42、2026-12-28)。
//! 向きは、東西南北にぴったりは合わせない。本体の制圧射撃の処理が、相手への向きの z が 0 のときに、ゼロ除算の例外を出す
class SKMD_Sites
{
	//------------------------------------------------------------------------------------------------
	static void Get(SKMD_EScene scene, notnull array<ref SKMD_Site> sites)
	{
		string custom;
		if (System.GetCLIParam("skmdSite", custom))
		{
			array<string> parts = {};
			custom.Split(",", parts, true);
			if (parts.Count() == 4)
			{
				sites.Insert(new SKMD_Site(parts[0].ToFloat(), parts[1].ToFloat(), parts[2].ToFloat(), parts[3].ToFloat()));
				return;
			}
		}

		if (scene == SKMD_EScene.ATTACK)
		{
			sites.Insert(new SKMD_Site(1440, 3120, 168.75, 300));
			sites.Insert(new SKMD_Site(1560, 2240, 303.75, 300));
		}
		else if (scene == SKMD_EScene.MEET)
		{
			sites.Insert(new SKMD_Site(1760, 1120, 78.75, 320));
			sites.Insert(new SKMD_Site(2320, 1320, 33.75, 320));
		}
		else
		{
			sites.Insert(new SKMD_Site(1880, 1120, 101.25, 240));
			sites.Insert(new SKMD_Site(2800, 2160, 191.25, 240));
		}
	}
}
