//! WEAKSPOT_SIDE で、狙いを移した後に、順に見せる状態
enum SKMT_EAmmoStage
{
	NONE,
	HIDDEN,			// 装填中。弾が見えない
	MIXED,			// 同じ弾倉の、次の弾が弱い
	NEW_TARGET,		// 弱い弾のまま、別の相手から替わってきた
	SWAPPED,		// 弱い弾だけの弾倉に替わった
	STRONGER,		// その弾倉で、抜ける弾が見えた
	NEW_WEAPON		// 別の武器から替わってきて、弾が見えない
}

//! 車両の砲手が、装甲車両の、部品に当たりやすい場所へ狙いを移すか (WEAKSPOT_*)
class SKMT_WeakSpotCase : SKMT_CannonSiteCase
{
	protected static const int WAIT_MS = 90000;
	// 狙いを移してから、砲が向ききるまで
	protected static const int SETTLE_MS = 6000;
	// 選び直しは2秒ごと。弾を隠すか替えた後に、選び直しても同じ場所かを見る
	protected static const int RECHOSEN_MS = 4000;
	// 狙いを移さないことを、表ができてから見届ける長さ。選び直しは2秒ごと
	protected static const int QUIET_MS = 10000;
	protected static const float NEAR_M = 0.3;
	protected static const float COVER_M = 7;
	protected static const float TRIPOD_M = 8;
	protected static const float SAME_M = 0.1;
	// 装甲を、ほとんど抜けない弾
	protected static const ResourceName SHELL_WEAK = "{A47C098284929418}Prefabs/Weapons/Ammo/Ammo_25x137/Ammo_25x137_HEIT_M792.et";
	static const float RANDOM_RIGHT = 1.5;
	static const float RANDOM_UP = 0.6;
	static const float FACTOR_DISTANCE = 0.8;
	static const float FACTOR_WEAPON = 1.5;
	static const float FACTOR_LIGHT = 1.25;

	protected Vehicle m_Cover;
	protected int m_iMovedMs = -1;
	protected int m_iReadyMs = -1;
	protected int m_iNotes;
	protected int m_iBounds;
	protected SKMT_EAmmoStage m_eStage;
	protected int m_iStageMs;
	protected int m_iStageNotes;
	protected bool m_bStageMoved;
	protected ResourceName m_sStrongAmmo;
	protected int m_iNotedMs = -1;
	protected bool m_bMoved;
	protected bool m_bMovedEarly;
	protected bool m_bMovedOther;
	protected bool m_bAskedOther;
	protected ResourceName m_sLentAmmo;
	protected bool m_bMoveAsked;
	protected vector m_vError;
	protected vector m_vAim;
	protected vector m_vSpot;
	protected vector m_vFirstSpot;
	protected ResourceName m_sAmmo;

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		SKM_ArmorMaps.SKMT_Forget();
		super.Run();
		if (m_Target && m_sName != "WEAKSPOT_FRONT")
			m_Target.SetYawPitchRoll(m_Target.GetYawPitchRoll() + Vector(90, 0, 0));
	}

	//------------------------------------------------------------------------------------------------
	override protected bool IsFeatureOn()
	{
		return m_sName != "WEAKSPOT_OFF";
	}

	//------------------------------------------------------------------------------------------------
	override protected ResourceName GetTargetPrefab()
	{
		return TARGET_ARMORED;
	}

	//------------------------------------------------------------------------------------------------
	bool HidesAmmo()
	{
		return m_eStage == SKMT_EAmmoStage.HIDDEN || m_eStage == SKMT_EAmmoStage.NEW_WEAPON;
	}

	//------------------------------------------------------------------------------------------------
	bool SwapsMagazine()
	{
		return m_eStage >= SKMT_EAmmoStage.SWAPPED;
	}

	//------------------------------------------------------------------------------------------------
	bool KeepsMagazine()
	{
		return m_eStage != SKMT_EAmmoStage.NONE && !SwapsMagazine();
	}

	//------------------------------------------------------------------------------------------------
	bool TakesNewTarget(IEntity shooter)
	{
		return m_eStage == SKMT_EAmmoStage.NEW_TARGET && m_iStageNotes == 0 && shooter == m_Gunner;
	}

	//------------------------------------------------------------------------------------------------
	bool TakesNewWeapon(IEntity shooter)
	{
		return m_eStage == SKMT_EAmmoStage.NEW_WEAPON && m_iStageNotes == 0 && shooter == m_Gunner;
	}

	//------------------------------------------------------------------------------------------------
	//! 弾倉にあるものの代わりに、撃つことにする弾。なければ空
	ResourceName GetLentAmmo()
	{
		return m_sLentAmmo;
	}

	//------------------------------------------------------------------------------------------------
	//! 書き換えたクラスが、狙う場所を決めるたびに呼ぶ
	void NoteAim(IEntity shooter, BaseTarget target, notnull AimPoint point, float spread, bool moved, vector spot, ResourceName ammo)
	{
		if (shooter != m_Gunner || !target || target.GetTargetEntity() != m_Target)
			return;

		vector aim = point.GetPosition();
		if (moved && !m_bAskedOther && IsAtTurret(m_TripodGunner))
		{
			m_bAskedOther = true;
			vector other;
			SKM_WeakSpotAim weakSpot = new SKM_WeakSpotAim();
			// 三脚の機関銃の弾では抜けず、除く条件が外れても、狙いを移さない。車両の砲の弾を撃つことにして聞く
			ResourceName lent = m_sLentAmmo;
			m_sLentAmmo = ammo;
			m_bMovedOther = weakSpot.Find(m_TripodGunner, target, point, spread, other);
			m_sLentAmmo = lent;
		}

		m_iNotes++;
		m_iNotedMs = m_iClockMs;
		if (m_iStageNotes == 0)
			m_bStageMoved = moved;

		m_iStageNotes++;
		if (moved != m_bMoved || m_iNotes == 1)
			SKMT_Log.Line(string.Format("WEAKSPOT,%1,t=%2,moved=%3,aim=%4,spot=%5,spread=%6,ammo=%7", m_sName, m_iClockMs, moved, m_Target.CoordToLocal(aim), m_Target.CoordToLocal(spot), spread, FilePath.StripPath(ammo)));

		m_bMoved = moved;
		m_vAim = aim;
		m_vSpot = spot;
		m_sAmmo = ammo;
		if (moved && m_iMovedMs < 0)
			m_iMovedMs = m_iClockMs;

		if (moved && !SKM_ArmorMaps.SKMT_IsReady(m_Target))
			m_bMovedEarly = true;
	}

	//------------------------------------------------------------------------------------------------
	//! 狙うときの、ずれの幅を決めるたびに呼ぶ
	void NoteBounds(IEntity shooter, BaseTarget target, vector right, vector up)
	{
		if (shooter != m_Gunner || !target || target.GetTargetEntity() != m_Target)
			return;

		m_iBounds++;
		if (FixesSpread())
			m_vError = (right * RANDOM_RIGHT + up * RANDOM_UP) * (FACTOR_DISTANCE * FACTOR_WEAPON * FACTOR_LIGHT);
	}

	//------------------------------------------------------------------------------------------------
	void NoteMoveAsked()
	{
		m_bMoveAsked = true;
	}

	//------------------------------------------------------------------------------------------------
	bool FixesSpread()
	{
		return m_sName == "WEAKSPOT_SPREAD";
	}

	//------------------------------------------------------------------------------------------------
	override protected void Watch()
	{
		if (m_iClockMs == STEP_MS && m_sName == "WEAKSPOT_SIDE" && !SeatAtTripod(OnGround(m_Shooter.GetOrigin() - m_Shooter.GetTransformAxis(0) * TRIPOD_M)))
		{
			Fail("no soldier at the tripod");
			return;
		}

		// 腕前によるずれを 0 にして、砲の向きで、狙った場所を確かめる。正面から撃つケースでは、ふつうの腕前のずれで比べさせる
		if (m_iClockMs == STEP_MS && m_sName != "WEAKSPOT_FRONT")
			GetCombat().SetAISkill(EAISkill.CYLON);

		if (m_iReadyMs < 0 && SKM_ArmorMaps.SKMT_IsReady(m_Target))
		{
			m_iReadyMs = m_iClockMs;
			SKMT_Log.Line(string.Format("WEAKSPOT,%1,t=%2,map ready", m_sName, m_iClockMs));
		}

		if (m_iClockMs > WAIT_MS)
			Fail("not decided in time");
		else if (m_bMovedEarly)
			Fail("moved before the map was ready");
		else if (m_bMovedOther)
			Fail("moved the aim of a soldier who is not a vehicle gunner");
		else if (m_sName == "WEAKSPOT_OFF")
			WatchOff();
		else if (m_sName == "WEAKSPOT_FRONT")
			WatchFront();
		else if (m_iMovedMs >= 0 && m_iClockMs - m_iMovedMs >= SETTLE_MS)
			WatchMoved();
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchOff()
	{
		if (m_iBounds == 0 || m_iClockMs < 25000)
			return;

		if (m_bMoveAsked || m_iMovedMs >= 0 || m_iReadyMs >= 0 || SKM_ArmorMaps.SKMT_IsMeasuring())
			Fail("worked while turned off");
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	//! 正面からは、本体の点も部品の近くを通る。はっきり良い場所がなければ、本体の点のままにする
	protected void WatchFront()
	{
		if (m_iMovedMs >= 0)
			Fail("moved for little gain");
		else if (m_iReadyMs >= 0 && m_iNotedMs - m_iReadyMs >= QUIET_MS && !m_sAmmo.IsEmpty())
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchMoved()
	{
		if (m_sName == "WEAKSPOT_COVER" && m_Cover)
		{
			WatchCover();
			return;
		}

		if (m_eStage != SKMT_EAmmoStage.NONE)
		{
			WatchStage();
			return;
		}

		string wrong = CheckGun();
		if (wrong != string.Empty)
		{
			Fail(wrong);
			return;
		}

		if (m_sName == "WEAKSPOT_COVER")
			PlaceCover();
		else if (FixesSpread())
			Finish();
		else
		{
			m_sStrongAmmo = m_sAmmo;
			m_vFirstSpot = m_Target.CoordToLocal(m_vSpot);
			StartStage(SKMT_EAmmoStage.HIDDEN);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void StartStage(SKMT_EAmmoStage stage)
	{
		m_eStage = stage;
		m_iStageMs = m_iClockMs;
		m_iStageNotes = 0;
		if (stage == SKMT_EAmmoStage.MIXED)
			m_sLentAmmo = SHELL_WEAK;
		else if (stage == SKMT_EAmmoStage.STRONGER)
			m_sLentAmmo = m_sStrongAmmo;
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchStage()
	{
		if (m_iStageNotes == 0)
			return;

		string stage = typename.EnumToString(SKMT_EAmmoStage, m_eStage);
		// 選び直しを待たずに、すぐに決め直すかを見るので、替えた後の1回目で比べる
		if (m_bStageMoved != KeepsMoving())
		{
			Fail(string.Format("%1: moved=%2 at the first aim", stage, m_bStageMoved));
			return;
		}

		if (m_eStage <= SKMT_EAmmoStage.MIXED)
		{
			if (!m_bMoved || vector.Distance(m_Target.CoordToLocal(m_vSpot), m_vFirstSpot) > SAME_M || m_sAmmo != m_sStrongAmmo)
			{
				Fail(stage + ": forgot the spot or the round");
				return;
			}

			if (m_iNotedMs - m_iStageMs < RECHOSEN_MS)
				return;
		}

		SKMT_Log.Line(string.Format("WEAKSPOT,%1,t=%2,stage=%3,moved=%4,ammo=%5", m_sName, m_iClockMs, stage, m_bStageMoved, FilePath.StripPath(m_sAmmo)));
		if (m_eStage != SKMT_EAmmoStage.NEW_WEAPON)
			StartStage(m_eStage + 1);
		else if (!m_bAskedOther)
			Fail("the soldier at the tripod was never asked");
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	//! 今の状態で、狙いを移しているはずか
	protected bool KeepsMoving()
	{
		return m_eStage != SKMT_EAmmoStage.SWAPPED && m_eStage != SKMT_EAmmoStage.NEW_WEAPON;
	}

	//------------------------------------------------------------------------------------------------
	//! \return 砲が、選んだ場所 (ずれを決めたケースでは、ずれの分だけ離れた所) を向き、その先で、抜ける装甲の後ろに部品があれば、空
	protected string CheckGun()
	{
		vector muzzle[4];
		if (!m_bMoved || !m_Turret.GetWeaponManager().GetCurrentMuzzleTransform(muzzle))
			return "lost the spot";

		vector to = m_vSpot + m_vError - muzzle[3];
		float reach = vector.Dot(to, muzzle[2]);
		float off = (to - muzzle[2] * reach).Length();
		SKM_ArmorLine line = new SKM_ArmorLine();
		line.Trace(muzzle[3] + muzzle[2] * (reach - 10), muzzle[3] + muzzle[2] * (reach + 5), m_Target);
		SKM_ShellPower power = SKM_ShellPower.Of(m_sAmmo);
		int open;
		foreach (SKM_ArmorHit hit : line.m_aHits)
		{
			if (power.Pierces(hit.m_fKinetic, hit.m_fChemical))
				open++;
		}

		SKMT_Log.Line(string.Format("WEAKSPOT,%1,t=%2,gun off=%3,parts=%4,fromVanilla=%5,error=%6", m_sName, m_iClockMs, off, open, vector.Distance(m_vSpot, m_vAim), m_vError.Length()));
		if (off > NEAR_M)
			return "gun does not point at the spot";

		if (FixesSpread())
		{
			if (m_vError.Length() < NEAR_M * 3)
				return "the error is too small to see";

			return string.Empty;
		}

		if (open == 0)
			return "no part behind the spot";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! 選んだ場所の手前に、別の車両を置く
	protected void PlaceCover()
	{
		vector towards = vector.Direction(m_vSpot, m_Shooter.GetOrigin());
		towards[1] = 0;
		m_vFirstSpot = m_Target.CoordToLocal(m_vSpot);
		vector at = OnGround(m_vSpot + towards.Normalized() * COVER_M);
		m_Cover = SpawnTowards(TARGET_ARMORED, at, m_Shooter.GetOrigin());
		if (!m_Cover)
			Fail("no cover");

		m_iMovedMs = m_iClockMs;
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchCover()
	{
		if (m_iNotedMs - m_iMovedMs < RECHOSEN_MS)
			return;

		if (m_bMoved && vector.Distance(m_Target.CoordToLocal(m_vSpot), m_vFirstSpot) < SAME_M)
			Fail("kept the covered spot");
		else
			Finish();
	}
}
