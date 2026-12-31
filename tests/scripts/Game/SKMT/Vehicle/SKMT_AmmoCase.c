//! 車両の砲手が、相手の装甲に合わせて、弾の種類ごとに分かれた砲を選ぶか (AMMO_*)
class SKMT_AmmoCase : SKMT_CannonSiteCase
{
	protected static const ResourceName TARGET_LIGHT = "{259EE7B78C51B624}Prefabs/Vehicles/Wheeled/UAZ469/UAZ469.et";
	protected static const int WAIT_MS = 90000;
	protected static const int SHOTS = 3;
	// 選び直しは5秒ごと。弾が尽きたときは、待たずに選び直す
	protected static const int SWITCH_MS = 4000;
	protected static const float KEPT_MS = 4900;
	protected static const float AGAIN_MS = 5100;
	// 20.5 g × 1.6
	protected static const float EXPLOSIVE_G = 32.8;

	protected BaseWeaponComponent m_Piercing;
	protected BaseWeaponComponent m_Explosive;
	protected bool m_bHasSmoke;
	protected int m_iPiercingLeft;
	protected int m_iExplosiveLeft;
	protected int m_iPiercingShots;
	protected int m_iExplosiveShots;
	protected int m_iEmptiedMs = -1;
	protected IEntity m_Walker;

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
				m_bHasSmoke = true;
			else if (SKM_ShellPower.OfMagazine(gun.GetCurrentMagazine()).m_fTnt > 0)
				m_Explosive = gun;
			else
				m_Piercing = gun;
		}

		if (!m_Piercing || !m_Explosive || !m_bHasSmoke)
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
			else if (m_iExplosiveShots >= SHOTS)
				EmptyExplosive();

			return;
		}

		if (m_iPiercingShots > 0)
		{
			SKMT_Log.Line(string.Format("AMMO,%1,switchedMs=%2", m_sName, m_iClockMs - m_iEmptiedMs));
			Finish();
		}
		else if (m_iClockMs - m_iEmptiedMs > SWITCH_MS)
			Fail("did not switch when the shells ran out");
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
		else if (AskWhileReloading(target) != m_Piercing)
			Fail("waits for the empty gun although the other one pierces");
		else if (!AsksOnFoot(target))
			Fail("chose for a soldier who is not a gunner");
		else if (!KeepsAndForgets(target))
			Fail("chose too often, or kept the choice without a target");
		else if (AskWithoutPiercing(target))
			Fail("chose an empty gun");
		else if (!StaysCalmWhenEmpty(target))
			Fail("chose again and again while empty");
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	//! 直前に聞いたとき、どの弾も抜けないとされて、貫通力だけで選んだのではないか
	protected bool HasOpening()
	{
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
	protected BaseWeaponComponent AskWhileReloading(notnull BaseTarget target)
	{
		BaseMagazineComponent magazine = m_Explosive.GetCurrentMagazine();
		int left = magazine.GetAmmoCount();
		magazine.SetAmmoCount(0);
		SKM_AmmoChoice.s_bSKMT_AllPierce = true;
		BaseWeaponComponent better = Ask(m_Gunner, target, m_Explosive);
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
		choice.Update(nowMs, m_Gunner, target, m_Explosive);
		choice.Update(nowMs + KEPT_MS, m_Gunner, target, m_Explosive);
		int kept = SKM_AmmoChoice.s_iSKMT_Choices - before;
		choice.Update(nowMs + AGAIN_MS, m_Gunner, target, m_Explosive);
		int again = SKM_AmmoChoice.s_iSKMT_Choices - before;
		choice.Update(nowMs + AGAIN_MS, m_Gunner, null, m_Explosive);
		return kept == 1 && again == 2 && !choice.GetBetter(m_Explosive);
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
			choice.Update(GetGame().GetWorld().GetWorldTime(), m_Gunner, target, m_Piercing);
		}

		return SKM_AmmoChoice.s_iSKMT_Choices - before == 1;
	}

	//------------------------------------------------------------------------------------------------
	//! 選んだ直後に、選んだ砲の弾が尽きても、次に選び直す時を待たないか
	protected BaseWeaponComponent AskWithoutPiercing(notnull BaseTarget target)
	{
		SKM_AmmoChoice choice = new SKM_AmmoChoice();
		choice.Update(GetGame().GetWorld().GetWorldTime(), m_Gunner, target, m_Explosive);
		m_Piercing.GetCurrentMagazine().SetAmmoCount(0);
		choice.Update(GetGame().GetWorld().GetWorldTime(), m_Gunner, target, m_Explosive);
		return choice.GetBetter(m_Explosive);
	}

	//------------------------------------------------------------------------------------------------
	protected BaseWeaponComponent Ask(notnull IEntity soldier, notnull BaseTarget target, notnull BaseWeaponComponent plain)
	{
		SKM_AmmoChoice choice = new SKM_AmmoChoice();
		choice.Update(GetGame().GetWorld().GetWorldTime(), soldier, target, plain);
		return choice.GetBetter(plain);
	}

	//------------------------------------------------------------------------------------------------
	//! 設定を切ると、本体のとおり、装甲のない相手にも徹甲弾を撃つ
	protected void WatchOff()
	{
		if (m_iExplosiveShots > 0)
			Fail("changed shells while switched off");
		else if (m_iPiercingShots >= SHOTS)
			Finish();
	}
}
