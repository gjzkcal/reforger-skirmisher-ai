# Workshop に載せる内容

Workbench の「Publish Project」の画面に入れる値。機能や設定を変えたら、説明のページと一緒に直す。上げる手順は、[開発の手引き](../development.md) の「Workshop に上げる」。

| 項目 | 値 |
|---|---|
| 名前 | Skirmisher AI |
| プレビュー画像 | `docs/workshop/preview.png`。元は、同じ場所の `preview.svg` |
| 分類 (Category) | `SYSTEMS` |
| 版 | CHANGELOG のいちばん新しい見出しと同じ番号 |
| 公開範囲 | Unlisted (検索に出ない)。初めは Public になっている。一般に公開するときに Public にする |
| ライセンス | APL-SA。初めは APL になっている |

## 概要 (Summary)

```text
AI soldiers keep off roads, stay quiet, and take cover before they open fire. For existing PvE scenarios.
```

## 説明 (Description)

画面で書式が効くかを確かめていないので、記号に頼らない文章にしている。

```text
TEST VERSION. This mod is still being tested, and distances and timings may change.

Skirmisher AI makes AI soldiers move and fight with more caution. It adds no items and changes no loadouts, squads or waypoints, and you do not need to edit a scenario to use it.

WHAT CHANGES

Vehicles: The crew of an unarmed vehicle no longer gets out just because it notices an enemy. It stays in until the vehicle or someone in it is shot. Smoke alone no longer makes a crew get out; it leaves when the vehicle is about to catch fire. When an armed vehicle can no longer move, its gunner usually stays at the gun while the enemy is near. In tanks with an autoloader, which only other mods add, the gunner keeps aiming at an armored vehicle while the next round is loaded. Vehicle gunners also miss some modded vehicles by less, and aim at the ammunition, gunner's seat, fuel or engine of an armored vehicle when they have a clearly better chance of hitting it. If their vehicle has a separate gun for each type of shell, they pick the shell that suits the target's armor. Where a mod puts a cannon and missiles on the same turret, they save the missiles for targets the cannon cannot deal with.

Voice: Squads stay quiet until the enemy is likely to know where they are. Cries of pain are not affected.

Movement: Squads that expect contact keep off roads, spread out and keep their weapons raised. When the enemy seems near, they move from one hiding place to the next, so they take longer to arrive. A soldier who gets stuck on an obstacle while moving alone is led around it where possible.

Engagement: Squads that have not been noticed move into cover and open fire together. When an unseen shooter takes down a squad member, the squad hides and searches. Soldiers can see and shoot through a bush right next to them.

Some of these work differently in squads that have a player in them or are commanded by one.

WHAT STAYS THE SAME

Once both sides are shooting, soldiers fight much as they do in the base game. Aim and reaction time are not adjusted, except that vehicle gunners miss some modded vehicles by less and may pick a better spot to aim at on armored vehicles. Squads act only on what they have seen, heard or been told. Waypoints are never removed or reordered, but an AI squad that is hiding or preparing to fire may finish that before it follows a newly added one.

SETTINGS

All four features are on by default. To switch one off, set it to 0 under game > gameProperties > missionHeader in the server's config.json, then restart the server:
m_bSKM_Vehicle, m_bSKM_Voice, m_bSKM_Movement, m_bSKM_Engagement

COMPATIBILITY

Tested with Arma Reforger 1.9.0.42 on a Windows dedicated server. Not tested on Linux servers or consoles yet.

Use it as the only AI behaviour mod on the server. Running it together with other AI overhaul mods is not supported.

GUIDE, KNOWN LIMITS AND PROBLEM REPORTS (English / 日本語)

https://gjzkcal.github.io/reforger-skirmisher-ai/
https://github.com/gjzkcal/reforger-skirmisher-ai
```
