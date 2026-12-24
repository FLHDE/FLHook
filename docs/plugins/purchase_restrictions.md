# Purchase Restrictions

<!-- description of purchase_restrictions -->
Players need an item in their ship to buy some equipment, goods or ships. Items can also be bound to a player, so that they can not be given away.
<!-- end -->

This is for rules such as "Only members of the navy can buy a battleship". In Freelancer, this usually works with an item that players mount, which many mods call an ID.

1. Choose the item that shows who a player is, for example a licence.
2. Add what it is needed for to **Item requirements** and **Ship requirements**. If several items are given, one of them is enough.
3. Watch the log for a while. At first it only says who would have been stopped.
4. Switch on **Enforce requirements**.

Add the licence to **Bound items**, so that nobody can give it to others.

**Unbuyable items** can't be bought by anyone, also while the requirements aren't enforced. **Logged items** help to find cheaters: The log says who gets one of them.

## Settings

<!-- settings of purchase_restrictions -->
These are in the file `config/purchase_restrictions.json`, and in the window under *Settings* > *Purchase Restrictions*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Unbuyable items**<br>`unbuyableItems` | Nobody can buy these items. | `commodity_vips` |
| **Item requirements**<br>`itemRequirements` | These items are only for players who have at least one of the needed items mounted. It has a list with these two columns: Item, Needs. | `li_gun01_mark02`: `li_gun01_mark03` |
| **Ship requirements**<br>`shipRequirements` | These ships are only for players who have at least one of the needed items mounted. It has a list with these two columns: Ship, Needs. | `li_fighter`: `li_gun01_mark03` |
| **Enforce requirements**<br>`enforceRequirements` | Stops players who don't have what they need. Without this, it is only written to the log. | `false` |
| **Item message**<br>`itemMessage` | What players are told if they can't buy an item. | `You are not authorized to buy this item.` |
| **Ship message**<br>`shipMessage` | What players are told if they can't buy a ship. | `You are not authorized to buy this ship.` |
| **Bound items**<br>`boundItems` | Players can't trade or jettison these items, for example if other items need them. | `li_gun01_mark03` |
| **Bound message**<br>`boundMessage` | What players are told if they try. | `This item belongs to you. You can't trade or jettison it.` |
| **Logged items**<br>`loggedItems` | It is written to the log when players get these items, for example to find cheaters. | `commodity_vips` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "boundItems": [
        "li_gun01_mark03"
    ],
    "boundMessage": "This item belongs to you. You can't trade or jettison it.",
    "enforceRequirements": false,
    "itemMessage": "You are not authorized to buy this item.",
    "itemRequirements": {
        "li_gun01_mark02": [
            "li_gun01_mark03"
        ]
    },
    "loggedItems": [
        "commodity_vips"
    ],
    "shipMessage": "You are not authorized to buy this ship.",
    "shipRequirements": {
        "li_fighter": [
            "li_gun01_mark03"
        ]
    },
    "unbuyableItems": [
        "commodity_vips"
    ]
}
```

</details>
<!-- end -->
