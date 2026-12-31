---
title: Compatibility and help
description: Using Skirmisher AI with other mods, known limits, and how to report a problem.
---

## Other mods

- **Other AI behaviour mods:** not supported. Use Skirmisher AI as the only one on the server.
- **Weapons, factions, vehicles, and ACE:** the mod is meant to work alongside these. Combinations have not been tested yet.

## Game version

The mod is tested with Arma Reforger 1.9.0.42 on a Windows dedicated server. It has not been tested on Linux servers or consoles yet.

The [changelog](https://github.com/gjzkcal/reforger-skirmisher-ai/blob/main/CHANGELOG.md) lists what changed in each version of the mod.

## Server load

In tests with about 120 AI soldiers, the mod raised the load on the server's busiest CPU thread by up to about 3 percentage points. The tests ran on a development PC with no players connected and used a slower, diagnostic build of the server, so your numbers will differ.

Vehicles, road avoidance, squads with players, and larger numbers of AI have not been measured.

## Known limits

- **Open fields are not avoided.** Squads keep off roads, but do not look for a way around open ground.
- **Some soldiers still touch the road.** When a road runs straight to the destination, the squad leader walks beside it, and part of the squad may walk on it.
- **No covering fire while moving.** The whole squad moves at once.
- **No role-based behaviour.** The mod adds nothing specific for machine gunners, anti-tank soldiers or medics.
- **Soldiers in a bush do not notice new enemies through it.** They see through the bush only after they have noticed the enemy, as described under [Engagement](../features/#engagement).
- **Gunners do not always stay or fire.** In a disabled vehicle, a gunner may leave the gun when the enemy is where the gun cannot turn, as in the base game. In rare cases a gunner stays but does not fire.
- **Gunners hardly fire while their vehicle spins.** If a vehicle keeps turning faster than its turret can, the gun never points at the target, so the gunner holds fire.
- **Some soldiers can still get stuck.** The mod cannot lead a soldier out of a place that needs climbing or a ladder, and may fail at long walls or when a soldier is caught on an object.
- **New waypoints may have to wait.** An AI squad that is hiding, or preparing to open fire, finishes that before it follows a waypoint added by the scenario or a Game Master. Forced orders are followed at once.

## Report a problem

Open an [issue on GitHub](https://github.com/gjzkcal/reforger-skirmisher-ai/issues/new/choose), in English or Japanese. Please include:

- what happened, and what you expected
- the scenario and map
- the version of the mod, and the other mods on the server
- the `SKM,START` line from the server log
- whether it still happens with the feature [switched off](../setup/#switch-features-off)

:::caution
Issues are public. A full server log can contain player names and IP addresses, so paste only the lines that matter.
:::
