# Ship Customization

<!-- description of ship_customization -->
Players can change the lights and the engine of their ship at a base.
<!-- end -->

## Lights

1. `/lights` lists the lights of the ship, with numbers.
2. `/lights options` lists what there is to choose from.
3. `/lights change 1-3 SmallRed` changes the lights 1 and 3, for example. `all` instead of the numbers changes all of them.

By default, players can choose from all lights of the game. With **Options**, you decide which ones there are.

## Engines

`/engine` shows which engines the ship can have, and `/engine change 2` changes it. This also changes the sound and the color of the trail.

An engine can only be changed to another one of the same group in **Groups**. The groups from the start are for the engines of the game, so that no ship gets an engine that is too strong for it. If your mod has its own engines, put those into a group that are equally strong.

If an engine is in a group and in **Not offered**, nobody can choose it, but players who have it can still change to another one of the group. For example, this can be an engine that only the ships for beginners should have.

Players have to log out and in again to see the change. To give them a reason to visit a certain base, choose it under **Bases**.

## For Other Plugins

Plugins can ask what players can change and what it costs, so that they don't need settings of their own for it. One for a website could show the same engines as `/engine`:

```cpp
#include "../ship_customization/ShipCustomization.hpp"

using Plugins::ShipCustomization::ShipCustomizationCommunicator;

if (const auto* ships = static_cast<ShipCustomizationCommunicator*>(PluginCommunicator::ImportPluginCommunicator(ShipCustomizationCommunicator::pluginName)))
	const std::vector<uint> engines = ships->GetEngineOptions(CreateID("ge_gf4_engine_01"));
```

`ShipCustomization.hpp` explains all functions. They only answer questions, and don't change a ship.

## Commands

<!-- commands of ship_customization -->
### For players

| Command | What it does |
| --- | --- |
| `/lights` | Lists the lights of your ship. |
| `/lights options [page]` | Lists the lights that you can change to, and what a change costs. |
| `/lights change <number> <light>` | Changes lights of your ship. Type a number that /lights shows, several like 1-2-3, or all. Log out for this to take effect. |
| `/engine` | Shows the engine of your ship, and those that you can change it to. |
| `/engine change <number>` | Changes the engine. The number is the one that /engine shows. Log out for this to take effect. |
<!-- end -->

## Settings

<!-- settings of ship_customization -->
These are in the file `config/ship_customization.json`, and in the window under *Settings* > *Ship Customization*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Bases**<br>`bases` | The bases where ships can be changed. If this is empty, it is possible on all of them. | nothing |
| **Lights**<br>`lights` | The lights that players can change, and what it costs. | see below |
| **Engines**<br>`engines` | The engines that players can change, and what it costs. | see below |
| **Show intro**<br>`showIntro` | Tells players about it when they dock at such a base. | `false` |
| **Intro lines**<br>`introLines` | What they are told. | `You can change the lights and the engine of your ship here.`, `Type /lights options or /engine in the chat to see what you can choose.` |

### Lights

`lights`: The lights that players can change, and what it costs.

| Setting | What it does | Default |
| --- | --- | --- |
| **Options**<br>`options` | The lights that players can choose. If this is empty, all lights of the game are added. | `SmallWhite`, `SmallOrange`, `SmallYellow`, `SmallGreen`, `SmallBlue`, `SmallRed` and 7 more |
| **Cost**<br>`cost` | What it costs to change a light, in credits. | `0` |
| **Per page**<br>`perPage` | How many lights /lights options shows at a time. At least 1. | `24` |

### Engines

`engines`: The engines that players can change, and what it costs.

| Setting | What it does | Default |
| --- | --- | --- |
| **Groups**<br>`groups` | An engine can only be changed to another one of the same group. The names of the groups are only for you. It has a list with these two columns: Group, Engines. | `Freighters`: `ge_bwfr_engine_01`, `ge_lfr_engine_01`, `ge_bfr_engine_01`, `ge_kfr_engine_01`, `ge_rfr_engine_01`, `ge_pfr_engine_01`<br>`Heavy fighters`: `ge_gf5_engine_01`, `ge_gf6_engine_01`, `ge_bwe_engine_01`, `ge_bwe2_engine_01`, `ge_coe_engine_01`, `ge_coe2_engine_01` and 8 more<br>`Light fighters`: `ge_gf1_engine_01`, `ge_gf2_engine_01`, `ge_gf3_engine_01`, `ge_gf4_engine_01`, `ge_bwf_engine_01`, `ge_cof_engine_01` and 6 more |
| **Not offered**<br>`notOffered` | Engines of these groups that players can't choose. A ship that already has one can still change it to another one of the group. | nothing |
| **Cost**<br>`cost` | What it costs to change the engine, in credits. | `0` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "bases": [],
    "engines": {
        "cost": 0,
        "groups": {
            "Freighters": [
                "ge_bwfr_engine_01",
                "ge_lfr_engine_01",
                "ge_bfr_engine_01",
                "ge_kfr_engine_01",
                "ge_rfr_engine_01",
                "ge_pfr_engine_01"
            ],
            "Heavy fighters": [
                "ge_gf5_engine_01",
                "ge_gf6_engine_01",
                "ge_bwe_engine_01",
                "ge_bwe2_engine_01",
                "ge_coe_engine_01",
                "ge_coe2_engine_01",
                "ge_bhe_engine_01",
                "ge_bhe2_engine_01",
                "ge_le_engine_01",
                "ge_be_engine_01",
                "ge_ke_engine_01",
                "ge_re_engine_01",
                "ge_pe_engine_01",
                "ge_oe_engine_01"
            ],
            "Light fighters": [
                "ge_gf1_engine_01",
                "ge_gf2_engine_01",
                "ge_gf3_engine_01",
                "ge_gf4_engine_01",
                "ge_bwf_engine_01",
                "ge_cof_engine_01",
                "ge_bhf_engine_01",
                "ge_lf_engine_01",
                "ge_bf_engine_01",
                "ge_kf_engine_01",
                "ge_rf_engine_01",
                "ge_pf_engine_01"
            ]
        },
        "notOffered": []
    },
    "introLines": [
        "You can change the lights and the engine of your ship here.",
        "Type /lights options or /engine in the chat to see what you can choose."
    ],
    "lights": {
        "cost": 0,
        "options": [
            "SmallWhite",
            "SmallOrange",
            "SmallYellow",
            "SmallGreen",
            "SmallBlue",
            "SmallRed",
            "SlowSmallPurple",
            "SlowSmallWhite",
            "SlowSmallBlue",
            "SlowSmallYellow",
            "SlowSmallGreen",
            "SlowSmallOrange",
            "SlowSmallRed"
        ],
        "perPage": 24
    },
    "showIntro": false
}
```

</details>
<!-- end -->
