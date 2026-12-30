# Wave Defence

<!-- description of wave_defence -->
Players and their group can fight against waves of enemies, and get credits for each wave. Needs NPC Control and Solar Control.
<!-- end -->

The enemies come in waves. When all of a wave are destroyed, each player gets the reward, and the next wave comes after a short pause. Who has defeated the last one wins, and everyone on the server reads about it.

## Playing

1. Fly to a system with a battlefield. If you are in a group, all of its members have to be in space in this system. Nobody else can be there, not even docked at a base.
2. Type `/wave`. After a few seconds, all of you are moved to the battlefield, and the first wave attacks.

Players who die, dock or leave the system are out of the battle, and only get the rewards of the waves before. The others play on. When nobody is left, the battle is over, and the enemies disappear. There can only be one battle in a system at a time.

## The Example

This plugin needs [NPC Control](npc_control.md) and [Solar Control](solar_control.md). All three are switched on at first, so players can already fight: there is a battlefield in Kepler, far away from all bases. Its five waves get harder and harder, and each has a leader from the story of the game, who talks to the players.

| Wave | Leader | Other enemies | Reward |
| --- | --- | --- | --- |
| 1 | Sean Ashcroft | A Liberty Rogue, and one more for each player | 2,000 |
| 2 | Dexter Hovis | A Zoner, and one more for each player | 4,000 |
| 3 | The Rheinland agent who hunts Trent | A Rheinland fighter, and one more for each player | 8,000 |
| 4 | Captain Walker in his cruiser | A Navy fighter, and one more for each player | 15,000 |
| 5 | The cruiser Donau | A gunboat, and two Rheinland fighters for each player | 30,000 |

It is in Kepler because a battle can't start while others are in the system, and few players are there. It is still easy to get to: take the jump gate from New York to Colorado, and the one from there to Kepler. Everyone can dock at Ames Research Station. You can move it with **System** and **Position**.

These enemies are in the settings of NPC Control. If you have used it before, they are missing there, because its file is older. Copy them from the whole file at the end of [its page](npc_control.md).

## Setting It Up

1. Describe the enemies in the settings of these two plugins: ships in NPC Control, and for example weapon platforms in Solar Control. It doesn't matter who they belong to, because they always attack the players of the battle.
2. Add a battlefield under *Settings* > *Wave Defence*, with its waves. Choose a system where usually nobody is, because players can't start a battle while others are there.
3. Try it. If something is wrong with an enemy, such as a ship that doesn't exist, the console says so when its wave starts. If a wave has no enemies at all because of this, the battle ends without a reward.

With **NPCs per player**, a wave gets harder for larger groups. For example, a wave with 2 of an NPC under **NPCs** and 3 of it under **NPCs per player** has 5 of them for one player, and 14 for four.

Only use solars that players can destroy. Many stations of the game have so much hull that the wave would never end.

If you change the settings during a battle, it goes on with the old waves.

## Voices

At the start and at the end of a wave, an NPC can say something on the radio. Choose who it is, and what they say. Their name, voice and look are in the settings of [NPC Control](npc_control.md).

[Voice Lines](../reference/voice-lines/README.md) has everything that the voices of the game can say. Only choose lines of the voice that the NPC has.

It is usually one of the enemies, like the leaders in the example. But it can also be somebody who doesn't take part in the battle.

## Commands

<!-- commands of wave_defence -->
### For players

| Command | What it does |
| --- | --- |
| `/wave` | Starts a battle against waves of enemies for you and your group, if there is a battlefield in this system. All of you have to be in space. |
<!-- end -->

## Settings

<!-- settings of wave_defence -->
These are in the file `config/wave_defence.json`, and in the window under *Settings* > *Wave Defence*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Battlefields**<br>`battlefields` | The places where players can start a battle with /wave. | see below |
| **Pause**<br>`pause` | How long it takes until the battle starts, and until the next wave comes, in seconds. | `5` |
| **Victory music**<br>`victoryMusic` | The music for players who have defeated all waves. | `music_victory_long` |
| **Failure music**<br>`failureMusic` | The music for players who have died or left. | `music_failure` |

### Battlefields

`battlefields`: The places where players can start a battle with /wave. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **System**<br>`system` | The system. There can only be one battlefield in each. | `iw05` |
| **Position**<br>`position` | Where the players and the enemies appear in the system, in metres from the middle. y is the height. They are up to 2 km away from it. | X: `55000`<br>Y: `0`<br>Z: `-55000` |
| **Waves**<br>`waves` | The enemies, one wave after the other. | see below |

### Battlefields > Waves

`waves`: The enemies, one wave after the other. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **NPCs**<br>`npcs` | Which of the NPCs from the settings of NPC Control attack, and how many of each. It has a list with these two columns: NPC, Count. | `ashcroft`: `1`<br>`rogue`: `1` |
| **NPCs per player**<br>`npcsPerPlayer` | These attack too, but this many for each player. So the wave gets harder for larger groups. It has a list with these two columns: NPC, Count. | `rogue`: `1` |
| **Solars**<br>`solars` | Which of the solars from the settings of Solar Control have to be destroyed, for example weapon platforms, and how many of each. It has a list with these two columns: Solar, Count. | nothing |
| **Reward**<br>`reward` | How many credits each player gets when all enemies of the wave are destroyed. | `2000` |
| **Start line**<br>`startLine` | What is said on the radio when the wave starts. NPC: Who says it: one of the NPCs from the settings of NPC Control. Players see its name and its face. It doesn't have to be an enemy of the wave. Line: The nickname of what is said. The voice of the NPC needs a line with this name. If this is empty, nothing is said. | NPC: `ashcroft`<br>Line: `DX_M02_0880_ASHCROFT` |
| **End line**<br>`endLine` | What is said on the radio when it is over. NPC: Who says it: one of the NPCs from the settings of NPC Control. Players see its name and its face. It doesn't have to be an enemy of the wave. Line: The nickname of what is said. The voice of the NPC needs a line with this name. If this is empty, nothing is said. | NPC: `ashcroft`<br>Line: `DX_M02_0900_ASHCROFT` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "battlefields": [
        {
            "position": {
                "x": 55000.0,
                "y": 0.0,
                "z": -55000.0
            },
            "system": "iw05",
            "waves": [
                {
                    "endLine": {
                        "line": "DX_M02_0900_ASHCROFT",
                        "npc": "ashcroft"
                    },
                    "npcs": {
                        "ashcroft": 1,
                        "rogue": 1
                    },
                    "npcsPerPlayer": {
                        "rogue": 1
                    },
                    "reward": 2000,
                    "solars": {},
                    "startLine": {
                        "line": "DX_M02_0880_ASHCROFT",
                        "npc": "ashcroft"
                    }
                },
                {
                    "endLine": {
                        "line": "DX_M06_0250_DEXTER",
                        "npc": "hovis"
                    },
                    "npcs": {
                        "hovis": 1,
                        "zoner": 1
                    },
                    "npcsPerPlayer": {
                        "zoner": 1
                    },
                    "reward": 4000,
                    "solars": {},
                    "startLine": {
                        "line": "DX_M06_0110_DEXTER",
                        "npc": "hovis"
                    }
                },
                {
                    "endLine": {
                        "line": "dx_m10_0401B_BOTZLER",
                        "npc": "agent"
                    },
                    "npcs": {
                        "agent": 1,
                        "rheinland": 1
                    },
                    "npcsPerPlayer": {
                        "rheinland": 1
                    },
                    "reward": 8000,
                    "solars": {},
                    "startLine": {
                        "line": "DX_M07_0460_RH_AGENT_01",
                        "npc": "agent"
                    }
                },
                {
                    "endLine": {
                        "line": "DX_M11_0831_WALKER",
                        "npc": "walker"
                    },
                    "npcs": {
                        "navy": 1,
                        "walker": 1
                    },
                    "npcsPerPlayer": {
                        "navy": 1
                    },
                    "reward": 15000,
                    "solars": {},
                    "startLine": {
                        "line": "DX_M04_0210_WALKER",
                        "npc": "walker"
                    }
                },
                {
                    "endLine": {
                        "line": "DX_M01_0260_DONAU",
                        "npc": "donau"
                    },
                    "npcs": {
                        "donau": 1,
                        "gunboat": 1
                    },
                    "npcsPerPlayer": {
                        "rheinland": 2
                    },
                    "reward": 30000,
                    "solars": {},
                    "startLine": {
                        "line": "DX_M01_0210_DONAU",
                        "npc": "donau"
                    }
                }
            ]
        }
    ],
    "failureMusic": "music_failure",
    "pause": 5,
    "victoryMusic": "music_victory_long"
}
```

</details>
<!-- end -->
