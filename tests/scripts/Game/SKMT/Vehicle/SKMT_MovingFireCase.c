//! 車体が速く回っている間、車両の砲手が、砲が目標を向くまで撃つのを待つか (AIM_TURN*)。
//! AIM_TURN_OFF では、機能を切ると、本体が10度までのずれを許すままなのを見る
class SKMT_MovingFireCase : SKMT_CannonSiteCase
{
	protected static const int WAIT_MS = 90000;
	protected static const int NOTES = 3;
	protected static const float NEAR = 0.001;
	// 本体が10度までのずれを許し始める、毎秒約10度より、はっきり速くする
	protected static const float TURN_DEG = 20;
	protected static const float FAST_MS = 60;
	protected static const float SLOW_MS = 10;
	protected static const ResourceName HELICOPTER = "{DDDD9B51F1234DF3}Prefabs/Vehicles/Helicopters/UH1H/UH1H_armed.et";
	protected static const float WIDEST_DEG = 10;
	protected static const float FLOOR_DEG = 1;

	protected int m_iNotes;
	protected int m_iAmmo = -1;
	protected BaseMagazineComponent m_Magazine;
	protected Vehicle m_Helicopter;
	protected ChimeraCharacter m_DoorGunner;
	protected AIGroup m_HelicopterCrew;
	protected bool m_bFired;
	protected string m_sWrong;

	//------------------------------------------------------------------------------------------------
	override protected bool IsFeatureOn()
	{
		return m_sName != "AIM_TURN_OFF";
	}

	//------------------------------------------------------------------------------------------------
	override protected ResourceName GetTargetPrefab()
	{
		return TARGET_ARMORED;
	}

	//------------------------------------------------------------------------------------------------
	//! 書き換えたクラスが、撃ってよいとみる角度を決めるたびに呼ぶ
	void NoteTolerance(notnull SCR_AIGetAimErrorOffset node, IEntity shooter, IEntity target, float angularSize, float distance, EWeaponType weaponType, float tolerance)
	{
		if (shooter != m_Gunner || target != m_Target || m_iNotes >= NOTES || !IsAtTurret(m_DoorGunner))
			return;

		float turn = m_Shooter.GetPhysics().GetAngularVelocity().Length() * Math.RAD2DEG;
		if (turn < TURN_DEG * 0.9)
			return;

		float expected = WIDEST_DEG;
		if (IsFeatureOn())
			expected = Math.Max(angularSize * node.GetWeaponTypeFactor(weaponType), FLOOR_DEG);

		SKMT_Log.Line(string.Format("AIMTURN,%1,turn=%2,angularSize=%3,distance=%4,tolerance=%5,expected=%6", m_sName, turn, angularSize, distance, tolerance, expected));
		m_iNotes++;
		// 角度を狭める前に撃った弾を、数えない
		CheckFired(false);
		if (Math.AbsFloat(tolerance - expected) > NEAR)
			m_sWrong = "wrong tolerance";
		else if (IsFeatureOn())
			AskOthers(node, distance);
	}

	//------------------------------------------------------------------------------------------------
	protected void AskOthers(notnull SCR_AIGetAimErrorOffset node, float distance)
	{
		// 本体の車両の点は、この距離では小さく、下限にしかならない。大きく見える点は、作った値で聞く
		Expect(node, m_Gunner, 3, distance, EWeaponType.WT_AUTOCANNON, 3, "a point that looks large");
		Expect(node, m_Gunner, 3, distance, EWeaponType.WT_MACHINEGUN, 6, "a machine gun");
		Expect(node, m_Gunner, 8, distance, EWeaponType.WT_MACHINEGUN, WIDEST_DEG, "the widest angle");
		Expect(node, m_Gunner, 3, 10, EWeaponType.WT_AUTOCANNON, WIDEST_DEG, "a target up close");
		Expect(node, m_Shooter.GetPilot(), 3, distance, EWeaponType.WT_AUTOCANNON, WIDEST_DEG, "the driver");

		// 相手が速く横切るだけでも、本体は10度まで許す。そのときは変えない
		Physics targetBody = m_Target.GetPhysics();
		vector before = targetBody.GetVelocity();
		vector ahead = vector.Direction(m_Gunner.GetOrigin(), m_Target.GetOrigin()).Normalized();
		// 車体の回る向きと打ち消し合わない側へ動かす
		vector across = ahead.Perpend().Normalized() * -1;
		targetBody.SetVelocity(across * FAST_MS);
		Expect(node, m_Gunner, 3, distance, EWeaponType.WT_AUTOCANNON, WIDEST_DEG, "a fast target");
		targetBody.SetVelocity(across * SLOW_MS);
		Expect(node, m_Gunner, 3, distance, EWeaponType.WT_AUTOCANNON, 3, "a slow target");
		targetBody.SetVelocity(ahead * -FAST_MS);
		Expect(node, m_Gunner, 3, distance, EWeaponType.WT_AUTOCANNON, 3, "a target coming straight on");
		targetBody.SetVelocity(before);

		Physics hull = m_Shooter.GetPhysics();
		vector turning = hull.GetAngularVelocity();
		before = hull.GetVelocity();
		hull.SetAngularVelocity(vector.Zero);
		hull.SetVelocity(across * FAST_MS);
		Expect(node, m_Gunner, 3, distance, EWeaponType.WT_AUTOCANNON, 3, "a hull that moves without turning");
		hull.SetVelocity(before);
		hull.SetAngularVelocity(turning);

		Physics air = m_Helicopter.GetPhysics();
		air.SetAngularVelocity(turning);
		Expect(node, m_DoorGunner, 3, distance, EWeaponType.WT_MACHINEGUN, WIDEST_DEG, "a gunner in a helicopter");
		air.SetAngularVelocity(vector.Zero);
	}

	//------------------------------------------------------------------------------------------------
	protected void Expect(notnull SCR_AIGetAimErrorOffset node, IEntity shooter, float angularSize, float distance, EWeaponType weaponType, float expected, string what)
	{
		float got = node.GetTolerance(shooter, m_Target, angularSize, distance, weaponType);
		if (Math.AbsFloat(got - expected) <= NEAR)
			return;

		SKMT_Log.Line(string.Format("AIMTURN,%1,%2: got %3, expected %4", m_sName, what, got, expected));
		m_sWrong = "wrong tolerance for " + what;
	}

	//------------------------------------------------------------------------------------------------
	protected bool SeatInHelicopter()
	{
		// 撃ち合う2両の間は避け、砲手の射線をふさがない
		float forward = vector.Direction(m_Shooter.GetOrigin(), m_Target.GetOrigin()).ToYaw();
		for (int side = 90; side <= 270 && !m_Helicopter; side += 30)
		{
			vector pos = OnGround(m_Shooter.GetOrigin() + Vector(forward + side, 0, 0).AnglesToVector() * 40);
			if (IsOnLand(pos) && IsRoomy(pos))
				m_Helicopter = Vehicle.Cast(SpawnAt(HELICOPTER, pos));
		}

		if (!m_Helicopter)
			return false;

		array<BaseCompartmentSlot> slots = {};
		BaseCompartmentManagerComponent.Cast(m_Helicopter.FindComponent(BaseCompartmentManagerComponent)).GetCompartments(slots);
		foreach (BaseCompartmentSlot slot : slots)
		{
			if (!TurretCompartmentSlot.Cast(slot))
				continue;

			m_DoorGunner = ChimeraCharacter.Cast(slot.SpawnCharacterInCompartment(CREW_US, m_HelicopterCrew));
			if (m_DoorGunner)
				m_aSpawned.Insert(m_DoorGunner);

			return m_DoorGunner != null;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 同じ弾倉の弾が減ったら、撃ったとみる。武器や弾倉が替わっただけの違いは数えない
	protected void CheckFired(bool counts)
	{
		BaseMagazineComponent magazine;
		int ammo;
		BaseWeaponComponent weapon = m_Turret.GetWeaponManager().GetCurrentWeapon();
		if (weapon)
			magazine = weapon.GetCurrentMagazine();

		if (magazine)
			ammo = magazine.GetAmmoCount();

		if (counts && magazine && magazine == m_Magazine && ammo < m_iAmmo)
			m_bFired = true;

		m_Magazine = magazine;
		m_iAmmo = ammo;
	}

	//------------------------------------------------------------------------------------------------
	protected void Turn()
	{
		if (m_Shooter)
			m_Shooter.GetPhysics().SetAngularVelocity(Vector(0, TURN_DEG * Math.DEG2RAD, 0));
	}

	//------------------------------------------------------------------------------------------------
	override protected void Watch()
	{
		if (m_iClockMs == STEP_MS)
		{
			if (!SeatInHelicopter())
			{
				Fail("no gunner in a helicopter");
				return;
			}

			m_Queue.CallLater(Turn, 0, true);
		}

		CheckFired(m_iNotes > 0);

		if ((m_iNotes < NOTES || !m_bFired) && m_sWrong == string.Empty && m_iClockMs < WAIT_MS)
			return;

		if (m_sWrong != string.Empty)
			Fail(m_sWrong);
		else if (m_iNotes < NOTES)
			Fail("gunner never aimed while turning");
		else if (!m_bFired)
			Fail("gunner never fired while turning");
		else
			Finish();
	}
}
