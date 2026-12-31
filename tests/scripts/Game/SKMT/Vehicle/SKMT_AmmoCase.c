//! 車両の砲手が、相手の装甲に合わせて、弾の種類ごとに分かれた砲を選ぶか (AMMO_*)
class SKMT_AmmoCase : SKMT_CannonSiteCase
{
	protected static const ResourceName TARGET_LIGHT = "{259EE7B78C51B624}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469.et";
	// 車両に付いたミサイルと同じく、武器の種類がロケットランチャーで、弾倉として返るものが、弾そのもの
	protected static const ResourceName LAUNCHER = "{9C5C20FB0E01E64F}Prefabs/Weapons/Launchers/M72/Launcher_M72A3.et";
	protected static const int WAIT_MS = 90000;
	protected static const int SHOTS = 3;
	// 選び直しは5秒ごと。弾が尽きたときは、待たずに選び直す
	protected static const int SWITCH_MS = 4000;
	protected static const float KEPT_MS = 4900;
	protected static const float AGAIN_MS = 5100;
	// 20.5 g × 1.6
	protected static const float EXPLOSIVE_G = 32.8;
	protected static const float SAME_M = 0.1;
	protected static const float TURN_DEG = 90;

	protected BaseWeaponComponent m_Piercing;
	protected BaseWeaponComponent m_Explosive;
	protected BaseWeaponComponent m_Smoke;
	protected BaseWeaponComponent m_Missile;
	protected int m_iPiercingLeft;
	protected int m_iExplosiveLeft;
	protected int m_iPiercingShots;
	protected int m_iExplosiveShots;
	protected int m_iEmptiedMs = -1;
	protected IEntity m_Walker;
	protected ChimeraCharacter m_Foe;
	protected bool m_bSwitched;
	protected bool m_bKeptOldWays;

	//------------------------------------------------------------------------------------------------
	override protected bool IsFeatureOn()
	{
		return m_sName != "AMMO_OFF";
	}

	//------------------------------------------------------------------------------------------------
	override protected ResourceName GetTargetPrefab()
	{
		if (m_sName == "AMMO_ARMORED")
			return TARGET_ARMORED;

		return TARGET_LIGHT;
	}

	//------------------------------------------------------------------------------------------------
	override protected void Watch()
	{
		if (!m_Piercing)
		{
			if (!FindGuns())
			{
				Fail("no pair of cannons, no smoke launcher, or wrong explosive per shell");
				return;
			}

			// 撃たれて降りると、砲手は、車両ではなく、降りた運転手を機関銃で撃つ
			m_Driver.GetCharacterController().GetAIControlComponent().DeactivateAI();
		}

		CountShots();
		if (m_iClockMs >= WAIT_MS)
			Fail(string.Format("timed out, piercing=%1, explosive=%2", m_iPiercingShots, m_iExplosiveShots));
		else if (m_sName == "AMMO_LIGHT")
			WatchLight();
		else if (m_sName == "AMMO_ARMORED")
			WatchArmored();
		else
			WatchOff();
	}

	//------------------------------------------------------------------------------------------------
	protected bool FindGuns()
	{
		array<WeaponSlotComponent> slots = {};
		m_Turret.GetWeaponManager().GetWeaponsSlots(slots);
		foreach (WeaponSlotComponent slot : slots)
		{
			if (slot.GetWeaponType() != EWeaponType.WT_AUTOCANNON || !slot.GetWeaponEntity())
				continue;

			BaseWeaponComponent gun = BaseWeaponComponent.Cast(slot.GetWeaponEntity().FindComponent(BaseWeaponComponent));
			if (!SKM_AmmoChoice.IsHarmful(gun.GetCurrentMagazine()))
				m_Smoke = gun;
			else if (SKM_ShellPower.OfMagazine(gun.GetCurrentMagazine()).m_fTnt > 0)
				m_Explosive = gun;
			else
				m_Piercing = gun;
		}

		if (!m_Piercing || !m_Explosive || !m_Smoke)
			return false;

		float tnt = SKM_ShellPower.OfMagazine(m_Explosive.GetCurrentMagazine()).m_fTnt;
		if (Math.AbsFloat(tnt - EXPLOSIVE_G) > 0.01)
			return false;

		m_iPiercingLeft = m_Piercing.GetCurrentMagazine().GetAmmoCount();
		m_iExplosiveLeft = m_Explosive.GetCurrentMagazine().GetAmmoCount();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void CountShots()
	{
		m_iPiercingShots += TakeShots(m_Piercing, m_iPiercingLeft);
		m_iExplosiveShots += TakeShots(m_Explosive, m_iExplosiveLeft);
	}

	//------------------------------------------------------------------------------------------------
	protected int TakeShots(notnull BaseWeaponComponent gun, inout int left)
	{
		int now;
		if (gun.GetCurrentMagazine())
			now = gun.GetCurrentMagazine().GetAmmoCount();

		int shots = left - now;
		left = now;
		return shots;
	}

	//------------------------------------------------------------------------------------------------
	//! 装甲のない相手には、榴弾だけを撃つ。榴弾が尽きたら、すぐに徹甲弾に替える
	protected void WatchLight()
	{
		if (m_iEmptiedMs < 0)
		{
			if (m_iPiercingShots > 0)
				Fail("fired piercing shells at a truck");
			else if (m_iExplosiveShots >= SHOTS && !LeavesPlainGun())
				Fail("changed the gun the game chose, or does not hand over the better one");
			else if (m_bKeptOldWays)
				Fail("fires or aims as with the old gun after changing it");
			else if (m_iExplosiveShots >= SHOTS && m_bSwitched)
				EmptyExplosive();

			return;
		}

		if (m_Foe)
			WatchFoe();
		else if (m_iPiercingShots > 0)
		{
			SKMT_Log.Line(string.Format("AMMO,%1,switchedMs=%2", m_sName, m_iClockMs - m_iEmptiedMs));
			BaseTarget target = FindTarget(m_Target);
			if (!target || Ask(m_Gunner, target, m_Explosive) != m_Piercing)
				Fail("waits for the empty gun although the other one is loaded");
			else
				SpawnFoe();
		}
		else if (m_iClockMs - m_iEmptiedMs > SWITCH_MS)
			Fail("did not switch when the shells ran out");
	}

	//------------------------------------------------------------------------------------------------
	//! 攻撃の途中で、連射できない武器から替わったところに見せるか。設定を切ったケースでは、替えた砲から、本体が選んだ砲に戻ったところ。1回だけ
	bool TakeSwitch(notnull SCR_AICombatComponent combat)
	{
		if (m_bSwitched || m_sName == "AMMO_ARMORED" || !m_Explosive || combat != GetCombat() || IsFeatureOn() != (combat.SKM_GetReplacement() != null))
			return false;

		if (combat.SKMT_GetPlainGun() != m_Piercing)
			return false;

		m_bSwitched = true;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	BaseWeaponComponent GetOldReplacement()
	{
		if (IsFeatureOn())
			return null;

		return m_Explosive;
	}

	//------------------------------------------------------------------------------------------------
	void NoteSwitch(bool hasBurst, bool aimsAnew)
	{
		m_bKeptOldWays = !hasBurst || !aimsAnew;
	}

	//------------------------------------------------------------------------------------------------
	//! 本体が控えた砲は徹甲弾の砲のままで、行動には榴弾の砲を渡しているか
	protected bool LeavesPlainGun()
	{
		BaseWeaponComponent handed;
		int muzzle;
		GetCombat().GetSelectedWeapon(handed, muzzle);
		return GetCombat().SKMT_GetPlainGun() == m_Piercing && handed == m_Explosive;
	}

	//------------------------------------------------------------------------------------------------
	protected void SpawnFoe()
	{
		m_Foe = ChimeraCharacter.Cast(SpawnAt(CREW_USSR, OnGround(m_Target.CoordToParent(Vector(SPARE_M, 0, 0)))));
		if (!m_Foe)
		{
			Fail("no enemy soldier");
			return;
		}

		m_Foe.GetDamageManager().EnableDamageHandling(false);
		m_Foe.GetCharacterController().GetAIControlComponent().DeactivateAI();
	}

	//------------------------------------------------------------------------------------------------
	//! 本体は、この車両で、歩兵には機関銃を選ぶ。徹甲弾の砲を選んだことにして、機能のクラスに聞く
	protected void WatchFoe()
	{
		BaseTarget target = FindTarget(m_Foe);
		if (!target)
			return;

		// 先に入れると、敵に気づく前に、車両に撃ち切ることがある
		m_Explosive.GetCurrentMagazine().SetAmmoCount(SHOTS);
		if (Ask(m_Gunner, target, m_Piercing) != m_Explosive)
			Fail("kept piercing shells against infantry");
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected BaseTarget FindTarget(notnull IEntity entity)
	{
		PerceptionComponent perception = PerceptionComponent.Cast(m_Gunner.FindComponent(PerceptionComponent));
		array<ETargetCategory> categories = {ETargetCategory.ENEMY, ETargetCategory.DETECTED};
		foreach (ETargetCategory category : categories)
		{
			array<BaseTarget> targets = {};
			perception.GetTargetsList(targets, category);
			foreach (BaseTarget target : targets)
			{
				if (target.GetTargetEntity() == entity)
					return target;
			}
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected void EmptyExplosive()
	{
		m_Explosive.GetCurrentMagazine().SetAmmoCount(0);
		m_iExplosiveLeft = 0;
		m_iEmptiedMs = m_iClockMs;
	}

	//------------------------------------------------------------------------------------------------
	//! 本体は、この車両で徹甲弾を選ぶ。機能が選んだのかを見分けられないので、本体が榴弾を選んだことにして、機能のクラスに聞く
	protected void WatchArmored()
	{
		BaseTarget target = GetCombat().GetCurrentTarget();
		if (m_iPiercingShots < SHOTS || !target || target.GetTargetEntity() != m_Target || !SKM_ArmorMaps.Find(m_Target))
			return;

		if (m_iExplosiveShots > 0)
			Fail("fired explosive shells at an armored vehicle");
		else if (Ask(m_Gunner, target, m_Explosive) != m_Piercing || !HasOpening())
			Fail("kept shells that cannot pierce");
		else if (Ask(m_Gunner, target, m_Piercing))
			Fail("replaced shells that pierce");
		else if (AskAllPierce(target) != m_Explosive)
			Fail("kept piercing shells although explosive ones pierce");
		else if (AskWhenEmpty(target, m_Explosive) != m_Piercing)
			Fail("waits for the empty gun although the other one pierces");
		else if (!AsksOnFoot(target))
			Fail("chose for a soldier who is not a gunner");
		else if (!KeepsAndForgets(target))
			Fail("chose too often, or kept the choice without a target");
		else if (!ChoosesAnewOnChange(target))
			Fail("kept the choice for another target or gun");
		else if (!UsesLastSeen(target))
			Fail("used what the gunner cannot see");
		else if (!ForgetsOldTarget(target))
			Fail("used what it saw of another target");
		else if (!ChoosesAnewUnseen(target))
			Fail("waits with an empty gun when the target is out of sight");
		else if (AskWithUnreadable(target))
			Fail("compared shells it cannot read");
		else if (AskWithExtra(target, m_Smoke))
			Fail("chose smoke");
		else if (!SpawnMissile())
			Fail("no loaded missile");
		else if (!GetCombat().SKMT_StartsChoosing(m_Missile))
			Fail("does not choose anew when the game chose a missile");
		else if (GetCombat().SKMT_GetTypeWhenReplaced(m_Missile, m_Piercing) != EWeaponType.WT_AUTOCANNON)
			Fail("aims the cannon like a missile");
		else if (AskAboutMissile(target) != m_Piercing)
			Fail("spent a missile on what the cannon pierces");
		else if (AskWithExtra(target, m_Missile))
			Fail("chose a missile the game did not choose");
		else if (AskAboutMissileOnly(target))
			Fail("dropped the missile for shells that cannot pierce");
		else if (AskAboutUnreadableMissile(target) != m_Piercing)
			Fail("spent a missile it cannot read on what the cannon pierces");
		else if (AskAboutUnreadableMissileOnly(target))
			Fail("dropped a missile it cannot read for shells that cannot pierce");
		else if (!ChoosesWhenMeasured(target))
			Fail("does not choose as soon as the armor is known");
		else if (AskWithoutArmor(target))
			Fail("chose without knowing the armor");
		else if (AskWithoutPiercing(target))
			Fail("chose an empty gun");
		else if (!StaysCalmWhenEmpty(target))
			Fail("chose again and again while empty");
		else if (!SkipsBrokenParts(target))
			Fail("counted broken parts");
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	//! 直前に聞いたとき、どの弾も抜けないとされて、貫通力だけで選んだのではないか。撃つ向きも、合っていたか
	protected bool HasOpening()
	{
		if (vector.Distance(SKM_AmmoChoice.s_vSKMT_From, m_Target.CoordToLocal(m_Gunner.GetOrigin())) > SAME_M)
			return false;

		foreach (int open : SKM_AmmoChoice.s_aSKMT_Opens)
		{
			if (open > 0)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! 榴弾でも抜ける相手なら、装甲があっても、榴弾を選ぶか。この相手は、榴弾では抜けないので、数を差し替える
	protected BaseWeaponComponent AskAllPierce(notnull BaseTarget target)
	{
		SKM_AmmoChoice.s_bSKMT_AllPierce = true;
		BaseWeaponComponent better = Ask(m_Gunner, target, m_Piercing);
		SKM_AmmoChoice.s_bSKMT_AllPierce = false;
		return better;
	}

	//------------------------------------------------------------------------------------------------
	//! 本体が選んだ砲が空なら、炸薬が少なくても、抜ける弾の入った砲を選ぶか。空の弾倉からも、弾の設定を読めないと、選べない
	protected BaseWeaponComponent AskWhenEmpty(notnull BaseTarget target, notnull BaseWeaponComponent plain)
	{
		BaseMagazineComponent magazine = plain.GetCurrentMagazine();
		int left = magazine.GetAmmoCount();
		magazine.SetAmmoCount(0);
		SKM_AmmoChoice.s_bSKMT_AllPierce = true;
		BaseWeaponComponent better = Ask(m_Gunner, target, plain);
		SKM_AmmoChoice.s_bSKMT_AllPierce = false;
		magazine.SetAmmoCount(left);
		return better;
	}

	//------------------------------------------------------------------------------------------------
	protected bool AsksOnFoot(notnull BaseTarget target)
	{
		if (!m_Walker)
			m_Walker = SpawnAt(CREW_US, OnGround(m_Shooter.CoordToParent(Vector(0, 0, -SPARE_M))));

		return m_Walker && !Ask(m_Walker, target, m_Explosive);
	}

	//------------------------------------------------------------------------------------------------
	protected bool KeepsAndForgets(notnull BaseTarget target)
	{
		SKM_AmmoChoice choice = new SKM_AmmoChoice();
		float nowMs = GetGame().GetWorld().GetWorldTime();
		int before = SKM_AmmoChoice.s_iSKMT_Choices;
		choice.Update(nowMs, m_Gunner, target, true, m_Explosive);
		choice.Update(nowMs + KEPT_MS, m_Gunner, target, true, m_Explosive);
		int kept = SKM_AmmoChoice.s_iSKMT_Choices - before;
		choice.Update(nowMs + AGAIN_MS, m_Gunner, target, true, m_Explosive);
		int again = SKM_AmmoChoice.s_iSKMT_Choices - before;
		choice.Update(nowMs + AGAIN_MS, m_Gunner, null, false, m_Explosive);
		return kept == 1 && again == 2 && !choice.GetBetter(m_Explosive);
	}

	//------------------------------------------------------------------------------------------------
	protected bool ChoosesAnewOnChange(notnull BaseTarget target)
	{
		SKM_AmmoChoice choice = new SKM_AmmoChoice();
		float nowMs = GetGame().GetWorld().GetWorldTime();
		int before = SKM_AmmoChoice.s_iSKMT_Choices;
		choice.Update(nowMs, m_Gunner, target, true, m_Explosive);
		choice.Update(nowMs, m_Gunner, target, true, m_Piercing);
		int gun = SKM_AmmoChoice.s_iSKMT_Choices - before;
		choice.SKMT_ForgetTarget();
		choice.Update(nowMs, m_Gunner, target, true, m_Piercing);
		return gun == 2 && SKM_AmmoChoice.s_iSKMT_Choices - before == 3;
	}

	//------------------------------------------------------------------------------------------------
	//! 見たことのない相手では選ばず、見えたらすぐに選び、見失ったら、前に見た向きで選び直すか
	protected bool UsesLastSeen(notnull BaseTarget target)
	{
		SKM_AmmoChoice choice = new SKM_AmmoChoice();
		float nowMs = GetGame().GetWorld().GetWorldTime();
		int before = SKM_AmmoChoice.s_iSKMT_Choices;
		choice.Update(nowMs, m_Gunner, target, false, m_Explosive);
		choice.Update(nowMs, m_Gunner, target, false, m_Explosive);
		bool waited = !choice.GetBetter(m_Explosive) && SKM_AmmoChoice.s_iSKMT_Choices - before == 1;
		choice.Update(nowMs, m_Gunner, target, true, m_Explosive);
		bool chose = choice.GetBetter(m_Explosive) == m_Piercing;
		vector seenFrom = SKM_AmmoChoice.s_vSKMT_From;

		vector turned = m_Target.GetYawPitchRoll();
		m_Target.SetYawPitchRoll(turned + Vector(TURN_DEG, 0, 0));
		SKM_AmmoChoice.s_vSKMT_From = vector.Zero;
		choice.Update(nowMs + AGAIN_MS, m_Gunner, target, false, m_Explosive);
		m_Target.SetYawPitchRoll(turned);
		return waited && chose && choice.GetBetter(m_Explosive) == m_Piercing && SKM_AmmoChoice.s_vSKMT_From == seenFrom;
	}

	//------------------------------------------------------------------------------------------------
	protected bool ForgetsOldTarget(notnull BaseTarget target)
	{
		SKM_AmmoChoice choice = new SKM_AmmoChoice();
		float nowMs = GetGame().GetWorld().GetWorldTime();
		choice.Update(nowMs, m_Gunner, target, true, m_Explosive);
		choice.SKMT_ForgetTarget();
		choice.Update(nowMs, m_Gunner, target, false, m_Explosive);
		return !choice.GetBetter(m_Explosive);
	}

	//------------------------------------------------------------------------------------------------
	protected bool ChoosesAnewUnseen(notnull BaseTarget target)
	{
		SKM_AmmoChoice choice = new SKM_AmmoChoice();
		float nowMs = GetGame().GetWorld().GetWorldTime();
		choice.Update(nowMs, m_Gunner, target, true, m_Explosive);
		int left = m_Piercing.GetCurrentMagazine().GetAmmoCount();
		m_Piercing.GetCurrentMagazine().SetAmmoCount(0);
		choice.Update(nowMs, m_Gunner, target, false, m_Explosive);
		m_Piercing.GetCurrentMagazine().SetAmmoCount(left);
		return !choice.GetBetter(m_Explosive);
	}

	//------------------------------------------------------------------------------------------------
	//! 弾の値を読めない砲があれば、本体の弾のままか。空の砲を本体の砲にして、ほかの砲があれば替わる形で聞く
	protected BaseWeaponComponent AskWithUnreadable(notnull BaseTarget target)
	{
		SKM_AmmoChoice.s_SKMT_Unreadable = m_Explosive;
		BaseWeaponComponent better = AskWhenEmpty(target, m_Piercing);
		// 本体の砲だけが読めず、ほかに砲が2つある形にする
		SKM_AmmoChoice.s_SKMT_Extra = m_Piercing;
		if (!better)
			better = AskWhenEmpty(target, m_Explosive);

		SKM_AmmoChoice.s_SKMT_Extra = null;
		SKM_AmmoChoice.s_SKMT_Unreadable = null;
		return better;
	}

	//------------------------------------------------------------------------------------------------
	protected bool SpawnMissile()
	{
		IEntity launcher = SpawnAt(LAUNCHER, OnGround(m_Shooter.CoordToParent(Vector(SPARE_M, 0, 0))));
		if (!launcher)
			return false;

		m_Missile = BaseWeaponComponent.Cast(launcher.FindComponent(BaseWeaponComponent));
		return m_Missile && m_Missile.GetCurrentMagazine() && m_Missile.GetCurrentMagazine().GetAmmoCount() > 0;
	}

	//------------------------------------------------------------------------------------------------
	//! 本体がミサイルを選んだことにして、機能のクラスに聞く
	protected BaseWeaponComponent AskAboutMissile(notnull BaseTarget target)
	{
		SKM_AmmoChoice.s_SKMT_Extra = m_Missile;
		BaseWeaponComponent better = Ask(m_Gunner, target, m_Missile);
		SKM_AmmoChoice.s_SKMT_Extra = null;
		return better;
	}

	//------------------------------------------------------------------------------------------------
	//! 徹甲弾がなく、残りが、抜けない榴弾だけのとき
	protected BaseWeaponComponent AskAboutMissileOnly(notnull BaseTarget target)
	{
		int left = m_Piercing.GetCurrentMagazine().GetAmmoCount();
		m_Piercing.GetCurrentMagazine().SetAmmoCount(0);
		BaseWeaponComponent better = AskAboutMissile(target);
		m_Piercing.GetCurrentMagazine().SetAmmoCount(left);
		return better;
	}

	//------------------------------------------------------------------------------------------------
	protected BaseWeaponComponent AskAboutUnreadableMissile(notnull BaseTarget target)
	{
		SKM_AmmoChoice.s_SKMT_Unreadable = m_Missile;
		BaseWeaponComponent better = AskAboutMissile(target);
		SKM_AmmoChoice.s_SKMT_Unreadable = null;
		return better;
	}

	//------------------------------------------------------------------------------------------------
	protected BaseWeaponComponent AskAboutUnreadableMissileOnly(notnull BaseTarget target)
	{
		SKM_AmmoChoice.s_SKMT_Unreadable = m_Missile;
		BaseWeaponComponent better = AskAboutMissileOnly(target);
		SKM_AmmoChoice.s_SKMT_Unreadable = null;
		return better;
	}

	//------------------------------------------------------------------------------------------------
	//! 装甲の表ができるまでは選ばず、できたら、次に選び直す時を待たずに選ぶか
	protected bool ChoosesWhenMeasured(notnull BaseTarget target)
	{
		SKM_ArmorMap armor = SKM_ArmorMaps.SKMT_Take(m_Target);
		SKM_AmmoChoice choice = new SKM_AmmoChoice();
		float nowMs = GetGame().GetWorld().GetWorldTime();
		int before = SKM_AmmoChoice.s_iSKMT_Choices;
		choice.Update(nowMs, m_Gunner, target, true, m_Explosive);
		choice.Update(nowMs, m_Gunner, target, true, m_Explosive);
		bool waited = !choice.GetBetter(m_Explosive) && SKM_AmmoChoice.s_iSKMT_Choices - before == 1;
		SKM_ArmorMaps.SKMT_Put(m_Target, armor);
		choice.Update(nowMs, m_Gunner, target, true, m_Explosive);
		choice.Update(nowMs, m_Gunner, target, true, m_Explosive);
		return waited && choice.GetBetter(m_Explosive) == m_Piercing && SKM_AmmoChoice.s_iSKMT_Choices - before == 2;
	}

	//------------------------------------------------------------------------------------------------
	//! 砲塔の砲に加えて、ほかの砲を空にしても、選ばないか
	protected BaseWeaponComponent AskWithExtra(notnull BaseTarget target, notnull BaseWeaponComponent extra)
	{
		int left = m_Explosive.GetCurrentMagazine().GetAmmoCount();
		m_Explosive.GetCurrentMagazine().SetAmmoCount(0);
		SKM_AmmoChoice.s_SKMT_Extra = extra;
		BaseWeaponComponent better = AskWhenEmpty(target, m_Piercing);
		SKM_AmmoChoice.s_SKMT_Extra = null;
		m_Explosive.GetCurrentMagazine().SetAmmoCount(left);
		return better;
	}

	//------------------------------------------------------------------------------------------------
	protected BaseWeaponComponent AskWithoutArmor(notnull BaseTarget target)
	{
		SKM_ArmorMap armor = SKM_ArmorMaps.Find(m_Target);
		armor.SKMT_SetMeasured(false);
		BaseWeaponComponent better = Ask(m_Gunner, target, m_Explosive);
		armor.SKMT_SetMeasured(true);
		return better;
	}

	//------------------------------------------------------------------------------------------------
	//! 部品がすべて壊れたら、どの弾にも、抜ける所がなくなるか。部品を壊すので、最後に呼ぶ
	protected bool SkipsBrokenParts(notnull BaseTarget target)
	{
		array<HitZone> zones = {};
		HitZoneContainerComponent.Cast(m_Target.FindComponent(HitZoneContainerComponent)).GetAllHitZonesInHierarchy(zones);
		foreach (HitZone zone : zones)
		{
			if (SKM_ArmorLine.GetPart(zone, zone.GetHitZoneContainer().GetOwner() == m_Target) != SKM_EVehiclePart.NONE)
				zone.SetHealthScaled(0);
		}

		m_Piercing.GetCurrentMagazine().SetAmmoCount(SHOTS);
		m_Explosive.GetCurrentMagazine().SetAmmoCount(SHOTS);
		SKM_AmmoChoice.s_aSKMT_Opens.Clear();
		Ask(m_Gunner, target, m_Explosive);
		return SKM_AmmoChoice.s_aSKMT_Opens.Count() == 2 && SKM_AmmoChoice.s_aSKMT_Opens[0] == 0 && SKM_AmmoChoice.s_aSKMT_Opens[1] == 0;
	}

	//------------------------------------------------------------------------------------------------
	//! 代わりのない空の砲で、呼ばれるたびに選び直さないか。徹甲弾を空にした後に呼ぶ
	protected bool StaysCalmWhenEmpty(notnull BaseTarget target)
	{
		m_Explosive.GetCurrentMagazine().SetAmmoCount(0);
		SKM_AmmoChoice choice = new SKM_AmmoChoice();
		int before = SKM_AmmoChoice.s_iSKMT_Choices;
		for (int i = 0; i < 3; i++)
		{
			choice.Update(GetGame().GetWorld().GetWorldTime(), m_Gunner, target, true, m_Piercing);
		}

		return SKM_AmmoChoice.s_iSKMT_Choices - before == 1;
	}

	//------------------------------------------------------------------------------------------------
	//! 選んだ直後に、選んだ砲の弾が尽きても、次に選び直す時を待たないか
	protected BaseWeaponComponent AskWithoutPiercing(notnull BaseTarget target)
	{
		SKM_AmmoChoice choice = new SKM_AmmoChoice();
		choice.Update(GetGame().GetWorld().GetWorldTime(), m_Gunner, target, true, m_Explosive);
		m_Piercing.GetCurrentMagazine().SetAmmoCount(0);
		choice.Update(GetGame().GetWorld().GetWorldTime(), m_Gunner, target, true, m_Explosive);
		return choice.GetBetter(m_Explosive);
	}

	//------------------------------------------------------------------------------------------------
	protected BaseWeaponComponent Ask(notnull IEntity soldier, notnull BaseTarget target, notnull BaseWeaponComponent plain)
	{
		SKM_AmmoChoice choice = new SKM_AmmoChoice();
		choice.Update(GetGame().GetWorld().GetWorldTime(), soldier, target, true, plain);
		return choice.GetBetter(plain);
	}

	//------------------------------------------------------------------------------------------------
	//! 設定を切ると、本体のとおり、装甲のない相手にも徹甲弾を撃つ
	protected void WatchOff()
	{
		if (m_iExplosiveShots > 0)
			Fail("changed shells while switched off");
		else if (m_bKeptOldWays)
			Fail("fires or aims as with the old gun after going back");
		else if (m_iPiercingShots >= SHOTS && m_bSwitched)
			Finish();
	}
}
