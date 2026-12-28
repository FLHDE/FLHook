# Solar Control

<!-- description of solar_control -->
Admins can create stations and other objects in space. It also lets players dock at Nomad airlocks, and adds the loadouts that stations from missions lack.
<!-- end -->

A solar is anything in space that doesn't fly: stations, weapon platforms, docking rings or wrecks. They are gone when the server restarts, so use **Startup solars** for those that should always be there.

First describe the solars under *Settings* > *Solar Control*. Then, in the game:

1. `.solarcreate 1 example` creates the solar called `example` next to you.
2. `.solarformationcreate example` creates several at once, as they are placed in **Formations**.
3. `.solardestroy` destroys all solars that were created.

If players should be able to dock at a solar, choose a **Base** for it. This has to be one that exists in the game.

## Base Redirects

With these, players come out somewhere else than where they have docked. This way, a base can be used for something that isn't a place in space, for example as the entrance to a hidden system.

## Other Plugins

[Startup Solars](startup_solars.md) places formations at random, and [Wave Defence](wave_defence.md) uses solars as enemies. This plugin also sends the loadouts of stations in missions to the players, which the game forgets to do.

## Commands

<!-- commands of solar_control -->
### For admins

| Command | What it does | Right |
| --- | --- | --- |
| `.solarcreate <count> <solar name>` | Creates solars next to you. Only works in the game. | superadmin |
| `.solarformationcreate <formation name>` | Creates a formation of solars next to you. Only works in the game. | superadmin |
| `.solardestroy` | Destroys all solars that were created. | superadmin |
<!-- end -->

## Settings

<!-- settings of solar_control -->
These are in the file `config/solar_control.json`, and in the window under *Settings* > *Solar Control*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Solars**<br>`solars` | The solars that admins can create with .solarcreate, and that other plugins use. | see below |
| **Startup solars**<br>`startupSolars` | The solars that appear when the first player logs in after the start of the server. | see below |
| **Formations**<br>`formations` | Groups of solars that admins can create with .solarformationcreate. | see below |
| **Base redirects**<br>`baseRedirects` | Players who have docked at the first base get to the second one when they leave. It has a list with these two columns: From, To. | `intro1_base`: `intro2_base` |
| **Airlock dock range**<br>`airlockDockRange` | How close players must be to an airlock to dock at it, in metres. | `1000` |

### Solars

`solars`: The solars that admins can create with .solarcreate, and that other plugins use. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Solar** | The name of the entry in the file. | `example` |
| **Archetype**<br>`archetype` | What it looks like. | `largestation1` |
| **Loadout**<br>`loadout` | What is mounted on it, for example lights and weapons. This can be empty. | nothing |
| **Faction**<br>`faction` | Who it belongs to. This can be empty. | nothing |
| **Name ID**<br>`nameId` | Its name. The button searches in all texts of the game. | `197808` |
| **Base**<br>`base` | The base that players get to if they dock at it. This can be empty. | nothing |
| **Pilot**<br>`pilot` | How well it fights, if it has weapons. This can be empty. | nothing |

### Startup solars

`startupSolars`: The solars that appear when the first player logs in after the start of the server. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Solar**<br>`solar` | One of the solars from the settings. | `example` |
| **System**<br>`system` | The system where it appears. | `li01` |
| **Position**<br>`position` | Where it appears in the system, in metres from the middle. y is the height. | X: `-30367`<br>Y: `120`<br>Z: `-25810` |
| **Rotation**<br>`rotation` | How it is turned around x, y and z, in degrees. | X: `0`<br>Y: `0`<br>Z: `0` |
| **Chance**<br>`chance` | How likely it is to appear, in percent. With 0 it never does, and with 100 always. From 0 to 100. | `0` |

### Formations

`formations`: Groups of solars that admins can create with .solarformationcreate. Each entry has a name, and a list with these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Formation** | The name of the entry in the file. | `example` |
| **Solar**<br>`solar` | One of the solars from the settings. | `example` |
| **Position**<br>`position` | Where it is compared to the middle of the formation, in metres. y is the height. | X: `0`<br>Y: `0`<br>Z: `0` |
| **Rotation**<br>`rotation` | How it is turned around x, y and z, in degrees. | X: `0`<br>Y: `0`<br>Z: `0` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "airlockDockRange": 1000.0,
    "baseRedirects": {
        "intro1_base": "intro2_base"
    },
    "formations": {
        "example": [
            {
                "position": {
                    "x": 0.0,
                    "y": 0.0,
                    "z": 0.0
                },
                "rotation": {
                    "x": 0.0,
                    "y": 0.0,
                    "z": 0.0
                },
                "solar": "example"
            },
            {
                "position": {
                    "x": 0.0,
                    "y": 0.0,
                    "z": 5000.0
                },
                "rotation": {
                    "x": 0.0,
                    "y": 0.0,
                    "z": 0.0
                },
                "solar": "example"
            }
        ]
    },
    "solars": {
        "example": {
            "archetype": "largestation1",
            "base": "",
            "faction": "",
            "loadout": "",
            "nameId": 197808,
            "pilot": ""
        }
    },
    "startupSolars": [
        {
            "chance": 0.0,
            "position": {
                "x": -30367.0,
                "y": 120.0,
                "z": -25810.0
            },
            "rotation": {
                "x": 0.0,
                "y": 0.0,
                "z": 0.0
            },
            "solar": "example",
            "system": "li01"
        }
    ]
}
```

</details>
<!-- end -->
