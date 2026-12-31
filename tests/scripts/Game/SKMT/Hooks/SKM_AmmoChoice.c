//! 弾の選び方の決まりだけを、ケースから聞けるようにする。選び直した回数と、数えるときの位置を控え、抜ける所の数、砲、弾の値を、差し替えられるようにする
modded class SKM_AmmoChoice
{
	static int s_iSKMT_Choices;
	static bool s_bSKMT_AllPierce;
	static ref array<int> s_aSKMT_Opens = {};
	static vector s_vSKMT_From;
	//! 砲塔の砲に加える砲
	static BaseWeaponComponent s_SKMT_Extra;
	//! 弾の値を読めないことにする砲
	static BaseWeaponComponent s_SKMT_Unreadable;

	//------------------------------------------------------------------------------------------------
	static int SKMT_Pick(notnull array<ref SKM_ShellPower> powers, array<int> opens, int plain, bool isPlainEmpty)
	{
		return Pick(powers, opens, plain, isPlainEmpty);
	}

	//------------------------------------------------------------------------------------------------
	static SKM_ShellPower SKMT_MakeUnreadableMissile()
	{
		return MakeUnreadableMissile();
	}

	//------------------------------------------------------------------------------------------------
	void SKMT_Force(BaseWeaponComponent plain, BaseWeaponComponent better)
	{
		m_Plain = plain;
		m_Better = better;
	}

	//------------------------------------------------------------------------------------------------
	//! 別の相手から、替わってきたところに見せる
	void SKMT_ForgetTarget()
	{
		m_Target = null;
	}

	//------------------------------------------------------------------------------------------------
	override protected BaseWeaponComponent Choose(notnull TurretControllerComponent turret, notnull BaseTarget target, notnull BaseWeaponComponent plain)
	{
		s_iSKMT_Choices++;
		return super.Choose(turret, target, plain);
	}

	//------------------------------------------------------------------------------------------------
	override protected void CollectGuns(notnull TurretControllerComponent turret, notnull BaseWeaponComponent plain)
	{
		super.CollectGuns(turret, plain);
		if (s_SKMT_Extra)
			AddGun(s_SKMT_Extra, plain);
	}

	//------------------------------------------------------------------------------------------------
	override protected SKM_ShellPower ReadPower(notnull BaseWeaponComponent gun)
	{
		if (gun == s_SKMT_Unreadable)
			return new SKM_ShellPower();

		return super.ReadPower(gun);
	}

	//------------------------------------------------------------------------------------------------
	override protected void CountOpen(notnull SKM_ArmorMap armor, notnull array<int> outCounts)
	{
		super.CountOpen(armor, outCounts);
		s_aSKMT_Opens.Copy(outCounts);
		s_vSKMT_From = m_vShooterLocal;
		if (!s_bSKMT_AllPierce)
			return;

		foreach (int i, int open : outCounts)
		{
			outCounts[i] = 10;
		}
	}
}
