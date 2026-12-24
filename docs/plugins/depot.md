# Depot

<!-- description of depot -->
Players can store goods and equipment on bases, and take them out again later.
<!-- end -->

Every account has its own depot at each base, and all characters of the account can use it.

1. `/depot store` lists what is in the ship, with numbers.
2. `/depot store 2 50` puts 50 of number 2 into the depot of this base.
3. `/depot` lists what is stored here, and `/depot all` the bases where something is stored.
4. `/depot withdraw 1 50` takes 50 of number 1 out again.

Equipment has to be unmounted and undamaged. Goods for missions can't be stored.

If only some bases should have a depot, put the others into **Blocked bases**. What players have stored is in the file `depot.sqlite`, next to the folder `Accts` with the characters. Include it in your [backups](../operating.md#backups).

To store whole ships, see [Hangar](hangar.md).

## Commands

<!-- commands of depot -->
### For players

| Command | What it does |
| --- | --- |
| `/depot [all]` | Lists what you have stored at this base, or all bases where you have something. |
| `/depot store [number] [count]` | Stores cargo or equipment at this base, one if you type no count. Without a number, it lists what you can store. |
| `/depot withdraw <number> [count]` | Moves something from the depot to your ship, one if you type no count. The number is the one that /depot shows. |
<!-- end -->

## Settings

<!-- settings of depot -->
These are in the file `config/depot.json`, and in the window under *Settings* > *Depot*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Blocked bases**<br>`blockedBases` | The depot can't be used on these bases. | `intro1_base` |
| **Blocked items**<br>`blockedItems` | These items can't be put into the depot. | `commodity_vips`, `commodity_prisoners` |
| **Deposit cost**<br>`depositCost` | What it costs to put one kind of item into the depot, in credits. From 0 to 100000. | `0` |
| **Withdraw cost**<br>`withdrawCost` | What it costs to take one kind of item out of the depot, in credits. From 0 to 100000. | `0` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "blockedBases": [
        "intro1_base"
    ],
    "blockedItems": [
        "commodity_vips",
        "commodity_prisoners"
    ],
    "depositCost": 0,
    "withdrawCost": 0
}
```

</details>
<!-- end -->
