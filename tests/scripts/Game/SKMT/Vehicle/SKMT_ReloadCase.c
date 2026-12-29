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
	protected static const float FAR_M = 1200;
	protected static const float HIDDEN_MOVE_M = 80;
	protected static const float HIDDEN_NEAR_M = 20;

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

	//------------------------------------------------------------------------------------------------
	bool PretendsSingleShot()
	{
		return m_sKind != "BELT";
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
			if (fires)
				m_iFiredAfter++;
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
		if (m_sKind == "MOVED")
			m_Spare = SpawnTowards(SHOOTER, OnGround(from + vector.Direction(from, to).Perpend().Normalized() * SPARE_M), to);

		if (!m_Shooter || !m_Target || (m_sKind == "MOVED" && !m_Spare))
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
					if (IsOnLand(to) && IsRoomy(from) && IsRoomy(to) && IsOpen(from, to))
						return true;
				}
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected vector OnGround(vector pos)
	{
		pos[1] = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
		return pos;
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

		// 機関砲の弾は2種類で、同じ砲塔に機関銃もある。1つでも残すと、本体は、目標を捨てずに、そちらに替える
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
		else if (m_sKind == "DRY")
			CheckDry(emptyMs);
		else if (m_sKind == "AGAIN")
			CheckAgain(emptyMs);
		else if (m_sKind == "HIDDEN")
			CheckHidden(emptyMs);
		else if (m_sKind == "KILLED" || m_sKind == "EMPTIED" || m_sKind == "LEFT" || m_sKind == "MOVED" || m_sKind == "ORDER")
			CheckReleased(emptyMs);
		else if (emptyMs >= WATCH_MS)
			CheckNever();
	}

	//------------------------------------------------------------------------------------------------
	protected void Report(bool ok, string reason)
	{
		SKMT_Log.Line(string.Format("RELOAD,%1,kept=%2,refused=%3,held=%4,lost=%5,notAttacking=%6", m_sName, m_iKept, m_iRefused, m_iHeld, m_iLost, m_iNotAttacking) + string.Format(",triedEmpty=%1,waited=%2,firedAfter=%3", m_iTriedEmpty, m_iWaited, m_iFiredAfter));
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

		if (!m_bChanged && emptyMs >= KEEP_MS)
		{
			m_bChanged = true;
			m_iKeptAfter = m_iKept;
			m_iRefusedAfter = m_iRefused;
			if (!LoadFresh())
				Report(false, "cannot reload");
		}
		else if (m_bChanged && emptyMs >= KEEP_MS + WATCH_MS)
		{
			// 装填の間に撃とうとし続けると、弾が入った瞬間に、狙いが戻る前に撃つ
			if (m_iTriedEmpty > 0 || m_iWaited == 0 || m_iFiredAfter == 0)
			{
				Report(false, "tried to fire while empty, or not after the reload");
				return;
			}

			// 装填が済んだ後も延ばし続けると、本体が、ほかの敵に替えられない
			Report(m_iKeptAfter > 0 && m_iKept <= m_iKeptAfter + 1 && m_iRefused - m_iRefusedAfter >= MIN_REFUSED, "still held after the reload");
		}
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
	protected void CheckReleased(int emptyMs)
	{
		int watchAfterMs = WATCH_MS;
		if (m_sKind == "ORDER")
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

		if (m_sKind == "ORDER")
			return OrderOut();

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
	//! 降車のウェイポイントが兵士に積む行動 (SCR_AIGoalReaction_GetOutVehicle) と、同じ優先度で積む
	protected bool OrderOut()
	{
		AIControlComponent control = AIControlComponent.Cast(m_Gunner.FindComponent(AIControlComponent));
		SCR_ChimeraAIAgent agent = SCR_ChimeraAIAgent.Cast(control.GetControlAIAgent());
		if (!agent)
			return false;

		agent.m_UtilityComponent.AddAction(new SCR_AIGetOutVehicle(agent.m_UtilityComponent, null, m_Shooter));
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

		if (m_sKind != "MOVED")
			return !HoldsTarget();

		BaseWeaponComponent weapon;
		int muzzle;
		GetCombat().GetSelectedWeapon(weapon, muzzle);
		return weapon != m_Cannon && m_Gunner.IsInVehicle();
	}

	//------------------------------------------------------------------------------------------------
	//! 目標を保っている間に、敵を、見えない遠くへ移し、少したってから、さらに動かす。隠れた時の位置だけを覚えるのを見る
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
			SKMT_Log.Line(string.Format("RELOADHIDDEN,remembered=%1,hiddenAt=%2,now=%3", remembered, m_vHiddenAt, m_Target.GetOrigin()));
			Report(m_iKept > 0 && vector.DistanceXZ(remembered, m_vHiddenAt) < HIDDEN_NEAR_M, "remembers where the enemy went unseen");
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
