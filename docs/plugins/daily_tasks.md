# Daily Tasks

<!-- description of daily_tasks -->
Gives every player some random tasks each day, for example to deliver goods or to destroy ships of a faction, and a reward for each.
<!-- end -->

The tasks belong to the account, so all characters of a player work on the same ones. Players type `/tasks` to see how far they are. When they first log in with a character each day, a message tells them that they have tasks, unless all are completed.

There are four kinds:

| Task | What it needs |
| --- | --- |
| Buy some goods | **Goods to buy** |
| Sell some goods at a certain base | **Goods to sell** and **Bases to sell at** |
| Destroy ships of a faction | **NPCs to kill** |
| Destroy ships of players | **Players to kill** with a maximum above 0. At first, there are no such tasks. |

Players get a different kind for each task, as long as there are enough. If you leave a list empty, there are no tasks of this kind. All amounts are chosen by chance between the minimum and the maximum.

A completed task brings credits, and one of the **Item rewards**. Players get credits for what doesn't fit into their ship.

If players don't like their tasks, they get other ones with `/tasks reset`. This works once a day, and only until the first task is completed.

## Commands

<!-- commands of daily_tasks -->
### For players

| Command | What it does |
| --- | --- |
| `/tasks` | Lists your daily tasks. |
| `/tasks reset` | Gives you other tasks. This works once a day, and only if you have not completed one yet. |
<!-- end -->

## Settings

<!-- settings of daily_tasks -->
These are in the file `config/daily_tasks.json`, and in the window under *Settings* > *Daily Tasks*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Tasks per day**<br>`tasksPerDay` | How many tasks a player gets each day. | `3` |
| **Hours to complete**<br>`hoursToComplete` | How many hours a player has to complete the tasks. | `24` |
| **Reset hour**<br>`resetHour` | The hour of the day at which players can use /tasks reset again, from 0 to 23 in UTC. From 0 to 23. | `0` |
| **Show on login**<br>`showOnLogin` | Tells players that they have tasks when they first log in with a character each day. | `true` |
| **Credits reward**<br>`creditsReward` | What a completed task brings, in credits. The amount is chosen between these two. | Minimum: `5000`<br>Maximum: `10000` |
| **Item rewards**<br>`itemRewards` | A completed task also brings one of these. The amount is chosen between the two numbers. | see below |
| **Goods to buy**<br>`goodsToBuy` | For tasks to buy something, on any base. Without anything here there are no such tasks. | see below |
| **Goods to sell**<br>`goodsToSell` | For tasks to sell something on a certain base. Without anything here there are no such tasks. | see below |
| **Bases to sell at**<br>`basesToSellAt` | The bases for these tasks. | `li03_01_base`, `li03_02_base`, `li03_03_base` |
| **NPCs to kill**<br>`npcsToKill` | For tasks to destroy NPCs of a faction. Without anything here there are no such tasks. | see below |
| **Players to kill**<br>`playersToKill` | How many players have to be killed for the tasks to kill players. With 0, there are no such tasks. | Minimum: `0`<br>Maximum: `0` |

### Item rewards

`itemRewards`: A completed task also brings one of these. The amount is chosen between the two numbers. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Item** | The name of the entry in the file. | `commodity_alien_artifacts` |
| **Minimum**<br>`minimum` |  | `10` |
| **Maximum**<br>`maximum` |  | `25` |

### Goods to buy

`goodsToBuy`: For tasks to buy something, on any base. Without anything here there are no such tasks. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Item** | The name of the entry in the file. | `commodity_mox_fuel` |
| **Minimum**<br>`minimum` |  | `8` |
| **Maximum**<br>`maximum` |  | `16` |

### Goods to sell

`goodsToSell`: For tasks to sell something on a certain base. Without anything here there are no such tasks. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Item** | The name of the entry in the file. | `commodity_cardamine` |
| **Minimum**<br>`minimum` |  | `5` |
| **Maximum**<br>`maximum` |  | `10` |

### NPCs to kill

`npcsToKill`: For tasks to destroy NPCs of a faction. Without anything here there are no such tasks. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Faction** | The name of the entry in the file. | `fc_lr_grp` |
| **Minimum**<br>`minimum` |  | `10` |
| **Maximum**<br>`maximum` |  | `15` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "basesToSellAt": [
        "li03_01_base",
        "li03_02_base",
        "li03_03_base"
    ],
    "creditsReward": {
        "maximum": 10000,
        "minimum": 5000
    },
    "goodsToBuy": {
        "commodity_mox_fuel": {
            "maximum": 16,
            "minimum": 8
        },
        "commodity_optronics": {
            "maximum": 5,
            "minimum": 3
        },
        "commodity_super_alloys": {
            "maximum": 15,
            "minimum": 10
        }
    },
    "goodsToSell": {
        "commodity_cardamine": {
            "maximum": 10,
            "minimum": 5
        },
        "commodity_construction_machinery": {
            "maximum": 25,
            "minimum": 10
        },
        "commodity_scrap_metal": {
            "maximum": 40,
            "minimum": 25
        }
    },
    "hoursToComplete": 24,
    "itemRewards": {
        "commodity_alien_artifacts": {
            "maximum": 25,
            "minimum": 10
        },
        "commodity_diamonds": {
            "maximum": 40,
            "minimum": 25
        },
        "commodity_luxury_consumer_goods": {
            "maximum": 10,
            "minimum": 5
        }
    },
    "npcsToKill": {
        "fc_lr_grp": {
            "maximum": 15,
            "minimum": 10
        },
        "fc_x_grp": {
            "maximum": 5,
            "minimum": 3
        }
    },
    "playersToKill": {
        "maximum": 0,
        "minimum": 0
    },
    "resetHour": 0,
    "showOnLogin": true,
    "tasksPerDay": 3
}
```

</details>
<!-- end -->
