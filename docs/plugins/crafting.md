# Crafting

<!-- description of crafting -->
Players can turn cargo into equipment, ammo or other cargo. You write the recipes.
<!-- end -->

Players type `/craft` to see what they can make and how many times. `/craft 1 5` makes the first item in the list five times. They need the parts in their cargo hold, and enough space for the result.

## Adding a Recipe

1. Open *Settings* > *Crafting* in the window and add a recipe.
2. Choose the item that players get, and how many of it.
3. Add the parts that it is made of.

The item can also be ammo or equipment. Recipes with an item that doesn't exist are left out, and the console says which.

## Commands

<!-- commands of crafting -->
### For players

| Command | What it does |
| --- | --- |
| `/craft [number] [count]` | Makes an item from your cargo. The number is the one in the list that /craft shows. The count is how often you make it, 1 if you leave it out. |
<!-- end -->

## Settings

<!-- settings of crafting -->
These are in the file `config/crafting.json`, and in the window under *Settings* > *Crafting*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Recipes**<br>`recipes` | What players can make with /craft, and from what. | see below |

### Recipes

`recipes`: What players can make with /craft, and from what. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Item** | The name of the entry in the file. | `ge_s_repair_01` |
| **Parts**<br>`parts` | What is taken from the cargo hold of the player. It has a list with these two columns: Part, Amount. | `commodity_basic_alloys`: `1`<br>`commodity_engine_components`: `1` |
| **Amount**<br>`amount` | How many of the item the player gets for these parts. At least 1. | `10` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "recipes": {
        "ge_s_repair_01": {
            "amount": 10,
            "parts": {
                "commodity_basic_alloys": 1,
                "commodity_engine_components": 1
            }
        },
        "li_gun01_mark03": {
            "amount": 1,
            "parts": {
                "commodity_diamonds": 5,
                "li_gun01_mark02": 1
            }
        }
    }
}
```

</details>
<!-- end -->
