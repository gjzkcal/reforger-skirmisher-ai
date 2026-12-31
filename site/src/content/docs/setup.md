---
title: Install and configure
description: How to add Skirmisher AI to a server, switch features off, and check that it is running.
---

## Install

The mod is on the [Workshop](https://reforger.armaplatform.com/workshop/6B2E8D41A7C35F90) as a test version. It is unlisted, so it does not appear in searches. The mod ID is `6B2E8D41A7C35F90`.

To add it to a dedicated server:

1. Open the server's `config.json`.
2. Add the mod to `mods` inside `game`. If the list already has other mods, add this one to it.
3. Restart the server. It downloads the mod when it starts.

```json
{
  "game": {
    "mods": [
      {
        "modId": "6B2E8D41A7C35F90",
        "name": "Skirmisher AI"
      }
    ]
  }
}
```

The server uses the newest version. To stay on one version, add `"version"` next to the name:

```json
{
  "modId": "6B2E8D41A7C35F90",
  "name": "Skirmisher AI",
  "version": "0.1.0"
}
```

### Try the development version

To try the current code on a Windows PC with Arma Reforger from Steam:

1. Download the code from [GitHub](https://github.com/gjzkcal/reforger-skirmisher-ai).
2. Double-click `tools\play.bat`.

The game starts with the mod loaded and opens Game Master on Arland. Place some squads and watch how they move. This uses the diagnostic build that comes with the game.

If the game is not in Steam's default folder, set the environment variable `SKM_GAME_DIR` to its folder first. The game cannot start while the same Steam account is running Arma on another PC.

## Switch features off

Every feature is on by default. To switch one off:

1. Open the server's `config.json`.
2. Find `game`, then `gameProperties` inside it.
3. Add the setting under `missionHeader`, with the value `0`.
4. Restart the server.

This example switches off the voice feature only. If the file already has `game`, for example with `mods`, add `gameProperties` inside it. Do not write a second `game`.

```json
{
  "game": {
    "gameProperties": {
      "missionHeader": {
        "m_bSKM_Voice": 0
      }
    }
  }
}
```

| Setting | What it controls |
|---|---|
| `m_bSKM_Vehicle` | [Vehicles](../features/#vehicles): crews stay in their vehicles, gunners aim at the vulnerable parts and the gunner's seat of armored vehicles, keep their target while an autoloader works, hold fire until the gun points near the target while their own vehicle moves or turns quickly, and miss some modded vehicles by less |
| `m_bSKM_Voice` | [Voice](../features/#voice): soldiers stay quiet until found |
| `m_bSKM_Movement` | [Movement](../features/#movement): squads avoid roads, move between hiding places, and get around obstacles |
| `m_bSKM_Engagement` | [Engagement](../features/#engagement): squads take cover before firing, hide from unseen shooters, and shoot through their own bush |

Leave out the features you want to keep. A feature you do not list follows the scenario.

If a scenario has switched a feature off, write `1` to switch it back on.

The mod compares your value with the scenario the server starts with. If they differ, your value is also used for later scenarios. If they are the same, your setting counts as not listed, and later scenarios use their own value.

## Check that it is running

Look in the server log (`console.log`) for the line that contains `SKM,START`:

```text
SKM,START,vehicle=1,voice=0,movement=1,engagement=1
```

`1` means on, `0` means off. If there is no such line, the mod is not loaded.

:::caution
The server does not report a misspelled setting name. If a feature stays on after you switched it off, check the spelling against the table above.
:::

## For scenario makers

The same settings are in the scenario's mission header, in the **Skirmisher AI** category. Use them to switch a feature off for one scenario. A value in the server's `config.json` takes priority, except in the case described [above](#switch-features-off).
