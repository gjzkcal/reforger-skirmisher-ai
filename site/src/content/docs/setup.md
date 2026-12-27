---
title: Install and configure
description: How to add Skirmisher AI to a server, switch features off, and check that it is running.
---

## Install

:::note[Not on the Workshop yet]
The mod ID and the installation steps will be added here when the mod is published.
:::

To try the current development version on a Windows PC with Arma Reforger from Steam:

1. Download the code from [GitHub](https://github.com/gjzkcal/reforger-skirmisher-ai).
2. Double-click `tools\play.bat`.

The game starts with the mod loaded and opens Game Master on Arland. Place some squads and watch how they move. This uses the diagnostic build that comes with the game.

If the game is not in Steam's default folder, set the environment variable `SKM_GAME_DIR` to its folder first. The game cannot start while the same Steam account is running Arma on another PC.

## Switch features off

:::note
These steps are for servers that load the mod from the Workshop, so you can use them once it is published. They have not been tried with a Workshop copy yet.
:::

Every feature is on by default. To switch one off:

1. Open the server's `config.json`.
2. Find `game`, then `gameProperties` inside it.
3. Add the setting under `missionHeader`, with the value `0`.
4. Restart the server.

This example switches off the voice feature only:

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
| `m_bSKM_Vehicle` | [Vehicles](../features/#vehicles): crews stay in their vehicles |
| `m_bSKM_Voice` | [Voice](../features/#voice): soldiers stay quiet until found |
| `m_bSKM_Movement` | [Movement](../features/#movement): squads avoid roads, move between hiding places, and get around obstacles |
| `m_bSKM_Engagement` | [Engagement](../features/#engagement): squads take cover before firing, and hide from unseen shooters |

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
