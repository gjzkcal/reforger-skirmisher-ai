//! 自動装填の間も、砲手が目標を保つか (RELOAD_*)。機関砲の車両の砲手に、敵の車両を狙わせてから、砲塔の弾を空にして、装填の間と同じ形にする。
//! RELOAD_OFF で、機能を切ると目標を捨てることを見て、ほかのケースの場面が、本当に目標を捨てる場面であることを確かめる
class SKMT_ReloadCase : SKMT_Case
{
	protected static const ResourceName SHOOTER = "{0FBF8F010F81A4E5}Prefabs/Vehicles/Wheeled/LAV25/LAV25.et";
	protected static const ResourceName TARGET_ARMORED = "{C012BB3488BEA0C2}Prefabs/Vehicles/Wheeled/BTR70/BTR70.et";
	protected static const ResourceName TARGET_LIGHT = "{259EE7B78C51B624}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469.et";
	protected static const ResourceName CREW_US = "{E1CB513B8B9B08F4}Prefabs/Characters/Factions/BLUFOR/US_Army/Character_US_Crew.et";
	protected static const ResourceName CREW_USSR = "{9FFEF10757E742EB}Prefabs/Characters/Factions/OPFOR/USSR_Army/Character_USSR_Crew.et";
	protected static const float DISTANCE_M = 120;
	protected static const float EYE_M = 2;
	protected static const float SPARE_M = 8;
	protected static const int STEP_MS = 250;
	protected static const int AIM_WAIT_MS = 90000;
	// 本体の選び直しは 0.5秒おき。空にした直後の答えは、数えない
	protected static const int SETTLE_MS = 1500;
	protected static const int KEEP_MS = 10000;
	protected static const int WATCH_MS = 5000;
	// 降りる動作に約6秒かかる。空になってから15秒で、どのみち諦めるので、それより前に見る
	protected static const int ORDER_WATCH_MS = 8000;
	// 諦める 15秒の、前と後
	protected static const int DRY_KEEP_MS = 13000;
	protected static const int DRY_GIVEN_UP_MS = 17000;
	protected static const int DRY_END_MS = 27000;
	// 替わった後の5秒に、本体の選び直しは10回ほど。1、2回では、延ばすのをやめたのか、長く延ばしているのかを分けられない
	protected static const int MIN_REFUSED = 4;
	protected static const float BLEED_S = 20;
	protected static const float URGENT_BLEED_S = 30;
	protected static const float FAR_M = 1200;
	protected static const float HIDDEN_MOVE_M = 80;
	protected static const float HIDDEN_NEAR_M = 20;
	// 自動装填の戦車で測った、弾が入ってから砲が動き始めるまでの時間と、狙いに戻るまでの時間と速さ
	protected static const float SWING_START_MS = 150;
	protected static const float SWING_END_MS = 1300;
	protected static const float SWING_DEG_PER_MS = 0.009;
	protected static const float SWING_LIMIT_MS = 2000;
	// 撃ち方を選ぶ間隔の分だけ、遅れてよい
	protected static const float SWING_SLACK_MS = 500;
	protected static const float TILT_DEG = 8;
	protected static const float TILT_NEAR_DEG = 2.5;

	protected string m_sKind;
	protected bool m_bSavedVehicle;
	protected Vehicle m_Shooter;
	protected Vehicle m_Target;
	protected Vehicle m_Spare;
	protected AIGroup m_ShooterCrew;
	protected AIGroup m_TargetCrew;
	protected ChimeraCharacter m_Gunner;
	protected ChimeraCharacter m_Driver;
	protected TurretControllerComponent m_Turret;
	protected BaseWeaponComponent m_Cannon;
	protected int m_iClockMs;
	protected int m_iEmptyAtMs = -1;
	protected int m_iKept;
	protected int m_iRefused;
	protected int m_iKeptAfter;
	protected int m_iRefusedAfter;
	protected int m_iLost;
	protected int m_iHeld;
	protected int m_iNotAttacking;
	protected int m_iTriedEmpty;
	protected int m_iWaited;
	protected int m_iFiredAfter;
	protected bool m_bChanged;
	protected bool m_bMovedAgain;
	protected vector m_vHiddenAt;
	protected vector m_vSeenAt;
	protected bool m_bRefilled;
	protected int m_iWrongAim;
	protected int m_iLoadedAmmo;
	protected int m_iShotAfterMs = -1;
	protected float m_fLoadedAtMs = -1;
	protected float m_fTreeAfterMs = -1;
	protected int m_iNeedlessWaits;
	protected float m_fLevelGunDeg;
	protected float m_fLevelBodyDeg;

	//------------------------------------------------------------------------------------------------
	bool PretendsSingleShot()
	{
		return m_sKind != "BELT";
	}

	//------------------------------------------------------------------------------------------------
	bool PretendsSwing()
	{
		return m_sKind == "SWING" || m_sKind == "ROCKING";
	}

	//------------------------------------------------------------------------------------------------
	//! 弾が入ってから、装填の角度から狙いに戻る砲に見せる。ROCKING では、止まらない
	float SwingDeg()
	{
		float sinceMs = NoteLoadedAt() - SWING_START_MS;
		if (m_sKind == "SWING")
			sinceMs = Math.Min(sinceMs, SWING_END_MS - SWING_START_MS);

		return Math.Max(sinceMs, 0) * SWING_DEG_PER_MS;
	}

	//------------------------------------------------------------------------------------------------
	//! \return 弾が入ってからの時間。入っていなければ 0
	protected float NoteLoadedAt()
	{
		if (!m_bChanged || CannonAmmo() == 0)
			return 0;

		float nowMs = GetGame().GetWorld().GetWorldTime();
		if (m_fLoadedAtMs < 0)
			m_fLoadedAtMs = nowMs;

		return nowMs - m_fLoadedAtMs;
	}

	//------------------------------------------------------------------------------------------------
	//! 書き換えたクラスが、目標を保つかを答えるたびに呼ぶ。空の機関砲についての答えだけを数える
	void NoteAnswer(BaseWeaponComponent weapon, bool keep)
	{
		if (m_iEmptyAtMs < 0 || weapon != m_Cannon)
			return;

		if (keep)
			m_iKept++;
		else
			m_iRefused++;
	}

	//------------------------------------------------------------------------------------------------
	//! 撃ち方を選ぶたびに呼ぶ。空の砲で撃とうとしたかと、装填の後に撃てるようになったかを数える
	void NoteFireTree(SCR_AICombatComponent combat, bool fires)
	{
		if (m_iEmptyAtMs < 0 || m_iClockMs - m_iEmptyAtMs < SETTLE_MS || !m_Gunner || combat != GetCombat())
			return;

		if (CannonAmmo() > 0)
		{
			float sinceMs = NoteLoadedAt();
			if (m_sKind == "SPARE" && combat.SKM_IsWaitingForReload())
				m_iNeedlessWaits++;

			if (!fires)
				return;

			if (m_fLoadedAtMs >= 0 && m_fTreeAfterMs < 0)
				m_fTreeAfterMs = sinceMs;

			m_iFiredAfter++;
			if (m_bRefilled)
			{
				m_bRefilled = false;
				EmptyGuns();
			}
		}
		else if (fires)
			m_iTriedEmpty++;
		else
			m_iWaited++;
	}

	//------------------------------------------------------------------------------------------------
	bool IsMovingSeat(SCR_AICombatComponent combat)
	{
		return m_sKind == "MOVED" && m_bChanged && m_Gunner && combat == GetCombat() && m_Gunner.GetCompartmentAccessComponent().GetCompartment() != FindTurret(m_Spare);
	}

	//------------------------------------------------------------------------------------------------
	bool IsRefilled(SCR_AICombatComponent combat)
	{
		return m_bRefilled && m_Gunner && combat == GetCombat();
	}

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		string kind = m_sName;
		kind.Replace("RELOAD_", "");
		m_sKind = kind;
		m_bSavedVehicle = SKM_Settings.Get().m_bVehicle;
		SKM_Settings.Get().m_bVehicle = m_sKind != "OFF";

		vector from, to;
		if (!FindOpenPair(GetSite(), from, to))
		{
			Fail("no open place");
			return;
		}

		ResourceName targetPrefab = TARGET_ARMORED;
		if (m_sKind == "LIGHT")
			targetPrefab = TARGET_LIGHT;

		m_Shooter = SpawnTowards(SHOOTER, from, to);
		m_Target = SpawnTowards(targetPrefab, to, from);
		// 本体の機関砲の車両には、砲塔の席が1つしかない。別の銃座へ移すときは、隣の車両を使う
		if (NeedsSpare())
			m_Spare = SpawnTowards(SHOOTER, SparePlace(from, to), to);

		if (!m_Shooter || !m_Target || (NeedsSpare() && !m_Spare))
		{
			Fail("no vehicle");
			return;
		}

		// 弾を空にする前に、壊れないように。中の兵士も撃たせない
		m_Target.GetDamageManager().EnableDamageHandling(false);
		m_Queue.CallLater(SeatCrews, 1000, false);
	}

	//------------------------------------------------------------------------------------------------
	override void Cleanup()
	{
		SKM_Settings.Get().m_bVehicle = m_bSavedVehicle;
		super.Cleanup();
	}

	//------------------------------------------------------------------------------------------------
	protected Vehicle SpawnTowards(ResourceName prefab, vector at, vector towards)
	{
		Vehicle vehicle = Vehicle.Cast(SpawnAt(prefab, at + Vector(0, 0.5, 0)));
		if (vehicle)
			vehicle.SetYawPitchRoll(Vector(vector.Direction(at, towards).ToYaw(), 0, 0));

		return vehicle;
	}

	//------------------------------------------------------------------------------------------------
	//! 地形と物に遮られずに見通せる、2つの場所を探す
	protected bool FindOpenPair(vector site, out vector from, out vector to)
	{
		for (int ring = 0; ring < 10; ring++)
		{
			for (int turn = 0; turn < 8; turn++)
			{
				from = OnGround(site + Vector(turn * 45 + 10, 0, 0).AnglesToVector() * (ring * 60));
				if (!IsOnLand(from))
					continue;

				for (int way = 0; way < 12; way++)
				{
					to = OnGround(from + Vector(way * 30 + 7, 0, 0).AnglesToVector() * DISTANCE_M);
					if (!IsOnLand(to) || !IsRoomy(from) || !IsRoomy(to) || !IsOpen(from, to))
						continue;

					vector spare = SparePlace(from, to);
					if (!NeedsSpare() || (IsOnLand(spare) && IsRoomy(spare)))
						return true;
				}
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool NeedsSpare()
	{
		return m_sKind == "MOVED" || m_sKind == "BOARD";
	}

	//------------------------------------------------------------------------------------------------
	protected vector SparePlace(vector from, vector to)
	{
		return OnGround(from + vector.Direction(from, to).Perpend().Normalized() * SPARE_M);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsRoomy(vector pos)
	{
		TraceSphere trace = new TraceSphere();
		trace.Radius = 3;
		trace.Start = pos + Vector(0, 8, 0);
		trace.End = pos + Vector(0, 4, 0);
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		return GetGame().GetWorld().TraceMove(trace, null) >= 1;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsOpen(vector from, vector to)
	{
		TraceSphere trace = new TraceSphere();
		trace.Radius = 0.8;
		trace.Start = from + Vector(0, EYE_M, 0);
		trace.End = to + Vector(0, EYE_M, 0);
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		return GetGame().GetWorld().TraceMove(trace, null) >= 1;
	}

	//------------------------------------------------------------------------------------------------
	protected void SeatCrews()
	{
		// 空の車両は、敵とみられない。運転手だけを乗せて、撃ち返させない
		if (!SeatOne(m_Target, false, CREW_USSR, m_TargetCrew) || !SeatOne(m_Shooter, false, CREW_US, m_ShooterCrew) || !SeatOne(m_Shooter, true, CREW_US, m_ShooterCrew))
		{
			Fail("cannot seat the crews");
			return;
		}

		m_Queue.CallLater(Step, STEP_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	//! \param gunner 運転席ではなく、機関砲のある砲塔に座らせる
	protected bool SeatOne(notnull Vehicle vehicle, bool gunner, ResourceName prefab, inout AIGroup crew)
	{
		array<BaseCompartmentSlot> slots = {};
		BaseCompartmentManagerComponent.Cast(vehicle.FindComponent(BaseCompartmentManagerComponent)).GetCompartments(slots);
		foreach (BaseCompartmentSlot slot : slots)
		{
			TurretControllerComponent turret;
			if (gunner && TurretCompartmentSlot.Cast(slot))
				turret = TurretControllerComponent.Cast(slot.GetController());

			bool wanted = PilotCompartmentSlot.Cast(slot) && !gunner;
			if (turret && FindCannon(turret))
				wanted = true;

			if (!wanted)
				continue;

			IEntity body = slot.SpawnCharacterInCompartment(prefab, crew);
			if (!body)
				return false;

			m_aSpawned.Insert(body);
			if (vehicle == m_Target)
			{
				// 弾は、壊れない車両も貫通する。運転手が倒れると、車両は敵でなくなり、本体が目標から外す
				m_Driver = ChimeraCharacter.Cast(body);
				m_Driver.GetDamageManager().EnableDamageHandling(false);
			}

			if (gunner)
			{
				m_Gunner = ChimeraCharacter.Cast(body);
				m_Turret = turret;
			}

			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected BaseWeaponComponent FindCannon(notnull TurretControllerComponent turret)
	{
		array<BaseWeaponComponent> weapons = {};
		if (turret.GetWeaponManager())
			turret.GetWeaponManager().GetWeapons(weapons);

		foreach (BaseWeaponComponent weapon : weapons)
		{
			if (weapon.GetWeaponType() == EWeaponType.WT_AUTOCANNON)
				return weapon;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected void Step()
	{
		m_iClockMs += STEP_MS;
		if (!m_Gunner || !m_Shooter || !m_Target)
		{
			Fail("crew or vehicle lost");
			return;
		}

		KeepAwake(SCR_AIGroup.Cast(m_ShooterCrew));
		KeepAwake(SCR_AIGroup.Cast(m_TargetCrew));
		if (m_iEmptyAtMs < 0)
			WaitUntilAimed();
		else
			Check(m_iClockMs - m_iEmptyAtMs);
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_AICombatComponent GetCombat()
	{
		return SCR_AICombatComponent.Cast(m_Gunner.FindComponent(SCR_AICombatComponent));
	}

	//------------------------------------------------------------------------------------------------
	protected bool HoldsTarget()
	{
		return GetCombat().GetCurrentTarget() != null;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsAttacking()
	{
		SCR_ChimeraAIAgent agent = SCR_ChimeraAIAgent.Cast(GetCombat().GetAiAgent());
		return agent && SCR_AIAttackBehavior.Cast(agent.m_UtilityComponent.GetCurrentAction());
	}

	//------------------------------------------------------------------------------------------------
	protected void WaitUntilAimed()
	{
		if (m_iClockMs > AIM_WAIT_MS)
		{
			Fail("gunner never aimed the cannon");
			return;
		}

		BaseWeaponComponent weapon;
		int muzzle;
		GetCombat().GetSelectedWeapon(weapon, muzzle);
		BaseTarget target = GetCombat().GetCurrentTarget();
		if (!target || target.GetTargetEntity() != m_Target || !weapon || weapon.GetWeaponType() != EWeaponType.WT_AUTOCANNON || !IsAttacking())
			return;

		m_Cannon = weapon;
		RemoveSpares();
		if (m_sKind == "SPARE")
			AddSpare();

		// 機関砲の弾は2種類で、同じ砲塔に機関銃もある。1つでも残すと、本体は、目標を捨てずに、そちらに替える。
		// KEEP では、機関銃の弾を残して、そちらに替えないのも見る
		EmptyGuns();
		if (CannonAmmo() > 0 || (m_sKind == "SPARE") != (CountSpares() > 0))
		{
			Fail(string.Format("wrong ammo: loaded=%1, spares=%2", CannonAmmo(), CountSpares()));
			return;
		}

		m_iEmptyAtMs = m_iClockMs;
		SKMT_Log.Line(string.Format("RELOADEMPTY,%1,t=%2,type=%3,spares=%4", m_sName, m_iClockMs, typename.EnumToString(EAIUnitType, target.GetUnitType()), CountSpares()));
	}

	//------------------------------------------------------------------------------------------------
	protected void EmptyGuns()
	{
		array<BaseWeaponComponent> weapons = {};
		m_Turret.GetWeaponManager().GetWeapons(weapons);
		foreach (BaseWeaponComponent weapon : weapons)
		{
			if (m_sKind == "KEEP" && weapon.GetWeaponType() != EWeaponType.WT_AUTOCANNON)
				continue;

			array<BaseMuzzleComponent> muzzles = {};
			weapon.GetMuzzlesList(muzzles);
			foreach (BaseMuzzleComponent muzzle : muzzles)
			{
				if (muzzle.GetMagazine())
					muzzle.GetMagazine().SetAmmoCount(0);

				for (int barrel = 0; barrel < muzzle.GetBarrelsCount(); barrel++)
				{
					muzzle.ClearChamber(barrel);
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected int CannonAmmo()
	{
		array<BaseMuzzleComponent> muzzles = {};
		m_Cannon.GetMuzzlesList(muzzles);
		int ammo;
		foreach (BaseMuzzleComponent muzzle : muzzles)
		{
			ammo += muzzle.GetAmmoCount();
		}

		return ammo;
	}

	//------------------------------------------------------------------------------------------------
	protected ResourceName CannonMagazine()
	{
		array<BaseMuzzleComponent> muzzles = {};
		m_Cannon.GetMuzzlesList(muzzles);
		return muzzles[0].GetDefaultMagazineOrProjectileName();
	}

	//------------------------------------------------------------------------------------------------
	protected void GetSpares(notnull array<IEntity> spares)
	{
		array<InventoryStorageManagerComponent> managers = {m_Turret.GetInventoryManager(), InventoryStorageManagerComponent.Cast(m_Shooter.FindComponent(InventoryStorageManagerComponent))};
		foreach (InventoryStorageManagerComponent manager : managers)
		{
			if (!manager)
				continue;

			array<IEntity> items = {};
			manager.GetItems(items);
			foreach (IEntity item : items)
			{
				BaseMagazineComponent magazine = BaseMagazineComponent.Cast(item.FindComponent(BaseMagazineComponent));
				if (magazine && !magazine.IsUsed() && !spares.Contains(item))
					spares.Insert(item);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected int CountSpares()
	{
		array<IEntity> spares = {};
		GetSpares(spares);
		return spares.Count();
	}

	//------------------------------------------------------------------------------------------------
	protected void RemoveSpares()
	{
		array<IEntity> spares = {};
		GetSpares(spares);
		foreach (IEntity spare : spares)
		{
			SCR_EntityHelper.DeleteEntityAndChildren(spare);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void AddSpare()
	{
		InventoryStorageManagerComponent manager = m_Turret.GetInventoryManager();
		if (!manager)
			manager = InventoryStorageManagerComponent.Cast(m_Shooter.FindComponent(InventoryStorageManagerComponent));

		if (manager)
			manager.TrySpawnPrefabToStorage(CannonMagazine());
	}

	//------------------------------------------------------------------------------------------------
	protected void Check(int emptyMs)
	{
		if (emptyMs < SETTLE_MS)
			return;

		if (HoldsTarget())
			m_iHeld++;
		else
			m_iLost++;

		if (!IsAttacking())
			m_iNotAttacking++;

		if (m_sKind == "KEEP")
			CheckKeep(emptyMs);
		else if (m_sKind == "REFILL")
			CheckRefill(emptyMs);
		else if (m_sKind == "DRY")
			CheckDry(emptyMs);
		else if (m_sKind == "AGAIN")
			CheckAgain(emptyMs);
		else if (m_sKind == "STAY")
			CheckStay(emptyMs);
		else if (m_sKind == "HIDDEN")
			CheckHidden(emptyMs);
		else if (PretendsSwing())
			CheckSwing(emptyMs);
		else if (m_sKind == "TILT")
			CheckTilt(emptyMs);
		else if (m_sKind == "SPARE")
			CheckSpare(emptyMs);
		else if (m_sKind == "KILLED" || m_sKind == "EMPTIED" || m_sKind == "LEFT" || m_sKind == "MOVED" || m_sKind == "ORDER" || m_sKind == "BOARD" || m_sKind == "HEAL")
			CheckReleased(emptyMs);
		else if (emptyMs >= WATCH_MS)
			CheckNever();
	}

	//------------------------------------------------------------------------------------------------
	protected void Report(bool ok, string reason)
	{
		SKMT_Log.Line(string.Format("RELOAD,%1,kept=%2,refused=%3,held=%4,lost=%5,notAttacking=%6", m_sName, m_iKept, m_iRefused, m_iHeld, m_iLost, m_iNotAttacking) + string.Format(",triedEmpty=%1,waited=%2,firedAfter=%3,wrongAim=%4,shotAfterMs=%5,treeAfterMs=%6", m_iTriedEmpty, m_iWaited, m_iFiredAfter, m_iWrongAim, m_iShotAfterMs, m_fTreeAfterMs));
		if (ok)
			Finish();
		else
			Fail(reason);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckKeep(int emptyMs)
	{
		if (m_iLost > 0 || m_iNotAttacking > 0)
		{
			Report(false, "gave up the target");
			return;
		}

		if (!m_bChanged && !AimsCannonAtTarget())
			m_iWrongAim++;

		if (m_bChanged && m_iShotAfterMs < 0 && CannonAmmo() < m_iLoadedAmmo)
			m_iShotAfterMs = emptyMs - KEEP_MS;

		if (!m_bChanged && emptyMs >= KEEP_MS)
		{
			m_bChanged = true;
			string wrong = GetCombat().SKMT_ProbeWaiting();
			if (wrong != string.Empty)
			{
				Report(false, wrong);
				return;
			}

			// 上の確かめで足された答えを、装填の後の答えに数えない
			m_iKeptAfter = m_iKept;
			m_iRefusedAfter = m_iRefused;

			if (!LoadFresh())
				Report(false, "cannot reload");

			m_iLoadedAmmo = CannonAmmo();
		}
		else if (m_bChanged && emptyMs >= KEEP_MS + WATCH_MS)
		{
			// 装填の間に撃とうとし続けると、弾が入った瞬間に、狙いが戻る前に撃つ
			if (m_iTriedEmpty > 0 || m_iWaited == 0 || m_iFiredAfter == 0)
			{
				Report(false, "tried to fire while empty, or not after the reload");
				return;
			}

			if (m_iWrongAim > 0 || m_iShotAfterMs < 0)
			{
				Report(false, "changed the weapon or the target, or never shot after the reload");
				return;
			}

			// 装填が済んだ後も延ばし続けると、本体が、ほかの敵に替えられない
			Report(m_iKeptAfter > 0 && m_iKept <= m_iKeptAfter + 1 && m_iRefused - m_iRefusedAfter >= MIN_REFUSED, "still held after the reload");
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 砲が狙いに戻るまで、撃とうとしない。止まらない砲では、時間で切り上げる
	protected void CheckSwing(int emptyMs)
	{
		if (m_iLost > 0 || m_iTriedEmpty > 0)
		{
			Report(false, "gave up the target, or tried to fire while empty");
			return;
		}

		if (!m_bChanged && emptyMs >= WATCH_MS)
		{
			m_bChanged = true;
			if (!LoadFresh())
				Report(false, "cannot reload");
		}
		else if (emptyMs >= WATCH_MS * 2)
		{
			float from = SWING_END_MS;
			float to = SWING_LIMIT_MS;
			if (m_sKind == "ROCKING")
			{
				from = SWING_LIMIT_MS;
				to = SWING_LIMIT_MS + SWING_SLACK_MS;
			}

			Report(m_fTreeAfterMs >= from && m_fTreeAfterMs < to, "did not wait until the gun came back");
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 車体だけを傾ける。砲は同じ敵を狙い続けるので、車体に対する角度は、傾けた分だけ、逆に変わる
	protected void CheckTilt(int emptyMs)
	{
		if (m_iLost > 0)
		{
			Report(false, "gave up the target");
			return;
		}

		if (!m_bChanged && emptyMs >= WATCH_MS)
		{
			m_bChanged = true;
			m_fLevelGunDeg = GetCombat().SKMT_GetElevation();
			m_fLevelBodyDeg = BodyDeg();
			m_Shooter.GetPhysics().ChangeSimulationState(SimulationState.COLLISION);
			vector angles = m_Shooter.GetYawPitchRoll();
			angles[1] = angles[1] + TILT_DEG;
			m_Shooter.SetOrigin(m_Shooter.GetOrigin() + Vector(0, 0.5, 0));
			m_Shooter.SetYawPitchRoll(angles);
			m_Shooter.Update();
		}
		else if (emptyMs >= WATCH_MS * 2)
		{
			float gun = GetCombat().SKMT_GetElevation() - m_fLevelGunDeg;
			float body = BodyDeg() - m_fLevelBodyDeg;
			SKMT_Log.Line(string.Format("RELOADTILT,body=%1,gun=%2", body, gun));
			Report(Math.AbsFloat(body) > TILT_DEG / 2 && Math.AbsFloat(gun + body) < TILT_NEAR_DEG, "the gun angle does not follow the gun");
		}
	}

	//------------------------------------------------------------------------------------------------
	protected float BodyDeg()
	{
		return Math.Asin(m_Shooter.GetTransformAxis(2)[1]) * Math.RAD2DEG;
	}

	//------------------------------------------------------------------------------------------------
	//! 保たなかった砲には、弾が入った後も、砲が戻るのを待たせない。撃つまでの時間では見ない。本体にも、撃てるようになるまでの間がある
	protected void CheckSpare(int emptyMs)
	{
		if (!m_bChanged && emptyMs >= WATCH_MS)
		{
			m_bChanged = true;
			RefillCannon();
		}
		else if (emptyMs >= WATCH_MS * 2)
			Report(m_iKept == 0 && m_iRefused > 0 && m_iFiredAfter > 0 && m_iNeedlessWaits == 0, "held, never asked, or made to wait after the reload");
	}

	//------------------------------------------------------------------------------------------------
	protected bool AimsCannonAtTarget()
	{
		BaseWeaponComponent weapon;
		int muzzle;
		GetCombat().GetSelectedWeapon(weapon, muzzle);
		BaseTarget target = GetCombat().GetCurrentTarget();
		return weapon == m_Cannon && target && target.GetTargetEntity() == m_Target;
	}

	//------------------------------------------------------------------------------------------------
	//! 自動装填と同じ形で、新しい弾倉に替える
	protected bool LoadFresh()
	{
		IEntity magazine = SpawnAt(CannonMagazine(), m_Shooter.GetOrigin() + Vector(0, 5, 0));
		return magazine && m_Turret.DoReloadWeaponWith(magazine);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckDry(int emptyMs)
	{
		if (emptyMs <= DRY_KEEP_MS && m_iLost > 0)
			Report(false, "gave up too early");
		else if (emptyMs == DRY_GIVEN_UP_MS)
		{
			m_iKeptAfter = m_iKept;
			if (HoldsTarget() || GetCombat().SKM_IsWaitingForReload())
				Report(false, "never gave up an empty gun");
		}
		else if (emptyMs >= DRY_END_MS)
			Report(m_iKeptAfter > 0 && m_iKept == m_iKeptAfter, "held again without a reload");
	}

	//------------------------------------------------------------------------------------------------
	//! 残弾のある間に、一度も見直されなかった装填。10秒で弾倉が替わり、また空になる
	protected void CheckAgain(int emptyMs)
	{
		if (m_iLost > 0)
		{
			Report(false, "counted two reloads as one");
			return;
		}

		if (!m_bChanged && emptyMs >= KEEP_MS)
		{
			m_bChanged = true;
			if (!LoadFresh())
			{
				Report(false, "cannot reload");
				return;
			}

			EmptyGuns();
			m_iKeptAfter = m_iKept;
		}
		else if (emptyMs >= KEEP_MS * 2)
			Report(m_iKeptAfter > 0 && m_iKept > m_iKeptAfter && CannonAmmo() == 0, "not held through both reloads");
	}

	//------------------------------------------------------------------------------------------------
	//! 弾倉の実体を替えずに、弾だけが戻る砲。本体が残弾を見る前に撃っても、次の装填として数え直すのを見る
	protected void CheckRefill(int emptyMs)
	{
		if (m_iLost > 0)
		{
			Report(false, "counted two reloads as one");
			return;
		}

		if (!m_bChanged && emptyMs >= KEEP_MS)
		{
			m_bChanged = true;
			m_iKeptAfter = m_iKept;
			m_bRefilled = true;
			RefillCannon();
		}
		else if (emptyMs >= KEEP_MS * 2)
			Report(!m_bRefilled && m_iKeptAfter > 0 && m_iKept > m_iKeptAfter && CannonAmmo() == 0, "not held through both reloads");
	}

	//------------------------------------------------------------------------------------------------
	protected void RefillCannon()
	{
		array<BaseMuzzleComponent> muzzles = {};
		m_Cannon.GetMuzzlesList(muzzles);
		foreach (BaseMuzzleComponent muzzle : muzzles)
		{
			if (muzzle.GetMagazine())
				muzzle.GetMagazine().SetAmmoCount(muzzle.GetMagazine().GetMaxAmmoCount());
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 急がない手当てと、銃座に戻る行動が積まれていても、保ち続ける
	protected void CheckStay(int emptyMs)
	{
		if (m_iLost > 0)
		{
			Report(false, "let go for an action that can wait");
			return;
		}

		if (!m_bChanged && emptyMs >= WATCH_MS)
		{
			m_bChanged = true;
			m_iKeptAfter = m_iKept;
			if (!AddOrder())
				Report(false, "cannot make the change");
		}
		else if (emptyMs >= WATCH_MS * 2)
			Report(m_iKeptAfter > 0 && m_iKept > m_iKeptAfter, "not held after the change");
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckReleased(int emptyMs)
	{
		int watchAfterMs = WATCH_MS;
		if (m_sKind == "ORDER" || m_sKind == "BOARD")
			watchAfterMs = ORDER_WATCH_MS;

		if (!m_bChanged && emptyMs >= WATCH_MS)
		{
			if (m_iKept == 0 || m_iLost > 0)
			{
				Report(false, "not held before the change");
				return;
			}

			m_bChanged = true;
			if (!Change())
				Report(false, "cannot make the change");
		}
		else if (emptyMs == WATCH_MS + SETTLE_MS)
			m_iKeptAfter = m_iKept;
		else if (emptyMs >= WATCH_MS + watchAfterMs)
			Report(m_iKept == m_iKeptAfter && HasLetGo() && !GetCombat().SKM_IsWaitingForReload(), "still held after the change");
	}

	//------------------------------------------------------------------------------------------------
	protected bool Change()
	{
		CompartmentAccessComponent access = m_Gunner.GetCompartmentAccessComponent();
		if (m_sKind == "LEFT")
			return access.GetOutVehicle(EGetOutType.TELEPORT, -1, ECloseDoorAfterActions.INVALID, false);

		if (m_sKind == "ORDER" || m_sKind == "BOARD" || m_sKind == "HEAL")
			return AddOrder();

		if (m_sKind == "MOVED")
		{
			BaseCompartmentSlot other = FindTurret(m_Spare);
			return other && access.GetInVehicle(other.GetOwner(), other, true, -1, ECloseDoorAfterActions.INVALID, false);
		}

		if (m_sKind == "EMPTIED")
		{
			SCR_EntityHelper.DeleteEntityAndChildren(m_Driver);
			return true;
		}

		m_Target.GetDamageManager().EnableDamageHandling(true);
		m_Target.GetDamageManager().SetHealthScaled(0);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 乗り降りのウェイポイントが兵士に積む行動 (SCR_AIGoalReaction_GetOutVehicle、_GetInVehicle) と、衛生兵が出血したときに
	//! 積まれる行動を、同じ優先度で積む
	protected bool AddOrder()
	{
		AIControlComponent control = AIControlComponent.Cast(m_Gunner.FindComponent(AIControlComponent));
		SCR_ChimeraAIAgent agent = SCR_ChimeraAIAgent.Cast(control.GetControlAIAgent());
		if (!agent)
			return false;

		SCR_AIUtilityComponent utility = agent.m_UtilityComponent;
		if (m_sKind == "ORDER")
			utility.AddAction(new SCR_AIGetOutVehicle(utility, null, m_Shooter));
		else if (m_sKind == "BOARD")
		{
			// 本体のウェイポイントと同じに、先に分隊へ登録する。登録がないと、本体の Behavior Tree が、例外で止まる
			SCR_AIVehicleUsageComponent usage = SCR_AIVehicleUsageComponent.Cast(m_Spare.FindComponent(SCR_AIVehicleUsageComponent));
			if (!usage)
				return false;

			SCR_AIGroup.Cast(m_ShooterCrew).GetGroupUtilityComponent().AddUsableVehicle(usage);
			BaseCompartmentSlot seat = FindTurret(m_Spare);
			seat.SetReserved(m_Gunner);
			utility.AddAction(new SCR_AIGetInVehicle(utility, null, m_Spare, seat, EAICompartmentType.Turret));
		}
		else
		{
			// 本体が、自分の手当てを急ぐのは、気絶まで30秒を切ってから。出血だけでは10分ほどあるので、血を減らしておく
			SCR_CharacterDamageManagerComponent damage = SCR_CharacterDamageManagerComponent.Cast(m_Gunner.GetDamageManager());
			damage.AddParticularBleeding("Chest", ECharacterDamageState.WOUNDED, 0.9);
			SCR_CharacterBloodHitZone blood = damage.GetBloodHitZone();
			if (m_sKind == "HEAL")
				blood.SetHealth(blood.GetHealth() - blood.GetTotalBleedingAmount() * (agent.m_InfoComponent.GetBleedTimeToUnconscious() - BLEED_S));

			// 出血していないときの -1 も、本体は、急ぐ手当てとみる
			float bleedS = agent.m_InfoComponent.GetBleedTimeToUnconscious();
			SKMT_Log.Line(string.Format("RELOADBLEED,%1,bleedS=%2", m_sName, bleedS));
			if (bleedS <= 0 || (m_sKind == "HEAL") != (bleedS < URGENT_BLEED_S))
				return false;

			utility.AddAction(new SCR_AIHealBehavior(utility, null, m_Gunner, true));
			// 本体が、銃座から降ろした兵士を戻すときの優先度
			if (m_sKind == "STAY")
				utility.AddAction(new SCR_AIGetInVehicle(utility, null, m_Shooter, FindTurret(m_Shooter), EAICompartmentType.Turret, SCR_AIActionBase.PRIORITY_BEHAVIOR_DISMOUNT_TURRET_GET_IN));
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected BaseCompartmentSlot FindTurret(notnull Vehicle vehicle)
	{
		array<BaseCompartmentSlot> slots = {};
		BaseCompartmentManagerComponent.Cast(vehicle.FindComponent(BaseCompartmentManagerComponent)).GetCompartments(slots);
		foreach (BaseCompartmentSlot slot : slots)
		{
			if (TurretCompartmentSlot.Cast(slot))
				return slot;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! 移った先の砲には弾があるので、目標は持ったままでよい。空の砲を選んだままでないことを見る
	protected bool HasLetGo()
	{
		if (m_sKind == "ORDER")
			return !m_Gunner.IsInVehicle();

		if (m_sKind == "BOARD")
			return m_Gunner.GetCompartmentAccessComponent().GetCompartment() != FindTurret(m_Shooter);

		if (m_sKind != "MOVED")
			return !HoldsTarget();

		BaseWeaponComponent weapon;
		int muzzle;
		GetCombat().GetSelectedWeapon(weapon, muzzle);
		return weapon != m_Cannon && m_Gunner.IsInVehicle();
	}

	//------------------------------------------------------------------------------------------------
	//! 目標を保っている間に、敵を、見えない遠くへ移し、少したってから、さらに動かす。最後に見た位置だけを覚えるのを見る
	protected void CheckHidden(int emptyMs)
	{
		if (m_iLost > 0)
		{
			Report(false, "not held while hidden");
			return;
		}

		if (!m_bChanged && emptyMs >= SETTLE_MS * 2)
		{
			m_bChanged = true;
			m_vSeenAt = m_Target.GetOrigin();
			m_vHiddenAt = FindFarPlace();
			if (m_vHiddenAt == vector.Zero)
				Report(false, "no far place");
			else
				MoveTarget(m_vHiddenAt);
		}
		else if (!m_bMovedAgain && emptyMs >= SETTLE_MS * 4)
		{
			m_bMovedAgain = true;
			MoveTarget(m_vHiddenAt + Vector(HIDDEN_MOVE_M, 0, 0));
		}
		else if (emptyMs >= KEEP_MS)
		{
			vector remembered = GetCombat().GetTargetDestinationPos();
			SKMT_Log.Line(string.Format("RELOADHIDDEN,remembered=%1,seenAt=%2,now=%3", remembered, m_vSeenAt, m_Target.GetOrigin()));
			Report(m_iKept > 0 && vector.DistanceXZ(remembered, m_vSeenAt) < HIDDEN_NEAR_M, "remembers where the enemy went unseen");
		}
	}

	//------------------------------------------------------------------------------------------------
	protected vector FindFarPlace()
	{
		for (int turn = 0; turn < 24; turn++)
		{
			vector place = OnGround(m_Shooter.GetOrigin() + Vector(turn * 15, 0, 0).AnglesToVector() * FAR_M);
			if (IsOnLand(place) && IsOnLand(OnGround(place + Vector(HIDDEN_MOVE_M, 0, 0))))
				return place;
		}

		return vector.Zero;
	}

	//------------------------------------------------------------------------------------------------
	protected void MoveTarget(vector place)
	{
		m_Target.SetOrigin(OnGround(place) + Vector(0, 0.5, 0));
		m_Target.Update();
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckNever()
	{
		if (m_sKind == "OFF")
			Report(m_iKept == 0 && m_iRefused == 0 && m_iHeld == 0, "kept the target with the feature off");
		else
			Report(m_iKept == 0 && m_iRefused > 0, "held, or never asked");
	}
}
