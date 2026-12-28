# NPC Control

<!-- description of npc_control -->
Admins can create ships of NPCs and tell them what to do, for example for events.
<!-- end -->

First describe the NPCs under *Settings* > *NPC Control*: what they fly, what is mounted on it, who they belong to, how well they fight, and what their pilots look and sound like. Then, in the game:

1. `.npclist` shows what you can create.
2. `.aicreate 3 example` creates three of the NPC called `example` next to you.
3. `.aifollow Bob` lets them follow Bob, and `.aicome` calls them to you.
4. `.aidestroy` destroys them.

Orders are for all NPCs that were created like this. If you have targeted one of them, they are only for that one. `.aifollow` and `.aicome` leave out NPCs in other systems, because they can't get to you from there.

NPCs attack whoever is an enemy of their faction, like all others in the game.

Some loadouts from the story of the game have a cloaking device, for example many with `Nomad` in their name. A ship with one of them is invisible, and nobody can target it.

When a player hails an NPC, its pilot answers on the radio. Voices that start with `pilot_` do this like the NPCs of the game: they say who they are, and enemies are less friendly. For all other voices, such as those from the story, choose under **Hail lines** what they say. Without any, they stay silent.

## Fleets and Startup NPCs

A fleet has several kinds of NPCs, for example a battleship with six fighters. `.aifleet` creates it at once.

**Startup NPCs** appear when the server starts, for example to guard a base. They don't come back when they are destroyed. With a **Chance** below 100, they are only there sometimes.

[Startup Solars](startup_solars.md) uses the NPCs of this plugin for the guards of stations. If something is wrong with an NPC, such as a ship that doesn't exist, the console says so when the server starts. What was created is in `logs\npc.log`.

## Commands

<!-- commands of npc_control -->
### For admins

| Command | What it does | Right |
| --- | --- | --- |
| `.aicreate <count> <npc name>` | Creates NPCs next to you. Only works in the game. | superadmin |
| `.aidestroy` | Destroys the NPC that you have targeted, or all that were created. | superadmin |
| `.aicancel` | Takes back the orders of the NPC that you have targeted, or of all that were created. | superadmin |
| `.aifollow [player]` | Lets the NPC that you have targeted, or all that were created, follow you or another player in the same system. | superadmin |
| `.aicome` | Calls the NPC that you have targeted, or all that were created, to you. They have to be in the same system. Only works in the game. | superadmin |
| `.aifleet <fleet name>` | Creates a fleet of NPCs next to you. Only works in the game. | superadmin |
| `.fleetlist` | Lists the fleets that can be created. | superadmin |
| `.npclist` | Lists the NPCs that can be created. | superadmin |
<!-- end -->

## Settings

<!-- settings of npc_control -->
These are in the file `config/npc_control.json`, and in the window under *Settings* > *NPC Control*.

| Setting | What it does | Default |
| --- | --- | --- |
| **NPCs**<br>`npcs` | The NPCs that admins can create with .aicreate, and that fleets and other plugins use. | see below |
| **Fleets**<br>`fleets` | Groups of NPCs that admins can create with .aifleet. | see below |
| **Startup NPCs**<br>`startupNpcs` | The NPCs that appear when the server starts. | see below |
| **Random name IDs**<br>`randomNameIds` | The names for NPCs that have none. Two of these are chosen for each. | `197808` |

### NPCs

`npcs`: The NPCs that admins can create with .aicreate, and that fleets and other plugins use. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **NPC** | The name of the entry in the file. | `example` |
| **Ship**<br>`ship` | What it flies. | `ge_fighter` |
| **Loadout**<br>`loadout` | What is mounted on the ship. The name shows which ship the loadout is for. | `MP_ge_fighter` |
| **Faction**<br>`faction` | Who it belongs to. | `li_n_grp` |
| **Name ID**<br>`nameId` | The first part of its name. The button searches in all texts of the game. With 0, it gets a random name. | `197808` |
| **Second name ID**<br>`secondNameId` | The second part of its name. With 0, there is none. | `197809` |
| **Pilot**<br>`pilot` | How well it flies and fights. | `pilot_pirate_ace` |
| **Behaviour**<br>`behaviour` | How it moves. This should fit to the ship. | `FIGHTER` |
| **Voice**<br>`voice` | The nickname of the voice of its pilot. The page "Voice Lines" of the guide lists all of them. If this is empty, it never says anything. | `pilot_f_leg_f01a` |
| **Head**<br>`head` | The head of its pilot. | `li_newscaster_head_gen_hat` |
| **Body**<br>`body` | The body of its pilot. | `pl_female1_journeyman_body` |
| **Accessory**<br>`accessory` | What its pilot wears, for example a headset. If this is empty, it is nothing. | `comm_br_darcy_female` |
| **Hail lines**<br>`hailLines` | What its pilot answers when a player hails it: the nicknames of lines that this voice has. One of them is chosen each time. If there are none, voices that start with pilot\_ answer like the NPCs of the game, and all others stay silent. | nothing |

### Fleets

`fleets`: Groups of NPCs that admins can create with .aifleet. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Fleet** | The name of the entry in the file. | `example` |
| **NPCs**<br>`npcs` | Which of the NPCs from the settings are in the fleet, and how many of each. It has a list with these two columns: NPC, Count. | `example`: `5` |

### Startup NPCs

`startupNpcs`: The NPCs that appear when the server starts. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **NPC**<br>`npc` | One of the NPCs from the settings. | `example` |
| **System**<br>`system` | The system where it appears. | `li01` |
| **Position**<br>`position` | Where it appears in the system, in metres from the middle. y is the height. | X: `-33367`<br>Y: `120`<br>Z: `-28810` |
| **Rotation**<br>`rotation` | How it is turned around x, y and z, in degrees. | X: `0`<br>Y: `0`<br>Z: `0` |
| **Chance**<br>`chance` | How likely it is to appear, in percent. With 0 it never does, and with 100 always. From 0 to 100. | `0` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "fleets": {
        "example": {
            "npcs": {
                "example": 5
            }
        }
    },
    "npcs": {
        "example": {
            "accessory": "comm_br_darcy_female",
            "behaviour": "FIGHTER",
            "body": "pl_female1_journeyman_body",
            "faction": "li_n_grp",
            "hailLines": [],
            "head": "li_newscaster_head_gen_hat",
            "loadout": "MP_ge_fighter",
            "nameId": 197808,
            "pilot": "pilot_pirate_ace",
            "secondNameId": 197809,
            "ship": "ge_fighter",
            "voice": "pilot_f_leg_f01a"
        }
    },
    "randomNameIds": [
        197808
    ],
    "startupNpcs": [
        {
            "chance": 0.0,
            "npc": "example",
            "position": {
                "x": -33367.0,
                "y": 120.0,
                "z": -28810.0
            },
            "rotation": {
                "x": 0.0,
                "y": 0.0,
                "z": 0.0
            },
            "system": "li01"
        }
    ]
}
```

</details>
<!-- end -->
