# Reputation Rules

<!-- description of reputation_rules -->
Sets or limits what factions think of players who have a tag in their name, or an item mounted. Groups can also share the reputation for the ships that they destroy.
<!-- end -->

Use this so that members of a clan can't become friends with their enemies. For example, players with `[LN]` in their name have at least 0.7 with the Liberty Navy, and at most -0.7 with the Liberty Rogues.

The reputation goes from -1, which is hostile, to 1, which is friendly. Below about -0.6 a faction attacks, and above about 0.6 it is shown in green.

Players are checked whenever they dock and undock. If they do missions for the wrong side in between, this is undone then.

Anyone can put a tag into their name, so protect it with [Rename](rename.md).

## Reputation for Groups

In the game, only the player who fires the last shot is liked or hated for it. With **Share with group**, everyone in the group who is close enough gets the same change, also with the friends and enemies of the faction. How large it is depends on `DATA/MISSIONS/empathy.ini` of the game. This comes from [Freelancer: Sirius Revival](https://github.com/Freelancer-Sirius-Revival/FLSR).

## Settings

<!-- settings of reputation_rules -->
These are in the file `config/reputation_rules.json`, and in the window under *Settings* > *Reputation Rules*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Tags**<br>`tags` | For players with this in their name, for example [LN]. Small and large letters matter. It is checked whenever they dock or undock. | see below |
| **Items**<br>`items` | The same for players who have this item mounted. | see below |
| **Share with group**<br>`shareWithGroup` | When a player destroys a ship or station, everyone in the group gets the same change of their reputations. | `false` |
| **Share distance**<br>`shareDistance` | How close the others in the group have to be for that, in metres. | `10000` |
| **Log changes**<br>`logChanges` | Writes to the log when a reputation is changed. | `false` |

### Tags

`tags`: For players with this in their name, for example [LN]. Small and large letters matter. It is checked whenever they dock or undock. Each entry has a name, and a list with these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Tag** | The name of the entry in the file. | `[LN]` |
| **Faction**<br>`faction` | Whose opinion of the player this is about. | `li_n_grp` |
| **Limit**<br>`limit` | Exactly always sets this value. The others only change it if it is lower or higher than allowed. It can be Exactly, At least, At most. | `At least` |
| **Value**<br>`value` | From -1, which is hostile, to 1, which is friendly. From -1 to 1. | `0.7` |

### Items

`items`: The same for players who have this item mounted. Each entry has a name, and a list with these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Item** | The name of the entry in the file. | `armor_scale_10` |
| **Faction**<br>`faction` | Whose opinion of the player this is about. | `fc_ln_grp` |
| **Limit**<br>`limit` | Exactly always sets this value. The others only change it if it is lower or higher than allowed. It can be Exactly, At least, At most. | `At most` |
| **Value**<br>`value` | From -1, which is hostile, to 1, which is friendly. From -1 to 1. | `0` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "items": {
        "armor_scale_10": [
            {
                "faction": "fc_ln_grp",
                "limit": "AtMost",
                "value": 0.0
            }
        ]
    },
    "logChanges": false,
    "shareDistance": 10000.0,
    "shareWithGroup": false,
    "tags": {
        "[LN]": [
            {
                "faction": "li_n_grp",
                "limit": "AtLeast",
                "value": 0.699999988079071
            },
            {
                "faction": "fc_lr_grp",
                "limit": "AtMost",
                "value": -0.699999988079071
            }
        ]
    }
}
```

</details>
<!-- end -->
