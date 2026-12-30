//! WEAKSPOT_SIDE で、狙いを移した後に、順に見せる状態
enum SKMT_EAmmoStage
{
	NONE,
	HIDDEN,			// 装填中。弾が見えない
	MIXED,			// 弱い弾が先頭の、混ざった弾帯
	NEW_TARGET,		// 弾が見えないうちに、別の相手から替わってきた
	SWAPPED,		// 弱い弾だけの弾倉に替わった
	STRONGER,		// 先頭は同じ弱い弾で、抜ける弾が混ざった弾倉に替わった
	REFILLED,		// 弾倉はそのままで、中の弾が、別の弱い弾だけになった
	KEPT,			// いちばん良い場所ではない所を選んでいる
	BROKEN,			// 狙っていた部品が壊れた
	NEW_WEAPON		// 別の武器から替わってきて、弾が見えない
}

//! 車両の砲手が、装甲車両の、部品か砲手の席に当たりやすい場所へ狙いを移すか (WEAKSPOT_*)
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
	protected static const ResourceName SHELL_BALL = "{1D9DDE1632F33A9E}Prefabs/Weapons/Ammo/Ammo_545x39_Ball_7N6.et";
	// 選び直しは2秒ごと。RECHOSEN_MS の間に、これより多ければ、狙うたびに選んでいる
	protected static const int MAX_CHOOSES = 3;
	static const int DRAWS = 3000;
	static const string LOW_SEAT = "SKM_Seat0";
	static const string HIGH_SEAT = "SKM_Seat2";
	static const float SEAT_MOVED_M = 1.5;
	// 高さは 0.1、0.38、0.66 m。それぞれの間
	protected static const float LOW_SEAT_M = 0.24;
	protected static const float HIGH_SEAT_M = 0.52;
	// 席の位置から、頭までの高さ
	protected static const float HEAD_M = 0.8;
	protected static const float SIGMA_ERROR = 0.1;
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
	protected int m_iStageChooses;
	protected int m_iSecondSpot;
	protected string m_sZone;
	protected string m_sBrokenZone;
	protected bool m_bBrokenOpen;
	protected bool m_bAverage;
	protected bool m_bStageMoved;
	protected bool m_bWantsSigma;
	protected float m_fSigmaError = -1;
	protected float m_fRight;
	protected float m_fSpread;
	protected ResourceName m_sStrongAmmo;
	protected int m_iNotedMs = -1;
	protected bool m_bMoved;
	protected bool m_bMovedEarly;
	protected bool m_bMovedOther;
	protected bool m_bAskedOther;
	protected ref array<ResourceName> m_aLentAmmo = {};
	protected bool m_bMoveAsked;
	// 席が動いたことにした回数と、砲手がそれを受け取った回数
	protected int m_iSeatMoves;
	protected int m_iSeatMovesTaken;
	// 砲手の席の、低い所のほかを、遮蔽に隠れたことにするか
	protected bool m_bHidesUpperSeat;
	protected int m_iHiddenMs;
	protected vector m_vError;
	protected vector m_vAim;
	protected vector m_vSpot;
	protected vector m_vFirstSpot;
	protected ResourceName m_sAmmo;
	protected ref SKM_ShellPower m_Power;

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
	//! 砲手の席も候補に入れるか。ほかのケースは、部品だけで見る
	bool SeesGunner()
	{
		return m_sName == "WEAKSPOT_GUNNER" || m_sName == "WEAKSPOT_FRONT";
	}

	//------------------------------------------------------------------------------------------------
	bool TakesMovedSeat(IEntity shooter)
	{
		if (m_iSeatMovesTaken >= m_iSeatMoves || shooter != m_Gunner)
			return false;

		m_iSeatMovesTaken++;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	bool WantsSeatChosen()
	{
		return m_iSeatMoves == 2;
	}

	//------------------------------------------------------------------------------------------------
	bool HidesZone(string zone)
	{
		return m_bHidesUpperSeat && zone.StartsWith("SKM_Seat") && zone != LOW_SEAT;
	}

	//------------------------------------------------------------------------------------------------
	bool HidesAmmo()
	{
		return m_eStage == SKMT_EAmmoStage.HIDDEN || m_eStage == SKMT_EAmmoStage.NEW_TARGET || m_eStage == SKMT_EAmmoStage.NEW_WEAPON;
	}

	//------------------------------------------------------------------------------------------------
	bool IsStaged()
	{
		return m_eStage != SKMT_EAmmoStage.NONE;
	}

	//------------------------------------------------------------------------------------------------
	bool IsGun(notnull TurretControllerComponent turret)
	{
		return turret == m_Turret;
	}

	//------------------------------------------------------------------------------------------------
	bool TakesNewMagazine(IEntity shooter)
	{
		return (m_eStage == SKMT_EAmmoStage.SWAPPED || m_eStage == SKMT_EAmmoStage.STRONGER) && m_iStageNotes == 0 && shooter == m_Gunner;
	}

	//------------------------------------------------------------------------------------------------
	bool TakesSecondSpot(IEntity shooter)
	{
		return WantsSecondSpot() && shooter == m_Gunner;
	}

	//------------------------------------------------------------------------------------------------
	bool WantsSecondSpot()
	{
		return m_eStage == SKMT_EAmmoStage.KEPT && m_iStageNotes == 0;
	}

	//------------------------------------------------------------------------------------------------
	//! \param index 選んだ場所の順番。どれも選び続けなければ -1
	//! \param average 本体の点が2つあれば、その平均と比べたか
	void NoteSecondSpot(int index, bool average)
	{
		m_iSecondSpot = index;
		m_bAverage = average;
	}

	//------------------------------------------------------------------------------------------------
	bool TakesBroken(IEntity shooter)
	{
		return m_eStage == SKMT_EAmmoStage.BROKEN && m_iStageNotes == 0 && shooter == m_Gunner;
	}

	//------------------------------------------------------------------------------------------------
	//! 選んだ場所の部品
	void NoteZone(IEntity shooter, string zone)
	{
		if (shooter == m_Gunner)
			m_sZone = zone;
	}

	//------------------------------------------------------------------------------------------------
	//! 場所を選ぶときに、当たりやすさに数えた部品
	void NoteOpen(string zone)
	{
		if (m_eStage == SKMT_EAmmoStage.BROKEN && zone == m_sBrokenZone)
			m_bBrokenOpen = true;
	}

	//------------------------------------------------------------------------------------------------
	void NoteChoose()
	{
		m_iStageChooses++;
	}

	//------------------------------------------------------------------------------------------------
	bool WantsSigma(IEntity shooter)
	{
		return m_bWantsSigma && m_fSigmaError < 0 && shooter == m_Gunner;
	}

	//------------------------------------------------------------------------------------------------
	void NoteSigma(float error)
	{
		m_fSigmaError = error;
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
	//! 弾倉の index 番目の弾の代わりに、入っていることにする弾。なければ空
	ResourceName GetLentAmmo(int index)
	{
		if (m_aLentAmmo.IsEmpty())
			return ResourceName.Empty;

		return m_aLentAmmo[index % m_aLentAmmo.Count()];
	}

	//------------------------------------------------------------------------------------------------
	//! 書き換えたクラスが、狙う場所を決めるたびに呼ぶ
	void NoteAim(IEntity shooter, BaseTarget target, notnull AimPoint point, float spread, bool moved, vector spot, ResourceName ammo, SKM_ShellPower power)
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
			m_aLentAmmo = {ammo};
			m_bMovedOther = weakSpot.Find(m_TripodGunner, target, point, spread, other);
			m_aLentAmmo.Clear();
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
		m_Power = power;
		m_fSpread = spread;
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
		m_fRight = right.Length();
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
		else if (m_iReadyMs >= 0 && m_iNotedMs - m_iReadyMs >= QUIET_MS && m_Power && m_Power.IsKnown())
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchMoved()
	{
		if (m_Cover)
		{
			WatchCover();
			return;
		}

		if (m_eStage != SKMT_EAmmoStage.NONE)
		{
			WatchStage();
			return;
		}

		if (m_bWantsSigma)
		{
			WatchSigma();
			return;
		}

		if (SeesGunner())
		{
			WatchGunner();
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
		{
			m_bWantsSigma = true;
			m_iNotes = 0;
			GetCombat().SetAISkill(EAISkill.VETERAN);
		}
		else
		{
			m_sStrongAmmo = m_sAmmo;
			m_vFirstSpot = m_Target.CoordToLocal(m_vSpot);
			StartStage(SKMT_EAmmoStage.HIDDEN);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 砲手の席を狙うか。相手には運転手しかいないので、空の席でも狙うことになる
	protected void WatchGunner()
	{
		if (m_iSeatMovesTaken < m_iSeatMoves || m_bHidesUpperSeat && m_iNotedMs - m_iHiddenMs < RECHOSEN_MS)
			return;

		BaseCompartmentSlot seat = SKM_GunnerSeat.Find(m_Target);
		if (!seat)
		{
			Fail("no seat of the gunner");
			return;
		}

		vector away = m_Target.CoordToLocal(m_vSpot) - m_Target.CoordToLocal(seat.GetPosition());
		float height = away[1];
		away[1] = 0;
		vector muzzle[4];
		m_Turret.GetWeaponManager().GetCurrentMuzzleTransform(muzzle);
		vector to = m_vSpot - muzzle[3];
		float off = (to - muzzle[2] * vector.Dot(to, muzzle[2])).Length();
		SKMT_Log.Line(string.Format("WEAKSPOT,%1,t=%2,zone=%3,from the seat=%4,height=%5,gun off=%6", m_sName, m_iClockMs, m_sZone, away.Length(), height, off));
		if (!m_bMoved || away.Length() > SAME_M || height < 0 || height > HEAD_M)
			Fail("does not aim at the seat of the gunner");
		else if (m_iSeatMoves == 0 && off > NEAR_M)
			Fail("gun does not point at the seat");
		else if (m_iSeatMoves < 2)
			m_iSeatMoves++;
		else if (!m_bHidesUpperSeat && (m_sZone != HIGH_SEAT || height < HIGH_SEAT_M))
			Fail("does not keep the height");
		else if (!m_bHidesUpperSeat)
		{
			m_bHidesUpperSeat = true;
			m_iHiddenMs = m_iClockMs;
		}
		else if (m_sZone != LOW_SEAT || height > LOW_SEAT_M)
			Fail("does not aim at the visible part of the seat");
		else
		{
			m_bHidesUpperSeat = false;
			PlaceCover();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 場所を選ぶときに渡すずれの幅が、本体のくじの幅と同じか
	protected void WatchSigma()
	{
		// 腕前を替えてから、2回は狙わせる。1回目は、替える前から決めていた途中かもしれない
		if (m_iNotes < 2 || m_fSigmaError < 0)
			return;

		float wanted = m_fRight * FACTOR_DISTANCE * FACTOR_WEAPON * FACTOR_LIGHT * SKM_AimSpread.GetSigma(EAISkill.VETERAN);
		SKMT_Log.Line(string.Format("WEAKSPOT,%1,t=%2,sigma error=%3,spread=%4,wanted=%5", m_sName, m_iClockMs, m_fSigmaError, m_fSpread, wanted));
		if (m_fSigmaError > SIGMA_ERROR)
			Fail("the spread of a skill is not the vanilla one");
		else if (wanted <= 0 || Math.AbsFloat(m_fSpread / wanted - 1) > 0.05)
			Fail("chose the spot with a wrong spread");
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected void StartStage(SKMT_EAmmoStage stage)
	{
		m_eStage = stage;
		m_iStageMs = m_iClockMs;
		m_iStageNotes = 0;
		m_iStageChooses = 0;
		if (stage == SKMT_EAmmoStage.MIXED || stage == SKMT_EAmmoStage.STRONGER || stage == SKMT_EAmmoStage.KEPT)
			m_aLentAmmo = {SHELL_WEAK, m_sStrongAmmo};
		else if (stage == SKMT_EAmmoStage.SWAPPED)
			m_aLentAmmo = {SHELL_WEAK};
		else if (stage == SKMT_EAmmoStage.REFILLED)
			m_aLentAmmo = {SHELL_BALL};
		else if (stage == SKMT_EAmmoStage.BROKEN)
			BreakPart();
	}

	//------------------------------------------------------------------------------------------------
	protected void BreakPart()
	{
		m_sBrokenZone = m_sZone;
		array<HitZone> zones = {};
		HitZoneContainerComponent.Cast(m_Target.FindComponent(HitZoneContainerComponent)).GetAllHitZonesInHierarchy(zones);
		foreach (HitZone zone : zones)
		{
			if (zone.GetName() != m_sBrokenZone)
				continue;

			zone.SetHealthScaled(0);
			if (zone.GetDamageState() != EDamageState.DESTROYED)
				Fail("cannot break the part");

			return;
		}

		Fail("no part to break");
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchStage()
	{
		if (m_iStageNotes == 0)
			return;

		string stage = typename.EnumToString(SKMT_EAmmoStage, m_eStage);
		// 選び直しを待たずに、すぐに決め直すかを見るので、替えた後の1回目で比べる
		if (m_eStage != SKMT_EAmmoStage.BROKEN && m_bStageMoved != KeepsMoving())
		{
			Fail(string.Format("%1: moved=%2 at the first aim", stage, m_bStageMoved));
			return;
		}

		if (m_eStage <= SKMT_EAmmoStage.MIXED)
		{
			if (!m_bMoved || vector.Distance(m_Target.CoordToLocal(m_vSpot), m_vFirstSpot) > SAME_M)
			{
				Fail(stage + ": forgot the spot or the round");
				return;
			}

			if (m_iNotedMs - m_iStageMs < RECHOSEN_MS || m_iStageNotes <= MAX_CHOOSES + 1)
				return;

			if (m_iStageChooses > MAX_CHOOSES)
			{
				Fail(string.Format("%1: chose %2 times", stage, m_iStageChooses));
				return;
			}
		}

		if (m_eStage == SKMT_EAmmoStage.KEPT && (m_iSecondSpot <= 0 || !m_bAverage))
		{
			Fail(string.Format("KEPT: spot %1, average=%2", m_iSecondSpot, m_bAverage));
			return;
		}

		// ほかの部品へ移るか、本体の点へ戻るかは、相手の向きと腕前で変わる
		if (m_eStage == SKMT_EAmmoStage.BROKEN && (m_iStageChooses == 0 || m_bBrokenOpen || m_bMoved && m_sZone == m_sBrokenZone))
		{
			Fail(string.Format("BROKEN: chooses=%1, counts %2=%3, aims at %4", m_iStageChooses, m_sBrokenZone, m_bBrokenOpen, m_sZone));
			return;
		}

		SKMT_Log.Line(string.Format("WEAKSPOT,%1,t=%2,stage=%3,moved=%4,ammo=%5,aims=%6,chooses=%7", m_sName, m_iClockMs, stage, m_bStageMoved, FilePath.StripPath(m_sAmmo), m_iStageNotes, m_iStageChooses));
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
		return m_eStage != SKMT_EAmmoStage.SWAPPED && m_eStage != SKMT_EAmmoStage.REFILLED && m_eStage != SKMT_EAmmoStage.NEW_WEAPON;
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
		int open;
		foreach (SKM_ArmorHit hit : line.m_aHits)
		{
			if (m_Power.Pierces(hit.m_fKinetic, hit.m_fChemical))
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
