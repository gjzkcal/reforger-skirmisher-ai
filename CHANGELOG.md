# Changelog

[日本語](CHANGELOG.ja.md)

All notable changes for people who use the mod are listed here. The [guide](https://gjzkcal.github.io/reforger-skirmisher-ai/) explains each feature in detail. The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and version numbers follow [Semantic Versioning](https://semver.org/).

The first number goes up only when you may have to change your server settings. Until 1.0.0, the second number goes up instead.

## [Unreleased]

### Added

- **Engagement:** Soldiers can see and shoot through a bush right next to them. They no longer lose sight of an enemy in the open because of the leaves they hide behind. When that enemy takes cover, they keep firing for a short time at the place where they last saw them.
- **Vehicles:** Gunners of tanks with an autoloader keep aiming at an armored vehicle while the next round is loaded. They no longer drop the target after every shot, so they fire again a little sooner. The base game has no such tank, so you will only notice this with mods that add one.
- **Vehicles:** Gunners in vehicles no longer miss by wide margins as often when they shoot at certain vehicles from other mods, such as some tanks. Accuracy against the base game's vehicles, and against soldiers, does not change.
- **Vehicles:** Gunners in vehicles aim at the ammunition, gunner's seat, fuel or engine of an armored vehicle when their round can reach it and that spot is clearly easier to hit than the one they would normally aim at. You will notice it most when they shoot at the side of a vehicle.
- **Vehicles:** Gunners pick the shell that suits the target when their vehicle has a separate gun for each type of shell, such as the LAV-25. They fire explosive shells at vehicles without armor and at armor those shells can get through, and armor-piercing shells at anything tougher.
- **Vehicles:** Gunners save their missiles for tough targets. If a cannon on the same turret can deal with the target, they use the cannon instead. The base game has no vehicle with both, so you will only notice this with mods that add one.
- **Vehicles:** Tank gunners fire the main gun at infantry within 250 m when three or more enemies are close enough together for one shell to hit them all. They do not fire it while friendly troops are near, and they keep a quarter of the shells for vehicles. When a squad lays down suppressive fire on its own, they use the machine gun. The base game has no tank, so you will only notice this with mods that add one.

## [0.1.0] - 2026-12-28

Tested with Arma Reforger 1.9.0.42.

### Added

- **Vehicles:** The crew of an unarmed vehicle stays in when it notices an enemy, until the vehicle or someone in it is shot. Smoke alone no longer makes a crew get out; it leaves when the vehicle is about to catch fire. When an armed vehicle can no longer move, its gunner usually stays at the gun while the enemy is near.
- **Voice:** Squads stay quiet until the enemy is likely to know where they are.
- **Movement:** Squads that expect contact keep off roads, move in a staggered column and keep their weapons raised. When the enemy seems near, they move from one hiding place to the next, so they take longer to arrive. A soldier who gets stuck on an obstacle while moving alone is led around it where possible.
- **Engagement:** Squads that have not been noticed move into cover and open fire together, after waiting 15 seconds at most. When an unseen shooter takes down a squad member, the squad hides and searches.
- **Settings:** Each of these four groups can be switched off in the scenario or in the server's `config.json`.

Some of these work differently in [squads with a player](https://gjzkcal.github.io/reforger-skirmisher-ai/features/#squads-you-command). For example, their voices are the same as in the base game.

[Unreleased]: https://github.com/gjzkcal/reforger-skirmisher-ai/compare/v0.1.0...main
[0.1.0]: https://github.com/gjzkcal/reforger-skirmisher-ai/releases/tag/v0.1.0
