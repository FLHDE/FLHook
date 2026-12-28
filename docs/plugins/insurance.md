# Insurance

<!-- description of insurance -->
Players pay a deposit when they undock. At the next base, their ship is repaired and lost equipment and ammo are replaced for it, also after they have died. They get the rest back.
<!-- end -->

When a player undocks, FLHook remembers what is mounted on the ship and how much ammo it has, and takes a deposit. It is enough to replace everything. At the next base, the ship is as before, and the player gets back what was not needed. It doesn't matter whether they have docked or died.

- **Repairs** and **lost equipment** cost what repairs cost in the game: a third of the price for equipment, and the price of the base for the hull.
- **Ammo, mines, countermeasures, nanobots and shield batteries** cost their normal price.
- **Cargo** is not insured.
- Equipment that costs nothing always comes back, because players could not buy it again.

Players choose with `/insurance` at a base what they want. Until then, **Default cover** applies to them. Somebody who can't pay the deposit flies without insurance, and is told so.

The deposit is stored in the file of the character together with the credits. So nothing is lost if a player leaves the server in space, or if the server crashes.

If you also use [Autobuy](autobuy.md), players only pay once, because the second of both finds nothing to do. [Death Penalty](death_penalty.md) does the opposite: it makes dying more expensive.

This comes from [Freelancer: Sirius Revival](https://github.com/Freelancer-Sirius-Revival/FLSR).

## Commands

<!-- commands of insurance -->
### For players

| Command | What it does |
| --- | --- |
| `/insurance [none/equipment/consumables/all]` | Chooses what you get back at the next base if you lose it: equipment such as guns, consumables such as ammo and nanobots, or both. The ship is repaired with each of them. /insurance alone shows what is insured. |
<!-- end -->

## Settings

<!-- settings of insurance -->
These are in the file `config/insurance.json`, and in the window under *Settings* > *Insurance*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Default cover**<br>`defaultCover` | What is insured for players who have not chosen anything with /insurance. The ship is always included, except with None. It can be None, Equipment, Consumables, All. | `All` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "defaultCover": "All"
}
```

</details>
<!-- end -->
