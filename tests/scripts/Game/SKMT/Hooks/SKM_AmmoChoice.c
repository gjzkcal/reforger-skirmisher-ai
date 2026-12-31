//! 弾の選び方の決まりだけを、ケースから聞けるようにする。選び直した回数を数え、抜ける所の数と、選んだ砲を、差し替えられるようにする
modded class SKM_AmmoChoice
{
	static int s_iSKMT_Choices;
	static bool s_bSKMT_AllPierce;
	static ref array<int> s_aSKMT_Opens = {};

	//------------------------------------------------------------------------------------------------
	static int SKMT_Pick(notnull array<ref SKM_ShellPower> powers, array<int> opens, int plain, bool isPlainEmpty)
	{
		return Pick(powers, opens, plain, isPlainEmpty);
	}

	//------------------------------------------------------------------------------------------------
	void SKMT_Force(BaseWeaponComponent plain, BaseWeaponComponent better)
	{
		m_Plain = plain;
		m_Better = better;
	}

	//------------------------------------------------------------------------------------------------
	override protected BaseWeaponComponent Choose(notnull IEntity shooter, notnull BaseTarget target, notnull BaseWeaponComponent plain)
	{
		s_iSKMT_Choices++;
		return super.Choose(shooter, target, plain);
	}

	//------------------------------------------------------------------------------------------------
	override protected void CountOpen(notnull SKM_ArmorMap armor, vector shooterLocal, notnull array<int> outCounts)
	{
		super.CountOpen(armor, shooterLocal, outCounts);
		s_aSKMT_Opens.Copy(outCounts);
		if (!s_bSKMT_AllPierce)
			return;

		foreach (int i, int open : outCounts)
		{
			outCounts[i] = 10;
		}
	}
}
