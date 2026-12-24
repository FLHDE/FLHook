# Startup Solars

<!-- description of startup_solars -->
Creates stations and other objects in space when the server starts. It can choose one of several places at random. Needs Solar Control and NPC Control.
<!-- end -->

This is for a server where not everything is always in the same place, for example a pirate base that is somewhere else after each restart.

It needs [Solar Control](solar_control.md) and [NPC Control](npc_control.md), because it uses the formations and NPCs from their settings.

1. Describe the solars and a formation in Solar Control, and the guards in NPC Control.
2. Add a family here. It has some **Formations** and some **Locations**.
3. Set its **Chance** and its **Count**.

FLHook chooses the places and the formations by chance. With 5 locations and a **Count** of 2, there are two bases at two of the five places.

They appear when the first player logs in, and not before.

## Settings

<!-- settings of startup_solars -->
These are in the file `config/startup_solars.json`, and in the window under *Settings* > *Startup Solars*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Families**<br>`families` | Formations of solars with NPCs that appear in random places when the first player logs in after the start of the server. | see below |

### Families

`families`: Formations of solars with NPCs that appear in random places when the first player logs in after the start of the server. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Name**<br>`name` | Any name, which only helps to find this in the list. | `Example` |
| **Formations**<br>`formations` | What can appear. | see below |
| **Locations**<br>`locations` | Where it can appear. Each place is only used once. | see below |
| **Chance**<br>`chance` | How likely it is that anything of this appears, in percent. With 0 it never does. From 0 to 100. | `0` |
| **Count**<br>`count` | How many formations appear. | `1` |

### Families > Formations

`formations`: What can appear. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Formation**<br>`formation` | One of the formations from the settings of Solar Control. | `example` |
| **NPCs**<br>`npcs` | Which of the NPCs from the settings of NPC Control appear with it, and how many of each. It has a list with these two columns: NPC, Count. | `example`: `2` |
| **Weight**<br>`weight` | How likely this formation is, compared to the others. With 2, it is twice as likely as with 1. | `1` |

### Families > Locations

`locations`: Where it can appear. Each place is only used once. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **System**<br>`system` | The system. | `li01` |
| **Position**<br>`position` | Where it is in the system, in metres from the middle. y is the height. | X: `-30000`<br>Y: `0`<br>Z: `-25000` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "families": [
        {
            "chance": 0,
            "count": 1,
            "formations": [
                {
                    "formation": "example",
                    "npcs": {
                        "example": 2
                    },
                    "weight": 1
                }
            ],
            "locations": [
                {
                    "position": {
                        "x": -30000.0,
                        "y": 0.0,
                        "z": -25000.0
                    },
                    "system": "li01"
                }
            ],
            "name": "Example"
        }
    ]
}
```

</details>
<!-- end -->
