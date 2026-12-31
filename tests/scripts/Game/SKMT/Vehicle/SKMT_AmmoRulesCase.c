//! 炸薬の量の読み方と、弾の選び方の決まり (AMMO_RULES)
class SKMT_AmmoRulesCase : SKMT_Case
{
	protected static const ResourceName SHELL_PIERCING = "{A8835B5EA92F1CE1}Prefabs/Weapons/Ammo/Ammo_25x137/Ammo_25x137_APDST_M791.et";
	protected static const ResourceName SHELL_EXPLOSIVE = "{A47C098284929418}Prefabs/Weapons/Ammo/Ammo_25x137/Ammo_25x137_HEIT_M792.et";
	// 炸薬の重さだけが書かれていて、係数が書かれていない弾頭
	protected static const ResourceName WARHEAD_NO_FACTOR = "{F8DFA475BC5A3B7C}Prefabs/Weapons/Warheads/Warhead_Grenade_RGD5.et";
	// 20.5 g × 1.6
	protected static const float EXPLOSIVE_G = 32.8;
	protected static const float NO_FACTOR_G = 110;
	protected static const int CANNON = 0;
	protected static const int EXPLOSIVE = 1;
	protected static const int MISSILE = 2;

	protected string m_sWrong;

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		CheckTnt(SHELL_PIERCING, 0);
		CheckTnt(SHELL_EXPLOSIVE, EXPLOSIVE_G);
		CheckTnt(WARHEAD_NO_FACTOR, NO_FACTOR_G);
		// 徹甲弾3発に、榴弾1発。読めなかった所は、数に入れない
		float mixed = SKM_ShellPower.OfAll({SHELL_PIERCING, SHELL_PIERCING, ResourceName.Empty, SHELL_EXPLOSIVE, SHELL_PIERCING}).m_fTnt;
		if (Math.AbsFloat(mixed - EXPLOSIVE_G / 4) > 0.01)
			m_sWrong = "wrong average in a mixed belt";

		// 0 が徹甲弾、1 が成形炸薬弾、2 が榴弾
		array<ref SKM_ShellPower> powers = {MakePower(600, 0, 0), MakePower(10, 480, 2600), MakePower(5, 0, 5000)};
		CheckPick("no armor", powers, null, 0, false, 2);
		CheckPick("all pierce", powers, {10, 10, 10}, 0, false, 2);
		CheckPick("the explosive one bounces off", powers, {10, 10, 0}, 0, false, 1);
		CheckPick("the explosive one bounces off, picked by the game", powers, {10, 10, 0}, 2, false, 1);
		CheckPick("few openings", powers, {10, 5, 1}, 1, false, 0);
		CheckPick("enough openings", powers, {10, 6, 1}, 0, false, 1);
		CheckPick("none pierces", powers, {0, 0, 0}, 2, false, 0);
		CheckPick("only one pierces", powers, {3, 0, 0}, 1, false, 0);
		// どれも抜けないなら、装填を待ってでも、いちばん抜けやすい弾を撃つ
		CheckPick("none pierces, reloading", powers, {0, 0, 0}, 0, true, 0);
		CheckPick("no armor, reloading", powers, null, 2, true, 1);

		array<ref SKM_ShellPower> chemical = {MakePower(100, 0, 0), MakePower(10, 480, 2600)};
		CheckPick("none pierces, the shaped charge is the strongest", chemical, {0, 0}, 0, false, 1);

		array<ref SKM_ShellPower> three = {MakePower(600, 0, 0), MakePower(10, 480, 2600), MakePower(10, 480, 5000)};
		CheckPick("reloading, two others pierce", three, {5, 5, 5}, 0, true, 1);

		// 貫通力が少し低くても、炸薬がずっと多ければ、強い弾とみる
		array<ref SKM_ShellPower> heavy = {MakePower(600, 0, 0), MakePower(10, 480, 5000)};
		CheckPick("much more explosive", heavy, {5, 5}, 1, false, 0);

		CheckMissile();

		array<ref SKM_ShellPower> same = {MakePower(60, 0, 0), MakePower(60, 0, 0)};
		CheckPick("same shells", same, {5, 5}, 1, false, 1);
		CheckPick("same shells, one is reloading", same, {5, 5}, 1, true, 0);
		CheckPick("reloading, the other bounces off", same, {0, 5}, 1, true, 1);

		if (m_sWrong != string.Empty)
			Fail(m_sWrong);
		else
			Finish();
	}

	//------------------------------------------------------------------------------------------------
	//! ミサイルは、ほかの弾で足りる相手には使わない
	protected void CheckMissile()
	{
		array<ref SKM_ShellPower> powers = {MakePower(65, 0, 0), MakePower(5, 0, 75), MakePower(0, 1200, 4590)};
		CheckPick("missile, no armor", powers, null, MISSILE, false, EXPLOSIVE);
		CheckPick("missile, the cannon pierces", powers, {10, 0, 12}, MISSILE, false, CANNON);
		CheckPick("missile, all pierce", powers, {10, 10, 10}, MISSILE, false, EXPLOSIVE);
		CheckPick("missile, the cannon has few openings", powers, {5, 0, 12}, MISSILE, false, MISSILE);
		CheckPick("missile, only it pierces", powers, {0, 0, 12}, MISSILE, false, MISSILE);
		CheckPick("missile, none pierces", powers, {0, 0, 0}, MISSILE, false, MISSILE);

		array<ref SKM_ShellPower> noExplosive = {MakePower(65, 0, 0), MakePower(0, 1200, 4590)};
		// 装甲のない相手には、貫通力だけの弾より、炸薬のある弾
		CheckPick("missile, no armor, no explosive shells", noExplosive, null, 1, false, 1);
		CheckPick("reloading, no armor, only piercing shells are left", noExplosive, null, 1, true, 0);

		// 機関砲の弾より弱いロケットは、残しておく理由がない
		array<ref SKM_ShellPower> weakRocket = {MakePower(50, 0, 35), MakePower(0, 0, 670)};
		CheckPick("a rocket weaker than the cannon", weakRocket, null, 1, false, 1);

		array<ref SKM_ShellPower> unreadable = {MakePower(65, 0, 0), MakePower(5, 0, 75), SKM_AmmoChoice.SKMT_MakeUnreadableMissile()};
		CheckPick("unreadable missile, no armor", unreadable, null, MISSILE, false, EXPLOSIVE);
		CheckPick("unreadable missile, the cannon pierces", unreadable, {10, 0, 12}, MISSILE, false, CANNON);
		CheckPick("unreadable missile, the cannon has few openings", unreadable, {5, 0, 12}, MISSILE, false, MISSILE);

		array<ref SKM_ShellPower> unreadableOnly = {MakePower(65, 0, 0), SKM_AmmoChoice.SKMT_MakeUnreadableMissile()};
		CheckPick("unreadable missile, no armor, no explosive shells", unreadableOnly, null, 1, false, 1);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckTnt(ResourceName shell, float expected)
	{
		float tnt = SKM_ShellPower.Of(shell).m_fTnt;
		SKMT_Log.Line(string.Format("AMMO,%1,shell=%2,tnt=%3", m_sName, FilePath.StripPath(shell), tnt));
		if (Math.AbsFloat(tnt - expected) > 0.01)
			m_sWrong = "wrong explosive in " + FilePath.StripPath(shell);
	}

	//------------------------------------------------------------------------------------------------
	protected SKM_ShellPower MakePower(float kinetic, float chemical, float tnt)
	{
		SKM_ShellPower power = new SKM_ShellPower();
		power.m_fKinetic = kinetic;
		power.m_fChemical = chemical;
		power.m_fTnt = tnt;
		return power;
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckPick(string what, notnull array<ref SKM_ShellPower> powers, array<int> opens, int plain, bool isPlainEmpty, int expected)
	{
		int picked = SKM_AmmoChoice.SKMT_Pick(powers, opens, plain, isPlainEmpty);
		if (picked != expected)
			m_sWrong = string.Format("%1: picked %2, expected %3", what, picked, expected);
	}
}
