# Loot Tables

<!-- description of loot_tables -->
Decides what destroyed ships leave behind, and how likely each item is.
<!-- end -->

Each table is for ships that have the **Trigger item** on board, or for all ships if you leave that empty. Don't forget to switch on **From players** or **From NPCs**, because both are off at first.

When such a ship is destroyed, FLHook picks something from the table as often as **Rolls** says. An example:

| Item | Count | Weight | How likely it is each time |
| --- | --- | --- | --- |
| *(empty)* | 0 | 6 | 60% |
| `commodity_gold` | 5 | 3 | 30% |
| `commodity_diamonds` | 1 | 1 | 10% |

The entry without an item is for getting nothing.

What ships drop from the files of the game stays the same. For the cargo of players, see [Cargo Drop](cargo_drop.md).

## Settings

<!-- settings of loot_tables -->
These are in the file `config/loot_tables.json`, and in the window under *Settings* > *Loot Tables*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Container**<br>`container` | The container that floats in space with the loot. | `lootcrate_ast_loot_metal` |
| **Tables**<br>`tables` | What destroyed ships drop in addition to the loot of the game. | see below |

### Tables

`tables`: What destroyed ships drop in addition to the loot of the game. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Trigger item**<br>`triggerItem` | Only ships with this on board drop something. If this is empty, all do. | `missile01_mark02` |
| **From players**<br>`fromPlayers` | Whether players drop this. | `false` |
| **From NPCs**<br>`fromNpcs` | Whether NPCs drop this. | `false` |
| **Rolls**<br>`rolls` | How often something is picked from the table. | `5` |
| **Drops**<br>`drops` | What can be dropped, and how likely it is. | see below |

### Tables > Drops

`drops`: What can be dropped, and how likely it is. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Item**<br>`item` | What is dropped. If this is empty, nothing is. | `missile01_mark02_ammo` |
| **Count**<br>`count` | How many of it are dropped. | `3` |
| **Weight**<br>`weight` | How likely this is, compared to the others in the table. With 2, it is twice as likely as with 1. | `2` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "container": "lootcrate_ast_loot_metal",
    "tables": [
        {
            "drops": [
                {
                    "count": 3,
                    "item": "missile01_mark02_ammo",
                    "weight": 2
                }
            ],
            "fromNpcs": false,
            "fromPlayers": false,
            "rolls": 5,
            "triggerItem": "missile01_mark02"
        }
    ]
}
```

</details>
<!-- end -->
