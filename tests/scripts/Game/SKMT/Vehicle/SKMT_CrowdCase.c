//! 車両の砲手が、固まっている歩兵を、主砲で撃つか (CROWD_*)。本体に戦車砲がないので、LAV-25 の機関砲を、威力の大きい主砲に見せる
class SKMT_CrowdCase : SKMT_AmmoCase
{
	static const float RANGE_M = 17;
	protected static const int MEN = 5;
	protected static const float GAP_M = 3;
	protected static const float AWAY_M = 60;
	protected static const float NEAR_FRIEND_M = 27;
	protected static const float FAR_FRIEND_M = 48;
	protected static const float RESERVE = 0.25;
	protected static const float MAX_DISTANCE_M = 250;
	protected static const float DISTANCE_SLACK_M = 15;
	protected static const float FRIEND_WALL_BEFORE_M = 4;
	protected static const int MISSES = 3;
	protected static const float MIN_MISS_M = 0.1;
	protected static const float MISS_SLACK_M = 0.01;
	protected static const int HIDDEN_TRIES = 100;
	protected static const float MIN_HIDDEN_MISS = 0.7;
	protected static const float MAX_HIDDEN_MISS = 1.4;
	protected static const float HOLD_AFTER_S = 1;
	protected static const float SETTLE_S = 1.5;
	protected static const int UNSAFE_MS = 10000;
	protected static const float ORDER_TURN_DEG = 30;
	protected static const float ORDER_SLACK_DEG = 10;
	protected static const float ORDER_SIZE_M = 3;
	protected static const int ORDER_SHOTS = 5;
	protected static const float WALL_BEFORE_M = 2;
	protected static const float BUSH_BEFORE_M = 4;
	protected static const float BUSH_GAP_M = 1.5;
	protected static const float LATE_COMER_BEFORE_M = 8;
	protected static const int BUSHES = 8;
	// 足元から胸までは 1.3 m ほど
	protected static const float LOW_M = 0.7;
	protected static const int AIMED_SHOTS = 20;
	// 向きを変えた直後の砲は、2秒ほど上下に大きく揺れる
	protected static const int SWINGING_SHOTS = 3;
	protected static const float SWING_M = 3;
	// 胸を狙わせると、平均は 1.4 m ほど、足元を狙わせると、0.3 m まで
	protected static const float LOW_MEAN_M = 0.7;
	protected static const float MEMORY_S = 10;
	protected static const float LATE_S = 3;
	protected static const int SHOTS_OFF = 20;
	protected static const float OFTEN = 0.9;
	protected static const ResourceName RIFLEMAN_USSR = "{DCB41B3746FDD1BE}Prefabs/Characters/Factions/OPFOR/USSR_Army/Character_USSR_Rifleman.et";
	protected static const ResourceName WALL = "{FD1CE2903D41D4A7}Prefabs/Structures/Walls/Concrete/ConcreteRetainingWall_01/ConcreteRetainingWall_01_8m.et";
	protected static const ResourceName BUSH = "{C98A6C1C2372354E}Prefabs/Vegetation/Bush/b_corylus_avellana_1.et";

	protected vector m_vCrowd;
	protected vector m_vAhead;
	protected vector m_vSide;
	protected ref array<ChimeraCharacter> m_aMen = {};
	protected BaseWeaponComponent m_MachineGun;
	protected int m_iMachineGunLeft;
	protected int m_iMachineGunShots;
	protected int m_iAimedShots;
	protected float m_fHeightSum;
	protected int m_iHiddenLowShots;
	protected int m_iHiddenShots;
	protected bool m_bHidden;
	protected float m_fLastUnseenShotS;
	protected bool m_bLookedAfterShot = true;
	protected int m_iNoLook;
	protected float m_fAimHeight = float.MAX;
	protected float m_fShotHeight = float.MAX;
	protected IEntity m_Passenger;
	protected int m_iCrowdSeenMs = -1;
	protected int m_iMachineGunBefore;
	protected int m_iMisses;
	protected bool m_bMissChanged;
	protected int m_iHeldFrom = -1;
	protected ChimeraCharacter m_Friend;
	protected int m_iPhaseMs = -1;
	protected bool m_bFriendGone;
	protected ref SCR_AISuppressBehavior m_Order;
	protected vector m_vOrdered;
	protected int m_iOrderedShots;
	protected ChimeraCharacter m_LateComer;

	//------------------------------------------------------------------------------------------------
	override protected bool IsFeatureOn()
	{
		return m_sName != "CROWD_OFF";
	}

	//------------------------------------------------------------------------------------------------
	override protected bool NeedsSpare()
	{
		return m_sName == "CROWD_RULES";
	}

	//------------------------------------------------------------------------------------------------
	//! 弾の選び方のケースでだけ使う
	override bool TakeSwitch(notnull SCR_AICombatComponent combat)
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override void Cleanup()
	{
		SKM_CrowdFire.s_bSKMT_FakeMainGun = false;
		SKM_CrowdFire.s_fSKMT_DistanceM = 0;
		SKM_CrowdFire.s_bSKMT_Boarded = false;
		super.Cleanup();
	}

	//------------------------------------------------------------------------------------------------
	// 土台が出す相手の車両は、ここでは使わない。敵が乗っていなければ、狙われない
	override protected void SeatCrews()
	{
		m_vCrowd = m_Target.GetOrigin();
		m_vAhead = vector.Direction(m_Shooter.GetOrigin(), m_vCrowd);
		m_vAhead[1] = 0;
		m_vAhead.Normalize();
		m_vSide = Vector(m_vAhead[2], 0, -m_vAhead[0]);
		MoveVehicle(m_Target, m_Shooter.GetOrigin() - m_vAhead * AWAY_M);
		if (!SeatOne(m_Shooter, false, CREW_US, m_ShooterCrew) || !SeatOne(m_Shooter, true, CREW_US, m_ShooterCrew))
		{
			Fail("cannot seat the crews");
			return;
		}

		for (int i = 0; i < MEN; i++)
		{
			ChimeraCharacter man = SpawnMan(RIFLEMAN_USSR, m_vCrowd + m_vSide * ((i - MEN / 2) * GAP_M));
			if (!man)
			{
				Fail("no enemy soldier");
				return;
			}

			m_aMen.Insert(man);
		}

		SKM_CrowdFire.s_bSKMT_FakeMainGun = true;
		// 腕前によるずれがあると、どこを狙ったのかを、撃った向きから見分けられない
		GetCombat().SetAISkill(EAISkill.CYLON);
		m_Queue.CallLater(Step, STEP_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void MoveVehicle(notnull Vehicle vehicle, vector pos)
	{
		vehicle.SetOrigin(OnGround(pos) + Vector(0, 0.5, 0));
		vehicle.Update();
	}

	//------------------------------------------------------------------------------------------------
	protected ChimeraCharacter SpawnMan(ResourceName prefab, vector pos)
	{
		ChimeraCharacter man = ChimeraCharacter.Cast(SpawnAt(prefab, OnGround(pos)));
		if (!man)
			return null;

		man.GetDamageManager().EnableDamageHandling(false);
		man.GetCharacterController().GetAIControlComponent().DeactivateAI();
		return man;
	}

	//------------------------------------------------------------------------------------------------
	override protected void Watch()
	{
		if (!m_Piercing && (!FindGuns() || !FindMachineGun()))
		{
			Fail("no cannons or machine gun");
			return;
		}

		GetCombat().SetPerceptionFactor(20);
		int explosiveBefore = m_iExplosiveShots;
		int shotsBefore = m_iExplosiveShots + m_iPiercingShots + m_iMachineGunShots;
		CountShots();
		m_iMachineGunShots += TakeShots(m_MachineGun, m_iMachineGunLeft);
		if (m_iClockMs >= WAIT_MS)
			Fail(string.Format("timed out, explosive=%1, piercing=%2, machine gun=%3, seen=%4, hidden=%5", m_iExplosiveShots, m_iPiercingShots, m_iMachineGunShots, CountSeen(), m_iHiddenShots));
		else if (m_sName == "CROWD_RULES")
			WatchRules();
		else if (m_sName == "CROWD_OFF")
			WatchCrowdOff();
		else if (m_sName == "CROWD_UNSAFE")
			WatchUnsafe(m_iExplosiveShots - explosiveBefore);
		else if (m_sName == "CROWD_ORDER" && m_Order)
			WatchOrder(m_iExplosiveShots + m_iPiercingShots + m_iMachineGunShots - shotsBefore);
		else if (m_iPiercingShots > 0)
			Fail("fired piercing shells at infantry");
		else
			WatchFire(m_iExplosiveShots > explosiveBefore);
	}

	//------------------------------------------------------------------------------------------------
	protected bool FindMachineGun()
	{
		m_MachineGun = SKM_AmmoChoice.FindMachineGun(m_Turret);
		if (!m_MachineGun)
			return false;

		m_iMachineGunLeft = m_MachineGun.GetCurrentMagazine().GetAmmoCount();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! 砲手が、この0.5秒の間に見た敵の数
	protected int CountSeen()
	{
		int seen;
		foreach (ChimeraCharacter man : m_aMen)
		{
			BaseTarget target = FindTarget(man);
			if (target && target.GetTargetCategory() == ETargetCategory.ENEMY && target.GetTimeSinceSeen() < 0.5)
				seen++;
		}

		return seen;
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchRules()
	{
		if (CountSeen() < MEN)
			return;

		BaseTarget target = FindTarget(m_aMen[MEN / 2]);
		string wrong;
		// 乗っている兵士の位置は、車両を動かした次のフレームまで、前のまま
		if (!m_Passenger)
		{
			wrong = CheckRules(target);
			if (wrong == string.Empty && !SeatFriend(m_Spare))
				wrong = "cannot seat a friend";
		}
		else if (m_Passenger.GetRootParent() == m_Spare)
		{
			if (!Chooses(target, m_MachineGun, m_Explosive))
				wrong = "holds the main gun for a friend behind armor";

			MoveVehicle(m_Spare, m_Shooter.GetOrigin() - m_vAhead * AWAY_M + m_vSide * AWAY_M);
			if (wrong == string.Empty && !SeatFriend(m_Target))
				wrong = "cannot seat a friend";
		}
		else
		{
			if (!Chooses(target, m_MachineGun, m_MachineGun))
				wrong = "fired the main gun near a friend in a truck";

			MoveVehicle(m_Target, m_Shooter.GetOrigin() - m_vAhead * AWAY_M);
			if (wrong == string.Empty)
				wrong = CheckCount(target);

			if (wrong == string.Empty)
			{
				Finish();
				return;
			}
		}

		if (wrong != string.Empty)
			Fail(wrong);
	}

	//------------------------------------------------------------------------------------------------
	//! 味方の乗った車両を、敵のそばに置く
	protected bool SeatFriend(notnull Vehicle vehicle)
	{
		AIGroup crew;
		if (!SeatOne(vehicle, false, CREW_US, crew))
			return false;

		m_Passenger = m_aSpawned[m_aSpawned.Count() - 1];
		MoveVehicle(vehicle, m_vCrowd + m_vAhead * NEAR_FRIEND_M);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! \return 合わなかった決まり。すべて合えば、空
	protected string CheckRules(notnull BaseTarget target)
	{
		if (!Chooses(target, m_MachineGun, m_Explosive) || !Chooses(target, m_Piercing, m_Explosive))
			return "no main gun against a crowd";

		if (!HandsOverAtOnce(target))
			return "does not look again at once";

		if (!ForgetsWhenBoarded(target))
			return "keeps the choice made for soldiers on foot";

		if (!WaitsForSight(target))
			return "takes the main gun for a hidden enemy before aiming once";

		if (!KeepsMiss(target))
			return "changed how far the gunner misses soldiers out of sight";

		string wrong = CheckReserve(target);
		if (wrong == string.Empty)
			wrong = CheckFriends(target);

		if (wrong == string.Empty)
			wrong = CheckDistance(target);

		if (wrong == string.Empty)
			wrong = CheckSuppression();

		if (wrong == string.Empty)
			wrong = CheckWall(target);

		if (wrong != string.Empty)
			return wrong;

		SKM_CrowdFire.s_bSKMT_FakeMainGun = false;
		bool isMainGun = SKM_CrowdFire.IsMainGun(m_Explosive) || !Chooses(target, m_MachineGun, m_MachineGun);
		float range = SKM_ShellPower.OfMagazine(m_Explosive.GetCurrentMagazine()).GetBlastRange();
		float piercingRange = SKM_ShellPower.OfMagazine(m_Piercing.GetCurrentMagazine()).GetBlastRange();
		SKM_CrowdFire.s_bSKMT_FakeMainGun = true;
		SKMT_Log.Line(string.Format("CROWD,%1,range=%2,piercing=%3", m_sName, range, piercingRange));
		if (isMainGun)
			return "takes an automatic cannon for a main gun";

		if (range < 1 || range > RANGE_M || piercingRange != 0)
			return "cannot read how far the fragments reach";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	protected bool Chooses(notnull BaseTarget target, notnull BaseWeaponComponent plain, notnull BaseWeaponComponent expected)
	{
		BaseWeaponComponent better = Ask(m_Gunner, target, plain);
		if (!better)
			better = plain;

		return better == expected;
	}

	//------------------------------------------------------------------------------------------------
	//! 味方が近づいたら、車両を撃つときの5秒を待たずに、やめるか
	protected bool HandsOverAtOnce(notnull BaseTarget target)
	{
		SKM_AmmoChoice choice = new SKM_AmmoChoice();
		float nowMs = GetGame().GetWorld().GetWorldTime();
		choice.Update(nowMs, m_Gunner, target, true, m_MachineGun);
		bool chose = choice.GetBetter(m_MachineGun) == m_Explosive && choice.GetCrowdRange() > 0;
		ChimeraCharacter friend = SpawnMan(CREW_US, m_vCrowd + m_vAhead * NEAR_FRIEND_M);
		choice.Update(nowMs + STEP_MS, m_Gunner, target, true, m_MachineGun);
		bool stopped = !choice.GetBetter(m_MachineGun) && choice.GetCrowdRange() == 0;
		SCR_EntityHelper.DeleteEntityAndChildren(friend);
		return chose && stopped;
	}

	//------------------------------------------------------------------------------------------------
	//! 敵が車両に乗ったら、歩兵として決めたことを、5秒を待たずに忘れるか
	protected bool ForgetsWhenBoarded(notnull BaseTarget target)
	{
		SKM_AmmoChoice choice = new SKM_AmmoChoice();
		float nowMs = GetGame().GetWorld().GetWorldTime();
		choice.Update(nowMs, m_Gunner, target, true, m_Explosive);
		bool chose = choice.GetCrowdRange() > 0;
		SKM_CrowdFire.s_bSKMT_Boarded = true;
		choice.Update(nowMs + STEP_MS, m_Gunner, target, true, m_Explosive);
		SKM_CrowdFire.s_bSKMT_Boarded = false;
		return chose && choice.GetCrowdRange() == 0;
	}

	//------------------------------------------------------------------------------------------------
	protected string CheckReserve(notnull BaseTarget target)
	{
		BaseMagazineComponent magazine = m_Explosive.GetCurrentMagazine();
		int left = magazine.GetAmmoCount();
		int reserve = magazine.GetMaxAmmoCount() * RESERVE;
		magazine.SetAmmoCount(reserve);
		bool kept = Chooses(target, m_MachineGun, m_MachineGun) && Chooses(target, m_Piercing, m_MachineGun);
		magazine.SetAmmoCount(reserve + 1);
		bool spent = Chooses(target, m_MachineGun, m_Explosive);
		magazine.SetAmmoCount(left);
		if (!kept)
			return "spent the shells kept for vehicles";

		if (!spent)
			return "kept too many shells";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	protected string CheckFriends(notnull BaseTarget target)
	{
		ChimeraCharacter friend = SpawnMan(CREW_US, m_vCrowd + m_vAhead * FAR_FRIEND_M);
		bool far = Chooses(target, m_MachineGun, m_Explosive);
		friend.SetOrigin(OnGround(m_vCrowd + m_vAhead * NEAR_FRIEND_M));
		bool near = Chooses(target, m_MachineGun, m_MachineGun);
		array<IEntity> walls = {};
		SpawnWalls(m_vCrowd + m_vAhead * (NEAR_FRIEND_M - FRIEND_WALL_BEFORE_M), walls);
		bool behindWall = Chooses(target, m_MachineGun, m_MachineGun);
		DeleteAll(walls);
		SCR_EntityHelper.DeleteEntityAndChildren(friend);
		if (!far)
			return "holds the main gun for a friend far away";

		if (!near)
			return "fired the main gun near a friend";

		if (!behindWall)
			return "fired the main gun near a friend behind a wall";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	protected string CheckDistance(notnull BaseTarget target)
	{
		SKM_CrowdFire.s_fSKMT_DistanceM = MAX_DISTANCE_M - 1;
		bool near = Chooses(target, m_MachineGun, m_Explosive);
		SKM_CrowdFire.s_fSKMT_DistanceM = MAX_DISTANCE_M + 1;
		bool far = Chooses(target, m_MachineGun, m_MachineGun);
		SKM_CrowdFire.s_fSKMT_DistanceM = 0;
		SKM_CrowdFire rule = new SKM_CrowdFire();
		float distance = rule.SKMT_GetDistance(m_Gunner, target);
		if (Math.AbsFloat(distance - DISTANCE_M) > DISTANCE_SLACK_M)
			return "measures a wrong distance";

		if (!near)
			return "holds the main gun too close";

		if (!far)
			return "fired the main gun too far away";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! 機関銃の弾がなければ、味方が近くにいる間は、主砲も撃たせないか
	protected string CheckWithoutMachineGun(notnull BaseTarget target)
	{
		int left = m_MachineGun.GetCurrentMagazine().GetAmmoCount();
		Empty(m_MachineGun);
		bool alone = IsUnsafe(target);
		ChimeraCharacter friend = SpawnMan(CREW_US, m_vCrowd + m_vAhead * NEAR_FRIEND_M);
		bool together = IsUnsafe(target);
		bool boarded = StaysUnsafeWhenBoarded(target);
		bool suppresses = AskSuppression() != null;
		SCR_EntityHelper.DeleteEntityAndChildren(friend);
		m_MachineGun.GetCurrentMagazine().SetAmmoCount(left);
		if (alone)
			return "holds fire without a friend";

		if (!together)
			return "fires the main gun near a friend without a machine gun";

		if (suppresses)
			return "suppresses without a machine gun";

		if (boarded)
			return "keeps holding fire after the soldiers boarded";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	protected void Empty(notnull BaseWeaponComponent gun)
	{
		if (gun.GetCurrentMagazine())
			gun.GetCurrentMagazine().SetAmmoCount(0);

		// 薬室に1発残っていると、まだ撃てる
		array<BaseMuzzleComponent> muzzles = {};
		gun.GetMuzzlesList(muzzles);
		muzzles[0].ClearChamber(muzzles[0].GetCurrentBarrelIndex());
	}

	//------------------------------------------------------------------------------------------------
	protected bool StaysUnsafeWhenBoarded(notnull BaseTarget target)
	{
		SKM_AmmoChoice choice = new SKM_AmmoChoice();
		float nowMs = GetGame().GetWorld().GetWorldTime();
		choice.Update(nowMs, m_Gunner, target, true, m_Explosive);
		SKM_CrowdFire.s_bSKMT_Boarded = true;
		choice.Update(nowMs + STEP_MS, m_Gunner, target, true, m_Explosive);
		SKM_CrowdFire.s_bSKMT_Boarded = false;
		return choice.IsUnsafe();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsUnsafe(notnull BaseTarget target)
	{
		SKM_AmmoChoice choice = new SKM_AmmoChoice();
		choice.Update(GetGame().GetWorld().GetWorldTime(), m_Gunner, target, true, m_Explosive);
		return choice.IsUnsafe();
	}

	//------------------------------------------------------------------------------------------------
	//! 敵のいるあたりを撃つときは、主砲を使わせないか
	protected string CheckSuppression()
	{
		if (AskSuppression() != m_MachineGun)
			return "suppresses with the main gun";

		SKM_Settings.Get().m_bVehicle = false;
		bool isPlain = SKM_CrowdFire.IsMainGun(AskSuppression());
		SKM_Settings.Get().m_bVehicle = true;
		if (!isPlain)
			return "the game no longer suppresses with a cannon";

		SCR_AIUtilityComponent utility = GetCombat().GetAiAgent().m_UtilityComponent;
		SCR_AISuppressionVolumeBox place = new SCR_AISuppressionVolumeBox(m_vCrowd, m_vCrowd + Vector(1, 1, 1));
		SCR_AISuppressBehavior order = new SCR_AISuppressBehavior(utility, null, place, 1, 1);
		SCR_AIGroupTargetCluster cluster = new SCR_AIGroupTargetCluster();
		SCR_AITargetClusterState state = new SCR_AITargetClusterState(cluster);
		SCR_AISuppressGroupClusterBehavior own = new SCR_AISuppressGroupClusterBehavior(utility, null, null, 0, 1, SCR_AIActionBase.PRIORITY_LEVEL_NORMAL, state);
		if (!SCR_AICombatComponent.SKM_IsOrderToSuppress(order) || SCR_AICombatComponent.SKM_IsOrderToSuppress(own))
			return "cannot tell an order to suppress from the squad's own choice";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	protected BaseWeaponComponent AskSuppression()
	{
		BaseWeaponComponent weapon;
		int muzzle;
		BaseMagazineComponent magazine;
		GetCombat().EvaluateSuppressionWeapon(EAIUnitType.UnitType_Infantry, DISTANCE_M, weapon, muzzle, magazine);
		return weapon;
	}

	//------------------------------------------------------------------------------------------------
	//! 敵の手前に固い壁があれば、撃たせないか
	protected string CheckWall(notnull BaseTarget target)
	{
		array<IEntity> walls = {};
		SpawnWalls(m_vCrowd - m_vAhead * WALL_BEFORE_M, walls);
		bool held = Chooses(target, m_MachineGun, m_MachineGun);
		DeleteAll(walls);
		if (!held)
			return "fired the main gun at a wall";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	protected void SpawnWalls(vector middle, notnull array<IEntity> outWalls)
	{
		for (int i = -1; i <= 1; i++)
		{
			IEntity wall = SpawnAt(WALL, OnGround(middle + m_vSide * (i * 8)));
			wall.SetYawPitchRoll(Vector(m_vAhead.ToYaw(), 0, 0));
			wall.Update();
			outWalls.Insert(wall);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void DeleteAll(notnull array<IEntity> entities)
	{
		foreach (IEntity entity : entities)
		{
			SCR_EntityHelper.DeleteEntityAndChildren(entity);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 一度も狙っていない敵が隠れていたら、主砲にしないか。狙いのずれの大きさが分からない
	protected bool WaitsForSight(notnull BaseTarget target)
	{
		SKM_AmmoChoice choice = new SKM_AmmoChoice();
		choice.Update(GetGame().GetWorld().GetWorldTime(), m_Gunner, target, false, m_MachineGun);
		return !choice.GetBetter(m_MachineGun) && choice.GetCrowdRange() == 0;
	}

	//------------------------------------------------------------------------------------------------
	//! 隠れた敵を撃ち続けても、狙いのずれが、見えていたときの大きさのままか
	protected bool KeepsMiss(notnull BaseTarget target)
	{
		SKM_CrowdAim aim = new SKM_CrowdAim();
		vector spot;
		if (!aim.FindSpot(m_Gunner, target, 1, RANGE_M, spot))
			return false;

		float sum;
		float heights;
		float heightSquares;
		for (int i = 0; i < HIDDEN_TRIES; i++)
		{
			if (!aim.FindHiddenSpot(m_Gunner, target, RANGE_M, spot))
				return false;

			float aside = vector.Dot(spot - target.GetLastSeenPosition(), m_vSide);
			sum += aside * aside;
			// 狙う高さは毎回同じなので、平均からの外れが、上下のずれになる
			float height = spot[1] - target.GetLastSeenPosition()[1];
			heights += height;
			heightSquares += height * height;
		}

		float miss = Math.Sqrt(sum / HIDDEN_TRIES);
		float mean = heights / HIDDEN_TRIES;
		float upMiss = Math.Sqrt(heightSquares / HIDDEN_TRIES - mean * mean);
		SKMT_Log.Line(string.Format("CROWD,%1,hiddenMiss=%2,up=%3", m_sName, miss, upMiss));
		return IsSameMiss(miss) && IsSameMiss(upMiss);
	}

	//------------------------------------------------------------------------------------------------
	//! 見えていたときのずれを 1 m としたときの値か
	protected bool IsSameMiss(float miss)
	{
		return miss > MIN_HIDDEN_MISS && miss < MAX_HIDDEN_MISS;
	}

	//------------------------------------------------------------------------------------------------
	//! 倒れた敵を除いて、3人いれば撃ち、2人なら撃たないか
	protected string CheckCount(notnull BaseTarget target)
	{
		Kill(0);
		Kill(MEN - 1);
		if (!Chooses(target, m_MachineGun, m_Explosive))
			return "no main gun against three soldiers";

		Kill(1);
		if (!Chooses(target, m_MachineGun, m_MachineGun))
			return "main gun against two soldiers";

		// 3人以上いると、機関銃がなくても、固まっている敵への主砲になる
		return CheckWithoutMachineGun(target);
	}

	//------------------------------------------------------------------------------------------------
	protected void Kill(int index)
	{
		SCR_CharacterDamageManagerComponent damage = SCR_CharacterDamageManagerComponent.Cast(m_aMen[index].GetDamageManager());
		damage.EnableDamageHandling(true);
		damage.Kill(Instigator.CreateInstigator(null));
	}

	//------------------------------------------------------------------------------------------------
	//! 主砲を、1発ごとに狙い直して、足元へ撃つか。CROWD_HIDDEN では、続けて茂みで隠し、10秒だけ撃ち続けるかも見る
	protected void WatchFire(bool isNewShot)
	{
		if (isNewShot)
			NoteShot();

		// 3人目に気づくまでは、機関銃を撃つのが正しい
		if (m_iCrowdSeenMs < 0 && CountSeen() == MEN)
			m_iCrowdSeenMs = m_iClockMs;

		if (m_iCrowdSeenMs < 0 || m_iClockMs - m_iCrowdSeenMs <= SETTLE_S * 1000)
			m_iMachineGunBefore = m_iMachineGunShots;

		if (m_iMachineGunShots > m_iMachineGunBefore && m_iExplosiveShots == 0)
			Fail("fired the machine gun at a crowd");
		else if (m_iNoLook > 0)
			Fail("did not aim anew after a shot");
		else if (m_iExplosiveShots < SHOTS)
			return;
		else if (m_sName == "CROWD_FIRE")
			WatchAim();
		else if (m_sName == "CROWD_ORDER")
			Order();
		else if (!m_bHidden)
			HideMen();
		else if (m_sName == "CROWD_HOLD")
			WatchHold();
		else
			WatchHidden();
	}

	//------------------------------------------------------------------------------------------------
	protected void NoteShot()
	{
		float unseenS = GetUnseenS();
		SKMT_Log.Line(string.Format("CROWD,%1,shot=%2,height=%3,unseenS=%4", m_sName, m_iExplosiveShots, m_fShotHeight, unseenS));
		bool isLow = Math.AbsFloat(m_fShotHeight) <= LOW_M;
		if (!m_bHidden)
		{
			if (m_iExplosiveShots <= SWINGING_SHOTS || Math.AbsFloat(m_fShotHeight) > SWING_M)
				return;

			m_iAimedShots++;
			m_fHeightSum += m_fShotHeight;
			return;
		}

		m_fLastUnseenShotS = Math.Max(m_fLastUnseenShotS, unseenS);
		if (unseenS <= LATE_S)
			return;

		m_iHiddenShots++;
		if (isLow)
			m_iHiddenLowShots++;
	}

	//------------------------------------------------------------------------------------------------
	//! 砲の向きの先が、狙う敵の足元から何 m 上か
	protected float GetAimHeight()
	{
		BaseTarget target = GetCombat().GetCurrentTarget();
		vector muzzle[4];
		if (!target || !m_Turret.GetWeaponManager().GetCurrentMuzzleTransform(muzzle))
			return float.MAX;

		vector feet = target.GetLastSeenPosition();
		return muzzle[3][1] + muzzle[2][1] * vector.Distance(muzzle[3], feet) - feet[1];
	}

	//------------------------------------------------------------------------------------------------
	//! いちばん最近、敵の誰かを見てからの時間 (秒)
	protected float GetUnseenS()
	{
		float unseenS = float.MAX;
		foreach (ChimeraCharacter man : m_aMen)
		{
			BaseTarget target = FindTarget(man);
			if (target)
				unseenS = Math.Min(unseenS, target.GetTimeSinceSeen());
		}

		return unseenS;
	}

	//------------------------------------------------------------------------------------------------
	protected void HideMen()
	{
		m_bHidden = true;
		for (int i = -BUSHES; i <= BUSHES; i++)
		{
			SpawnAt(BUSH, OnGround(m_vCrowd - m_vAhead * BUSH_BEFORE_M + m_vSide * (i * BUSH_GAP_M)));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! 足元を狙うか
	// この砲は、撃ってから次を撃つまでが短く、足元へ下がりきる前に撃つことがある。1発ずつでは決めない
	protected void WatchAim()
	{
		if (m_iAimedShots < AIMED_SHOTS)
			return;

		float mean = m_fHeightSum / m_iAimedShots;
		if (m_iMisses == 0)
			SKMT_Log.Line(string.Format("CROWD,%1,mean=%2", m_sName, mean));

		if (Math.AbsFloat(mean) > LOW_MEAN_M)
			Fail("did not aim the main gun at the feet");
		else
			WatchMiss();
	}

	//------------------------------------------------------------------------------------------------
	//! 腕前によるずれを、本体のくじのまま残すか
	void NoteMiss(vector miss, vector expected)
	{
		if (expected.Length() < MIN_MISS_M)
			return;

		m_iMisses++;
		if (vector.Distance(miss, expected) > MISS_SLACK_M)
			m_bMissChanged = true;
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchMiss()
	{
		GetCombat().SetAISkill(EAISkill.REGULAR);
		if (m_bMissChanged)
			Fail("changed how far the gunner misses");
		else if (m_iMisses >= MISSES)
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	//! 隠れた敵を撃つ間に「撃つな」と命じられたら、やめるか
	protected void WatchHold()
	{
		float unseenS = GetUnseenS();
		if (unseenS < HOLD_AFTER_S)
			return;

		SCR_AIGroupUtilityComponent.Cast(m_ShooterCrew.FindComponent(SCR_AIGroupUtilityComponent)).SetCombatMode(EAIGroupCombatMode.HOLD_FIRE);
		if (unseenS < HOLD_AFTER_S + SETTLE_S)
			return;

		if (m_iHeldFrom < 0)
			m_iHeldFrom = m_iExplosiveShots;

		if (m_iExplosiveShots > m_iHeldFrom)
			Fail("fired the main gun while told to hold fire");
		else if (unseenS > MEMORY_S)
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	//! 榴弾のほかに撃てる弾がなくても、味方が近くにいる間は撃たず、離れたら撃つか
	protected void WatchUnsafe(int shots)
	{
		Empty(m_MachineGun);
		Empty(m_Piercing);
		// 予備があると、本体は、その武器を選んだまま装填を待つ
		RemoveSpares();
		if (CountSeen() < MEN && m_iPhaseMs < 0)
			return;

		if (!m_Friend)
		{
			// 敵の向こうに立たせると、射線に味方がいるとみて、本体が撃つのをやめる
			if (!m_bFriendGone)
				m_Friend = SpawnMan(CREW_US, m_vCrowd + m_vSide * NEAR_FRIEND_M);
			else if (shots > 0)
				Finish();

			m_iPhaseMs = m_iClockMs;
			return;
		}

		int sinceMs = m_iClockMs - m_iPhaseMs;
		if (sinceMs > SETTLE_S * 1000 && shots > 0)
		{
			Fail("fired the main gun near a friend");
			return;
		}

		if (sinceMs < UNSAFE_MS)
			return;

		SCR_EntityHelper.DeleteEntityAndChildren(m_Friend);
		m_Friend = null;
		m_bFriendGone = true;
	}

	//------------------------------------------------------------------------------------------------
	//! 固まっている敵を撃っている間に、離れた場所を撃てと命じる
	protected void Order()
	{
		float yaw = (m_vAhead.ToYaw() + ORDER_TURN_DEG) * Math.DEG2RAD;
		m_vOrdered = OnGround(m_Shooter.GetOrigin() + Vector(Math.Sin(yaw), 0, Math.Cos(yaw)) * DISTANCE_M);
		vector half = Vector(ORDER_SIZE_M, 0, ORDER_SIZE_M);
		SCR_AISuppressionVolumeBox place = new SCR_AISuppressionVolumeBox(m_vOrdered - half, m_vOrdered + half + Vector(0, 2, 0));
		SCR_ChimeraAIAgent agent = GetCombat().GetAiAgent();
		m_Order = new SCR_AISuppressBehavior(agent.m_UtilityComponent, null, place, WAIT_MS / 1000, 1, SCR_AIActionBase.PRIORITY_LEVEL_PLAYER);
		agent.m_UtilityComponent.AddAction(m_Order);
		m_iPhaseMs = m_iClockMs;
	}

	//------------------------------------------------------------------------------------------------
	//! 命じた場所を、本体の選ぶ武器で撃つか。固まっている敵を、目標に持ったままで見る
	protected void WatchOrder(int shots)
	{
		if (m_iClockMs - m_iPhaseMs < LATE_S * 1000)
		{
			m_iMachineGunBefore = m_iMachineGunShots;
			return;
		}

		if (shots <= 0)
			return;

		vector muzzle[4];
		m_Turret.GetWeaponManager().GetCurrentMuzzleTransform(muzzle);
		vector wanted = vector.Direction(muzzle[3], m_vOrdered);
		float offDeg = Math.Acos(Math.Min(1, vector.Dot(muzzle[2].Normalized(), wanted.Normalized()))) * Math.RAD2DEG;
		float range = GetCombat().SKM_GetCrowdRange();
		SKMT_Log.Line(string.Format("CROWD,%1,off=%2,range=%3,machineGun=%4,explosive=%5,piercing=%6", m_sName, offDeg, range, m_iMachineGunShots, m_iExplosiveShots, m_iPiercingShots));
		if (offDeg > ORDER_SLACK_DEG)
			Fail("did not fire where it was told to");
		else if (m_iMachineGunShots > m_iMachineGunBefore)
			Fail("changed the gun for an order");
		else if (range > 0)
			m_iOrderedShots += shots;

		if (m_iOrderedShots >= ORDER_SHOTS)
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected void WatchHidden()
	{
		if (m_fLastUnseenShotS > MEMORY_S + 1)
			Fail("kept firing the main gun at soldiers out of sight");
		else if (GetUnseenS() < MEMORY_S + LATE_S)
			return;
		else if (m_iHiddenShots == 0)
			Fail("did not fire the main gun at soldiers out of sight");
		else if (m_iHiddenLowShots * 2 <= m_iHiddenShots)
			Fail("did not aim the main gun at the feet of soldiers out of sight");
		else
			WatchLateComer();
	}

	//------------------------------------------------------------------------------------------------
	//! 1人だけ新しく見えても、とっくに見えなくなった敵を足して、3人とはみないか
	// 本体も、11秒見えない相手を狙うのはやめるので、撃つのをやめたことだけでは、決まりが働いたと言えない
	protected void WatchLateComer()
	{
		if (!m_LateComer)
		{
			m_LateComer = SpawnMan(RIFLEMAN_USSR, m_vCrowd - m_vAhead * LATE_COMER_BEFORE_M);
			return;
		}

		BaseTarget target = FindTarget(m_LateComer);
		if (!target || target.GetTargetCategory() != ETargetCategory.ENEMY || target.GetTimeSinceSeen() > 0.5)
			return;

		if (Chooses(target, m_MachineGun, m_MachineGun))
			Finish();
		else
			Fail("counts soldiers seen long ago");
	}

	//------------------------------------------------------------------------------------------------
	//! 主砲を撃つ行動が、1発ごとに、いったん止まったか
	void NoteFireTree(notnull SCR_AICombatComponent combat, bool fires, bool hasShot)
	{
		if (!m_Gunner || combat != GetCombat() || combat.SKM_GetCrowdRange() <= 0)
			return;

		if (hasShot && fires)
			m_iNoLook++;

		// 撃った後は、反動と、次の狙いで、砲の向きが変わる。撃つ前の、最後の向きを使う
		if (hasShot)
			m_fShotHeight = m_fAimHeight;

		m_fAimHeight = GetAimHeight();
	}

	//------------------------------------------------------------------------------------------------
	//! 設定を切ると、固まっていても、本体のとおり機関銃を撃つ
	protected void WatchCrowdOff()
	{
		if (m_iExplosiveShots > 0)
			SKMT_Log.Line(string.Format("CROWD,%1,explosive=%2", m_sName, m_iExplosiveShots));

		BaseWeaponComponent weapon;
		int muzzle;
		GetCombat().GetSelectedWeapon(weapon, muzzle);
		if (GetCombat().SKM_GetReplacement() || GetCombat().SKM_GetCrowdRange() > 0)
			Fail("chose the main gun while switched off");
		else if (m_iMachineGunShots >= SHOTS_OFF && weapon == m_MachineGun)
			Finish();
	}
}
