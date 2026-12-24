# Docking Rules

<!-- description of docking_rules -->
Decides who can use a base, a jump gate or a jump hole. Players need a tag in their name, or an item, or they have to pay a toll.
<!-- end -->

Each rule is for some bases, jump gates and jump holes. Players can dock if they have one of the **Tags** in their name. If there is an **Item** as well, everyone else needs that.

| Rule | What to set |
| --- | --- |
| A base only for members of a clan | **Tags** `[LN]`, and no **Item** |
| A gate that needs a permit | An **Item**, and *Carry* |
| A hole that needs special equipment | An **Item**, and *Mount* |
| A toll | An **Item**, *Pay* and the **Amount** |

Players get a toll back if they cancel the docking. If something is in several rules, only the first one counts.

## Settings

<!-- settings of docking_rules -->
These are in the file `config/docking_rules.json`, and in the window under *Settings* > *Docking Rules*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Rules**<br>`rules` | Who can use which bases, gates and holes. Everything that is in no rule is open to everyone. | see below |

### Rules

`rules`: Who can use which bases, gates and holes. Everything that is in no rule is open to everyone. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Bases**<br>`bases` | The rule is for all ways to dock at these bases. | `intro1_base` |
| **Gates and holes**<br>`gatesAndHoles` | The rule is for these jump gates and jump holes. | nothing |
| **Tags**<br>`tags` | Players with one of these in their name can always dock, for example [LN]. Small and large letters matter. | `[LN]` |
| **Item**<br>`item` | Players without a tag need this item. If it is empty, only players with a tag can dock. | nothing |
| **Players have to**<br>`itemUse` | What players have to do with the item. If they pay it, it is gone after docking. It can be Mount, Carry, Pay. | `Carry` |
| **Amount**<br>`amount` | How many of the item players have to carry or pay. At least 1. | `1` |
| **Message**<br>`message` | What the others are told. %amount and %item are replaced. | `Only members of the Liberty Navy can dock here.` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "rules": [
        {
            "amount": 1,
            "bases": [
                "intro1_base"
            ],
            "gatesAndHoles": [],
            "item": "",
            "itemUse": "Carry",
            "message": "Only members of the Liberty Navy can dock here.",
            "tags": [
                "[LN]"
            ]
        },
        {
            "amount": 5,
            "bases": [],
            "gatesAndHoles": [
                "Hi01_to_Ew01_hole"
            ],
            "item": "commodity_h_fuel",
            "itemUse": "Pay",
            "message": "You need %amount %item to go through this jump hole.",
            "tags": []
        }
    ]
}
```

</details>
<!-- end -->
