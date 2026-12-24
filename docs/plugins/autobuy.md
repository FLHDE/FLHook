# Autobuy

<!-- description of autobuy -->
Buys ammo, nanobots, shield batteries and repairs when a player docks. Each player chooses what they want to have bought.
<!-- end -->

Everything is off until a player switches it on for their character, for example with `/autobuy missiles on` or `/autobuy all on`. `/autobuy` alone shows what is on.

- Things are only bought if the base sells them to this player, at the price of that base. The reputation of the player counts as usual.
- Ammo is filled up to the limit in the files of the game (`ammo_limit`), or to what ships can carry by default. Nanobots and shield batteries are filled up to the limit of the ship.
- Players are told what was bought and what it cost, and also if they don't have enough credits or room.

You only have to change the settings if your mod has other nanobots or shield batteries.

## Commands

<!-- commands of autobuy -->
### For players

| Command | What it does |
| --- | --- |
| `/autobuy [missiles/torps/mines/shells/cd/cm/bb/repairs/all] [on/off]` | Sets what is bought automatically when you dock: missiles, torpedos, mines, shells and other ammo, cruise disruptors (cd), countermeasures (cm), nanobots and shield batteries (bb), repairs, or all of these. /autobuy alone shows what is on. |
<!-- end -->

## Settings

<!-- settings of autobuy -->
These are in the file `config/autobuy.json`, and in the window under *Settings* > *Autobuy*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Nanobot**<br>`nanobot` | What is bought as nanobots. | `ge_s_repair_01` |
| **Shield battery**<br>`shieldBattery` | What is bought as shield batteries. | `ge_s_battery_01` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "nanobot": "ge_s_repair_01",
    "shieldBattery": "ge_s_battery_01"
}
```

</details>
<!-- end -->
