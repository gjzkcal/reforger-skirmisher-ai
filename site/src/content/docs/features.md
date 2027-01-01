---
title: Features
description: What each group of features changes, compared with the AI in the base game.
---

There are four groups of features. All are on by default, and each can be [switched off](../setup/#switch-features-off).

How a squad moves depends on how alert it is.

| Alert level | A squad gets here when |
|---|---|
| Calm | Nothing has happened. The squad moves as in the base game |
| Wary | It hears distant gunfire, or its destination is near a place where friendly troops are fighting |
| Contact near | It hears gunfire close by, notices an enemy, hears a nearby friendly squad come under fire, or gets close to a fight it is heading for |
| Engaged | It is shot at, or opens fire |

When nothing more happens, the level drops one step at a time. It takes about 14 minutes to go from engaged to calm.

The voice and vehicle features, taking cover before opening fire, and getting around obstacles also work while a squad is calm.

## Vehicles

| Base game | With the mod |
|---|---|
| The crew of an unarmed vehicle gets out when it notices an enemy nearby | The crew stays in until the vehicle or someone in it is shot |
| The crew gets out when the vehicle starts to smoke | The crew stays in until the vehicle is about to catch fire |
| Everyone gets out of a vehicle that can no longer move, including the gunner | The gunner of an armed vehicle stays at the gun while the enemy is near. The others get out and carry on |
| Vehicle gunners aim at fixed points on an armored vehicle, whichever way it faces | They aim at its ammunition, gunner's seat, fuel or engine when their round can get through the armor there and that spot is clearly easier to hit |
| Vehicle gunners fire the same type of shell first at trucks and at armored vehicles | They fire explosive shells at vehicles without armor and at armor those shells can get through, and armor-piercing shells at anything tougher |
| Tank gunners fire the machine gun at infantry in the open, however many there are | They fire the main gun when one shell can hit three or more enemies and no friendly troops are near |
| The gunner of a tank with an autoloader drops the target after every shot and has to aim again | The gunner keeps aiming at an armored vehicle while the next round is loaded |
| Vehicle gunners often miss by wide margins when the target vehicle has very large aim points | Their aim strays no further than it would against a base game vehicle |

A gunner who stays in a vehicle that can no longer move is told to get out when the vehicle is about to burn, or when things have calmed down and the squad has moved on. A gunner may still [leave the gun in some cases](../help/#known-limits).

The crew leaves as in the base game if the driver is wounded, or if the AI cannot drive the vehicle, such as a helicopter.

When vehicle gunners pick the gunner's seat, they do so whether or not anyone is in it, because they cannot tell from outside.

The last three rows only matter with mods that add vehicles. The base game has no tanks, and none of its vehicles has such large aim points.

A tank gunner counts enemies on foot who are in sight or were seen in the last 10 seconds. Enemies behind a bush count, but not those behind something solid that stops the blast. How far a shell reaches depends on its explosive charge and fragments, and the gunner does not fire the main gun while friendly troops, including players, are within twice that distance. Friendly troops inside an armored vehicle do not count. Infantry more than 250 m away still gets the machine gun. The gunner keeps a quarter of each type of shell for vehicles and goes back to the machine gun once the rest is gone. If the machine gun is completely out of ammunition, the gunner uses the main gun on any infantry, as in the base game, but still not near friendly troops.

When a squad decides to lay down suppressive fire, its tank gunners use the machine gun, and do not take part if it is empty. If you order them to suppress a spot, they pick their weapon as in the base game.

Some tanks from other mods keep all their shells in one gun. Their gunners use the main gun on infantry only when an explosive shell is already loaded, and they do not keep any back for vehicles.

Gunners can only choose between shells in vehicles that have a separate gun for each type, such as the LAV-25 and some vehicles from other mods. If a mod adds a vehicle with a cannon and missiles on the same turret, the gunner saves the missiles for targets the cannon cannot deal with.

Gunners aim and pick shells as in the base game for a short while after a new type of armored vehicle appears, and they aim as in the base game when no better spot is in reach, as is often the case from the front.

## Voice

| Base game | With the mod |
|---|---|
| Soldiers call out contacts and orders before the enemy has noticed them | A squad stays quiet until it is shot at, or fires with an enemy close enough to locate the sound |

A squad goes quiet again after it has moved about 50 m away, or when most of it has stayed hidden for 30 seconds. Cries of pain and death are not affected.

## Movement

| Base game | With the mod |
|---|---|
| Squads walk along roads with their weapons lowered | From **wary** upwards, squads keep off roads, spread out in a staggered column and keep their weapons raised |
| Squads walk straight to their destination in formation | At **contact near**, squads move from one hiding place to the next, stop for a few seconds, and watch the direction of the enemy |
| A soldier moving alone can get stuck against a wall | The soldier is led around the obstacle, [where possible](../help/#known-limits) |

Squads cross a road or a bridge when there is no other way. An AI squad that escorts a player walks where the player walks, as in the base game.

Moving between hiding places takes longer. In one test over about 160 m, a squad took 73 to 78 seconds instead of 43. A scenario that depends on arrival times may need some slack.

## Engagement

| Base game | With the mod |
|---|---|
| Soldiers open fire as soon as they see an enemy | A squad that has not been noticed first moves into cover with a line of fire, then opens fire together. It waits 15 seconds at most |
| When an unseen shooter drops someone, the squad does not hide as a whole | The whole squad hides from the direction of the shots, and soldiers take turns looking for the shooter |
| Soldiers behind a bush lose sight of the enemy, and have to leave the bush to shoot | Soldiers see and shoot through a bush within about 2 m of them. If the enemy takes cover, they keep firing at the last seen position for a short time |

A squad does not wait if it is shot at, if the enemy is within 50 m, or if the target is a vehicle or an aircraft.

Only a bush, or a young tree about as tall as a bush, right next to the soldier is see-through. Walls, large trees, tree stumps, smoke from grenades and shells, and bushes farther away still block the view, and so does tall grass in most cases. The enemy sees the soldier no better than before.

## Squads you command

Your orders come first. Some features work differently in a squad that has a player in it, or is commanded by one.

| Feature | In your squad |
|---|---|
| Voice | Same as the base game |
| Gunner staying in a disabled vehicle | Same as the base game: the gunner gets out |
| Keeping off roads | When you order a move. While the squad follows you, it walks where you walk |
| Waiting to open fire | The squad waits, but opens fire at once when you do. If you order it to fire at will, it does not wait |
| Hiding from an unseen shooter | The squad hides, but obeys a new move order at once. The stop order does not end hiding |

:::caution[Not checked with real players yet]
Some of these rules were tested on a dedicated server with simulated players. The voice and gunner rules have not been tested. If something does not work as described, please [report it](../help/#report-a-problem).
:::
