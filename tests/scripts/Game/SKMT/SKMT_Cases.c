//! ケースの一覧。ケースを足すときは、ここの組 (Names) に名前を足し、Create でクラスを返す。
//! 起動の指定 (-skmtSuite) には、ケースの名前、組の名前 (BASIC、STAGE、VOICE、VEHICLE、GUNNER、ROAD、HIDE、BOUND、ENGAGE、DETOUR、OWNBUSH、RELOAD、AIM、WEAKSPOT、AMMO、CROWD)、ALL を、+ でつないで書ける
class SKMT_Cases
{
	static const string ALL = "ALL";
	static const string BASIC = "BASIC";

	//------------------------------------------------------------------------------------------------
	//! 組の名前と ALL は、その中のケースに広げて cases に足す。それ以外は、ケースの名前として、そのまま足す
	static void Expand(string token, notnull array<string> cases)
	{
		array<string> groups = {BASIC, "STAGE", "VOICE", "VEHICLE", "GUNNER", "ROAD", "HIDE", "BOUND", "ENGAGE", "DETOUR", "OWNBUSH", "RELOAD", "AIM", "WEAKSPOT", "AMMO", "CROWD"};
		if (token == ALL)
		{
			foreach (string group : groups)
			{
				AddGroup(group, cases);
			}
		}
		else if (groups.Contains(token))
		{
			AddGroup(token, cases);
		}
		else
		{
			cases.Insert(token);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected static void AddGroup(string group, notnull array<string> cases)
	{
		array<string> names = {};
		Names(group, names);
		// 組を、ここの一覧に足して、Names に足し忘れると、0件になる。FAIL の行がないと、tools/test.sh が合格にする
		if (names.IsEmpty())
			SKMT_Log.Line(string.Format("FAIL,%1,no cases in group", group));

		cases.InsertAll(names);
	}

	//------------------------------------------------------------------------------------------------
	//! 名前に合うケースを作る。知らない名前なら null
	static SKMT_Case Create(string name)
	{
		if (name == "SETTINGS")
			return new SKMT_SettingsCase();

		if (name == "STATE")
			return new SKMT_StateCase();

		if (name == "MOVE")
			return new SKMT_MoveCase();

		if (name == "SUPPRESS_RETURN")
			return new SKMT_SuppressReturnCase();

		if (InGroup("STAGE", name))
			return new SKMT_StageCase();

		if (name == "EXPOSE_GRENADE" || name == "EXPOSE_SMOKE")
			return new SKMT_GrenadeCase();

		if (InGroup("VOICE", name))
			return new SKMT_VoiceCase();

		if (InGroup("VEHICLE", name))
			return new SKMT_VehicleCase();

		if (InGroup("RELOAD", name))
			return new SKMT_ReloadCase();

		if (InGroup("AIM", name))
			return new SKMT_AimCase();

		if (name == "AMMO_RULES")
			return new SKMT_AmmoRulesCase();

		if (InGroup("AMMO", name))
			return new SKMT_AmmoCase();

		if (InGroup("CROWD", name))
			return new SKMT_CrowdCase();

		if (name == "ARMORMAP_LINE")
			return new SKMT_ArmorLineCase();

		if (InGroup("WEAKSPOT", name) && name.StartsWith("ARMORMAP_"))
			return new SKMT_ArmorMapCase();

		if (InGroup("WEAKSPOT", name))
			return new SKMT_WeakSpotCase();

		if (name == "ROAD_TRANSFER")
			return new SKMT_RoadTransferCase();

		if (name == "ROAD_FOLLOW" || name == "ROAD_FOLLOW_VEHICLE")
			return new SKMT_RoadFollowCase();

		if (name == "ROAD_PLAYER")
			return new SKMT_RoadPlayerCase();

		if (name == "ROAD_FORMATION")
			return new SKMT_RoadFormationCase();

		if (name == "ROAD_WOUNDED")
			return new SKMT_RoadWoundedCase();

		if (name == "ROAD_VEHICLE")
			return new SKMT_RoadVehicleCase();

		if (name == "ROAD_NO_SEAT")
			return new SKMT_RoadNoSeatCase();

		if (name == "ROAD_DEFEND")
			return new SKMT_RoadDefendCase();

		if (name == "ROAD_PREFAB")
			return new SKMT_RoadPrefabCase();

		if (InGroup("ROAD", name))
			return new SKMT_RoadCase();

		if (name == "BOUND_PARTS")
			return new SKMT_BoundPartsCase();

		if (name == "BOUND_MOVED" || name == "BOUND_STUCK" || name == "BOUND_SEAT" || name == "BOUND_FLANK" || name == "BOUND_SLOW_SEARCH")
			return new SKMT_BoundOrderCase();

		if (InGroup("BOUND", name))
			return new SKMT_BoundCase();

		if (name == "DETOUR_FENCE")
			return new SKMT_DetourFenceCase();

		if (name == "DETOUR_PARTS")
			return new SKMT_DetourPartsCase();

		if (name == "DETOUR_NOTICE")
			return new SKMT_DetourNoticeCase();

		if (name == "DETOUR_WHO")
			return new SKMT_DetourWhoCase();

		if (name == "DETOUR_STILL")
			return new SKMT_DetourStillCase();

		if (name == "OWNBUSH_SEATED" || name == "OWNBUSH_RIDING" || name == "OWNBUSH_KILLED" || name == "OWNBUSH_OPENLY" || name == "OWNBUSH_LOST")
			return new SKMT_OwnBushEndCase();

		if (InGroup("OWNBUSH", name))
			return new SKMT_OwnBushCase();

		if (InGroup("ENGAGE", name))
			return CreateEngage(name);

		if (name == "HIDE_SIDES")
			return new SKMT_HideSidesCase();

		if (name == "HIDE_SHARE")
			return new SKMT_HideShareCase();

		if (name == "HIDE_PURPOSE")
			return new SKMT_HidePurposeCase();

		if (name == "HIDE_REUSE")
			return new SKMT_HideReuseCase();

		if (name == "HIDE_SPLIT")
			return new SKMT_HideSplitCase();

		if (name == "HIDE_PARTS")
			return new SKMT_HidePartsCase();

		if (name == "HIDE_KNOWN")
			return new SKMT_HideKnownCase();

		if (InGroup("HIDE", name))
			return new SKMT_HideSeenCase();

		if (InGroup("GUNNER", name))
		{
			if (name.StartsWith("GUNNER_ENEMY_"))
				return new SKMT_GunnerEnemyCase();

			return new SKMT_GunnerCase();
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected static SKMT_Case CreateEngage(string name)
	{
		array<string> stops = {"ENGAGE_NO_SPOT", "ENGAGE_ENEMY_GONE", "ENGAGE_NEAR_LATER", "ENGAGE_SHOT_LATER", "ENGAGE_RETURN_FIRE", "ENGAGE_VEHICLE", "ENGAGE_BOARDED", "ENGAGE_JOINED", "ENGAGE_HELD_FIRE", "ENGAGE_SLOW_SEARCH", "ENGAGE_ENDLESS_SEARCH", "ENGAGE_LATE_SPOT", "ENGAGE_LATE_SPOT_LOST", "ENGAGE_LOADING"};
		if (stops.Contains(name))
			return new SKMT_EngageStopCase();

		array<string> events = {"ENGAGE_SNIPED_PLAYER", "ENGAGE_SNIPED_PLAYER_FAR", "ENGAGE_SNIPED_STUCK", "ENGAGE_SNIPED_LATE_SPOT", "ENGAGE_SNIPED_SLOW_SEARCH", "ENGAGE_SNIPED_LATE_SEARCH", "ENGAGE_SNIPED_HIDE_ONLY", "ENGAGE_SNIPED_BUSY", "ENGAGE_SNIPED_PEEK_FLANK", "ENGAGE_SNIPED_NEXT", "ENGAGE_SNIPED_HEAL", "ENGAGE_SNIPED_SEATED"};
		if (events.Contains(name))
			return new SKMT_EngageCoverEventCase();

		if (name.StartsWith("ENGAGE_SNIPED") || name.StartsWith("ENGAGE_SEARCH"))
			return new SKMT_EngageCoverCase();

		return new SKMT_EngageCase();
	}

	//------------------------------------------------------------------------------------------------
	protected static bool InGroup(string group, string name)
	{
		array<string> names = {};
		Names(group, names);
		return names.Contains(name);
	}

	//------------------------------------------------------------------------------------------------
	// NOTE: 名前を || でつないで比べると、多いときに「Formula too complex」でコンパイルが通らない (enforce-script-pitfalls.md)。
	// そのため、組ごとの配列に入れて Contains で見る
	protected static void Names(string group, notnull array<string> names)
	{
		array<string> list = {};
		if (group == "BASIC")
			list = {"SETTINGS", "STATE", "MOVE", "SUPPRESS_RETURN"};
		else if (group == "STAGE")
			list = {"STAGE_GUNSHOT_FAR", "STAGE_GUNSHOT_NEAR", "STAGE_ENEMY_FOUND", "STAGE_SHOT_AT", "STAGE_FIRING", "STAGE_DECAY", "STAGE_DECAY_AT_FIGHT", "STAGE_KEEP", "STAGE_SHOUT", "STAGE_SHOUT_ENEMY", "STAGE_SHOUT_FAR", "STAGE_DESTINATION", "STAGE_DESTINATION_ARRIVED", "STAGE_DESTINATION_OTHER", "STAGE_DESTINATION_PATROL", "STAGE_DESTINATION_AGAIN", "STAGE_DESTINATION_CYCLE", "STAGE_DESTINATION_LATE"};
		else if (group == "VOICE")
			list = {"VOICE_CHECK", "VOICE_COUNT", "EXPOSE_FIRING", "EXPOSE_FIRING_FAR", "EXPOSE_FIRING_UNKNOWN", "EXPOSE_GRENADE", "EXPOSE_SMOKE", "EXPOSE_MOVE", "EXPOSE_RANGE", "EXPOSE_SHOT_AT", "EXPOSE_STAY"};
		else if (group == "VEHICLE")
			list = {"VEHICLE_UNARMED", "VEHICLE_ARMED", "VEHICLE_SMOKE", "VEHICLE_HEAVYSMOKE", "VEHICLE_IGNITING", "VEHICLE_UNARMED_UNSHOT", "VEHICLE_GETOUT", "VEHICLE_DRIVER_WOUNDED", "VEHICLE_IMMOBILE_UNSHOT", "VEHICLE_SHOT_EARLIER", "VEHICLE_ARMED_UNSHOT"};
		else if (group == "ROAD")
			list = {"ROAD_CALM", "ROAD_WARY", "ROAD_STRAIGHT", "ROAD_RISE", "ROAD_FALL", "ROAD_CALMED", "ROAD_SETTLED", "ROAD_TRANSFER", "ROAD_FOLLOW", "ROAD_FOLLOW_VEHICLE", "ROAD_PLAYER", "ROAD_FORMATION", "ROAD_WOUNDED", "ROAD_DEFEND", "ROAD_VEHICLE", "ROAD_NO_SEAT", "ROAD_PREFAB"};
		else if (group == "HIDE")
			list = {"HIDE_GROVE", "HIDE_SIDES", "HIDE_TOWN", "HIDE_BUSH", "HIDE_FIRE_TOWN", "HIDE_FIRE_BUSH", "HIDE_SHARE", "HIDE_PURPOSE", "HIDE_REUSE", "HIDE_SPLIT", "HIDE_PARTS", "HIDE_KNOWN"};
		else if (group == "BOUND")
			list = {"BOUND_AHEAD", "BOUND_OPEN", "BOUND_STOP", "BOUND_FORCED", "BOUND_ENGAGED", "BOUND_WARY", "BOUND_DOWN", "BOUND_PLAYER", "BOUND_TOWN", "BOUND_FAR", "BOUND_PARTS", "BOUND_MOVED", "BOUND_STUCK", "BOUND_SEAT", "BOUND_FLANK", "BOUND_SLOW_SEARCH"};
		else if (group == "ENGAGE")
			list = {"ENGAGE_PREPARE", "ENGAGE_OFF", "ENGAGE_SHOT", "ENGAGE_CLOSE", "ENGAGE_LIMIT", "ENGAGE_CUT_SHORT", "ENGAGE_ORDER", "ENGAGE_FREE", "ENGAGE_PLAYER_FIRED", "ENGAGE_SUPPRESS", "ENGAGE_NO_SPOT", "ENGAGE_ENEMY_GONE", "ENGAGE_NEAR_LATER", "ENGAGE_SHOT_LATER", "ENGAGE_RETURN_FIRE", "ENGAGE_VEHICLE", "ENGAGE_BOARDED", "ENGAGE_JOINED", "ENGAGE_HELD_FIRE", "ENGAGE_SLOW_SEARCH", "ENGAGE_ENDLESS_SEARCH", "ENGAGE_LATE_SPOT", "ENGAGE_LATE_SPOT_LOST", "ENGAGE_LOADING", "ENGAGE_SNIPED", "ENGAGE_SNIPED_AGAIN", "ENGAGE_SNIPED_FLANK", "ENGAGE_SNIPED_GUESSED", "ENGAGE_SNIPED_STALE", "ENGAGE_SNIPED_PLAYER", "ENGAGE_SNIPED_PLAYER_FAR", "ENGAGE_SNIPED_STUCK", "ENGAGE_SNIPED_LATE_SPOT", "ENGAGE_SNIPED_SLOW_SEARCH", "ENGAGE_SNIPED_LATE_SEARCH", "ENGAGE_SNIPED_HIDE_ONLY", "ENGAGE_SNIPED_BUSY", "ENGAGE_SNIPED_PEEK_FLANK", "ENGAGE_SNIPED_NEXT", "ENGAGE_SNIPED_HEAL", "ENGAGE_SNIPED_SEATED", "ENGAGE_SNIPED_LEFT", "ENGAGE_SNIPED_REORDERED", "ENGAGE_SNIPED_ORDER_SOON", "ENGAGE_SNIPED_REVIVED", "ENGAGE_SNIPED_HEARD", "ENGAGE_SNIPED_KNOWN", "ENGAGE_SNIPED_FORCED", "ENGAGE_SNIPED_SUPPRESS", "ENGAGE_SNIPED_OFF", "ENGAGE_SEARCH", "ENGAGE_SEARCH_HOLD"};
		else if (group == "DETOUR")
			list = {"DETOUR_PARTS", "DETOUR_NOTICE", "DETOUR_WHO", "DETOUR_STILL", "DETOUR_FENCE"};
		else if (group == "OWNBUSH")
			list = {"OWNBUSH_SEE", "OWNBUSH_INSIDE", "OWNBUSH_FAR", "OWNBUSH_BEHIND", "OWNBUSH_BESIDE", "OWNBUSH_OFF", "OWNBUSH_WALL", "OWNBUSH_HIDDEN", "OWNBUSH_FLED", "OWNBUSH_LEFT", "OWNBUSH_HOLD", "OWNBUSH_FRIEND", "OWNBUSH_LAUNCHER", "OWNBUSH_GRENADE", "OWNBUSH_MANY", "OWNBUSH_CROWD", "OWNBUSH_UNSEEN", "OWNBUSH_TREE", "OWNBUSH_STUMP", "OWNBUSH_NEARWALL", "OWNBUSH_PRONE", "OWNBUSH_GRASS", "OWNBUSH_CROUCHED", "OWNBUSH_SMOKE", "OWNBUSH_SMOKEONLY", "OWNBUSH_SEATED", "OWNBUSH_RIDING", "OWNBUSH_KILLED", "OWNBUSH_OPENLY", "OWNBUSH_LOST"};
		else if (group == "RELOAD")
			list = {"RELOAD_KEEP", "RELOAD_OFF", "RELOAD_DRY", "RELOAD_AGAIN", "RELOAD_REFILL", "RELOAD_SWING", "RELOAD_ROCKING", "RELOAD_TILT", "RELOAD_KILLED", "RELOAD_EMPTIED", "RELOAD_LEFT", "RELOAD_MOVED", "RELOAD_ORDER", "RELOAD_BOARD", "RELOAD_HEAL", "RELOAD_STAY", "RELOAD_HIDDEN", "RELOAD_SPARE", "RELOAD_LIGHT", "RELOAD_BELT"};
		else if (group == "AIM")
			list = {"AIM_CAP", "AIM_OFF", "AIM_NORMAL"};
		else if (group == "WEAKSPOT")
			list = {"ARMORMAP_POWER", "ARMORMAP_RULES", "ARMORMAP_LINE", "ARMORMAP_LIGHT", "ARMORMAP_WRECK", "ARMORMAP_QUEUE", "WEAKSPOT_SIDE", "WEAKSPOT_GUNNER", "WEAKSPOT_SPREAD", "WEAKSPOT_FRONT", "WEAKSPOT_COVER", "WEAKSPOT_OFF"};
		else if (group == "AMMO")
			list = {"AMMO_RULES", "AMMO_LIGHT", "AMMO_ARMORED", "AMMO_OFF"};
		else if (group == "CROWD")
			list = {"CROWD_RULES", "CROWD_FIRE", "CROWD_HIDDEN", "CROWD_HOLD", "CROWD_UNSAFE", "CROWD_ORDER", "CROWD_OFF"};
		else if (group == "GUNNER")
			list = {"GUNNER_STAY", "GUNNER_LEADER", "GUNNER_STAY_NEAR", "GUNNER_SMOKE", "GUNNER_HEAVYSMOKE", "GUNNER_IGNITING", "GUNNER_BURN_LATER", "GUNNER_LEAVE", "GUNNER_LEADER_LEAVE", "GUNNER_LEAVE_SHORT", "GUNNER_REPAIRED", "GUNNER_OUT_REJOIN", "GUNNER_WAIT_NEAR", "GUNNER_WARY", "GUNNER_ORDER_OUT", "GUNNER_OTHER_SENDER", "GUNNER_ENEMY_FRONT", "GUNNER_ENEMY_REAR"};

		names.InsertAll(list);
	}
}
