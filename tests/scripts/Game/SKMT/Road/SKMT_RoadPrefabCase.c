//! ほかの Mod が、兵士の prefab に経路探索のコストを書いているとき、平時に戻すコストが、本体の値ではなく、その値になるかを見る。
//! 渡したコストを読み返す手段がないので、渡す値を決める所だけを見る
class SKMT_RoadPrefabCase : SKMT_Case
{
	static const ResourceName SOLDIER = "{26A9756790131354}Prefabs/Characters/Factions/BLUFOR/US_Army/Character_US_Rifleman.et";
	static const ResourceName SOLDIER_OTHER_MOD = "{6B2E8D41A7C35FA4}Prefabs/SKMT/Character_OtherModCosts.et";
	static const ResourceName COSTS_OTHER_MOD = "{6B2E8D41A7C35FA3}Configs/SKMT/AreaCosts_OtherMod.conf";

	//------------------------------------------------------------------------------------------------
	override protected void Run()
	{
		vector site = GetSite();
		IEntity soldier = SpawnAt(SOLDIER, site);
		IEntity otherMod = SpawnAt(SOLDIER_OTHER_MOD, site + Vector(3, 0, 0));
		if (!soldier || !otherMod)
		{
			Fail("no soldier");
			return;
		}

		SKM_SquadMovement movement = new SKM_SquadMovement();
		ResourceName costs = movement.SKMT_FindOriginalCosts(soldier);
		ResourceName costsOtherMod = movement.SKMT_FindOriginalCosts(otherMod);
		SKMT_Log.Line(string.Format("ROADPREFAB,vanilla=%1,otherMod=%2", costs, costsOtherMod));
		if (costs != SKM_SquadMovement.COSTS_VANILLA)
			Fail("unexpected costs for the vanilla soldier");
		else if (costsOtherMod != COSTS_OTHER_MOD)
			Fail("the costs of the prefab were not found");
		else
			Finish();
	}
}
