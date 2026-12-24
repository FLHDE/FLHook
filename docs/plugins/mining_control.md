# Mining Control

<!-- description of mining_control -->
Changes how much players get from mining. It can depend on their ship, equipment and reputation, and fields can run out.
<!-- end -->

For each hit, the amount of ore is these things multiplied with each other:

- what the field has in the files of the game
- the **Multiplier**
- the bonus of the zone, which is 0.25 for zones that are not in the list
- the bonus of the player, which is 0.5 for players without one
- how full the zone is, from 0 to 1
- a random number from 0 to 1

So players get a lot less than usual at first. Raise the **Multiplier** until it feels right.

## Fields That Run Out

Everything that is mined is taken out of the **Maximum reserve** of the zone, and the **Recharge rate** is added each minute. The emptier a zone is, the less players get, so it is better for them to look for another field.

## Bonuses for Miners

A player gets a bonus if they have the faction, one of the ships and all of the equipment in it, and mine with one of the guns. Add an entry for each kind of ore.

Miners with a bonus can also mine for somebody else: If they have targeted a player within 1000 metres, that player gets the ore. This is how a freighter can collect the ore of several miners.

## Finding Out What Is Wrong

Set the **Debug level** to 1, and undock as an admin. Then you see for each hit how the amount is worked out. `.printminezones` writes all fields and what they contain to the console. Players who mine faster than they should be able to are in `logs\FLHook.log`.

## Commands

<!-- commands of mining_control -->
### For admins

| Command | What it does | Right |
| --- | --- | --- |
| `.printminezones` | Shows all zones in which something can be mined. | superadmin |
<!-- end -->

## Settings

<!-- settings of mining_control -->
These are in the file `config/mining_control.json`, and in the window under *Settings* > *Mining Control*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Multiplier**<br>`multiplier` | The amount of ore is multiplied by this everywhere. | `1` |
| **Player bonuses**<br>`playerBonuses` | How much some factions, ships or guns get. | see below |
| **Zone bonuses**<br>`zoneBonuses` | How much there is in some zones. | see below |
| **Debug level**<br>`debugLevel` | Shows admins how the amount of ore is worked out. 0 switches it off, and 2 shows more than 1. From 0 to 2. | `0` |

### Player bonuses

`playerBonuses`: How much some factions, ships or guns get. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Loot**<br>`loot` | The ore that this bonus is for. | `commodity_gold` |
| **Multiplier**<br>`multiplier` | What the amount of ore is multiplied by. Players without a bonus have 0.5. | `0.5` |
| **Faction**<br>`faction` | Only players of this faction get the bonus. If this is empty, everyone can get it. | `li_n_grp` |
| **Ships**<br>`ships` | Only these ships get the bonus. If this is empty, all do. | `ge_fighter` |
| **Equipment**<br>`equipment` | The ship must have all of these mounted. This can be empty. | `ge_s_scanner_01` |
| **Guns**<br>`guns` | The bonus is only for ore that is mined with one of these guns. | `li_gun01_mark01` |

### Zone bonuses

`zoneBonuses`: How much there is in some zones. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Zone**<br>`zone` | The asteroid field. The command .printminezones shows what each has. | `Zone_Li01_Pittsburgh_debris_001` |
| **Multiplier**<br>`multiplier` | What the amount of ore is multiplied by. Zones that are not in the list have 0.25. | `0.25` |
| **Replacement loot**<br>`replacementLoot` | Players get this instead of what the zone usually has. This can be empty. | nothing |
| **Maximum reserve**<br>`maximumReserve` | The most ore that can be in the zone. The less is left, the less players get. | `100000` |
| **Recharge rate**<br>`rechargeRate` | How much ore is added to the zone each minute. | `50` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "debugLevel": 0,
    "multiplier": 1.0,
    "playerBonuses": [
        {
            "equipment": [
                "ge_s_scanner_01"
            ],
            "faction": "li_n_grp",
            "guns": [
                "li_gun01_mark01"
            ],
            "loot": "commodity_gold",
            "multiplier": 0.5,
            "ships": [
                "ge_fighter"
            ]
        }
    ],
    "zoneBonuses": [
        {
            "maximumReserve": 100000.0,
            "multiplier": 0.25,
            "rechargeRate": 50.0,
            "replacementLoot": "",
            "zone": "Zone_Li01_Pittsburgh_debris_001"
        }
    ]
}
```

</details>
<!-- end -->
