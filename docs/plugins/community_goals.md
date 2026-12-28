# Community Goals

<!-- description of community_goals -->
Goals for all players together, for example to sell an amount of goods to a base, or to destroy a number of ships of a faction.
<!-- end -->

Use this for an event that the whole server works on, for example "Bring 5000 units of gold to Manhattan" or "Destroy 200 ships of the Liberty Rogues in New York".

1. Add a goal under *Settings* > *Community Goals*, and give it a name of your own. The one called *Example* is ignored.
2. Tell your players about it, for example with the [announcement](chat.md).
3. Everyone can type `/goals` to see how far they are. The amounts are in the file `CommunityGoals.json`, which is next to the folder `Accts` with the characters.

There is no reward. So this is something for an admin who follows the event and thinks of what happens next. To start a goal again, give it another name.

For tasks that each player gets on their own, see [Daily Tasks](daily_tasks.md). For missions with a story, see [Missions](missions.md).

## Commands

<!-- commands of community_goals -->
### For players

| Command | What it does |
| --- | --- |
| `/goals` | Shows how far the goals of the community are. |
<!-- end -->

## Settings

<!-- settings of community_goals -->
These are in the file `config/community_goals.json`, and in the window under *Settings* > *Community Goals*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Cargo goals**<br>`cargoGoals` | Goals to bring cargo to a base. One with the name Example is ignored. | see below |
| **NPC goals**<br>`npcGoals` | Goals to destroy ships of a faction. One with the name Example is ignored. | see below |

### Cargo goals

`cargoGoals`: Goals to bring cargo to a base. One with the name Example is ignored. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Goal** | The name of the entry in the file. | `Example` |
| **Base**<br>`base` | Where the cargo has to be brought. | `li01_01_base` |
| **Item**<br>`item` | What has to be brought. | `commodity_gold` |
| **Amount**<br>`amount` | How much of it all players together have to bring. | `99` |

### NPC goals

`npcGoals`: Goals to destroy ships of a faction. One with the name Example is ignored. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Goal** | The name of the entry in the file. | `Example` |
| **System**<br>`system` | Where the ships have to be destroyed. | `li01` |
| **Sector**<br>`sector` | The sector in the system, for example D-6. If this is empty, the whole system counts. | `D-6` |
| **Faction**<br>`faction` | The faction of the ships. | `fc_lr_grp` |
| **Amount**<br>`amount` | How many of them all players together have to destroy. | `99` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "cargoGoals": {
        "Example": {
            "amount": 99,
            "base": "li01_01_base",
            "item": "commodity_gold"
        }
    },
    "npcGoals": {
        "Example": {
            "amount": 99,
            "faction": "fc_lr_grp",
            "sector": "D-6",
            "system": "li01"
        }
    }
}
```

</details>
<!-- end -->
