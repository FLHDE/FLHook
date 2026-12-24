# Repair Guns

<!-- description of repair_guns -->
Lets some guns repair the ships and stations that they hit, instead of damaging them.
<!-- end -->

This is for repair ships. Players shoot at a ship or a station with one of the **Guns**, and each hit repairs its hull.

The server treats it as if nothing was hit. So nobody gets angry, and the shield doesn't matter. Only the hull is repaired, but not equipment and parts that were shot off.

The gun from the example is part of Freelancer: HD Edition. To make a repair gun yourself, add a gun to your mod and give it a color that players recognise.

## Settings

<!-- settings of repair_guns -->
These are in the file `config/repair_guns.json`, and in the window under *Settings* > *Repair Guns*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Guns**<br>`guns` | How many hull points these guns repair with each hit. They do no damage anymore. The guns have to exist in the game, and missiles don't work. It has a list with these two columns: Gun, Repair. | `co_repair_turret01`: `125` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "guns": {
        "co_repair_turret01": 125.0
    }
}
```

</details>
<!-- end -->
