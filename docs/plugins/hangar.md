# Hangar

<!-- description of hangar -->
Players can leave a ship with its equipment and cargo at a base, and come back for it later.
<!-- end -->

1. `/hangar store` leaves the ship at the base, with its equipment, cargo and weapon groups. The player gets the **Replacement ship**.
2. They can fly on with that, or buy another ship.
3. `/hangar` lists the ships at this base, and `/hangar all` those at all bases.
4. `/hangar take 1` gets a ship back. The one that the player has now stays in the hangar, unless it is the replacement ship.

Ships have to be repaired before they can be stored, and can't have goods for a mission on board.

## Account or Character

With *Account* as the **Owner**, players can also use the hangar to give a ship to another one of their characters. With *Character*, only the one who has stored a ship can take it. Nothing is lost if you change this later.

## Cost

Players can sell the replacement ship, so the **Cost** should be at least what that ship is worth. Otherwise they can make credits with it.

The ships are in the file `hangar.sqlite`, next to the folder `Accts` with the characters. Include it in your [backups](../operating.md#backups).

To store only goods and equipment, see [Depot](depot.md).

## Commands

<!-- commands of hangar -->
### For players

| Command | What it does |
| --- | --- |
| `/hangar [all]` | Lists the ships that you have left at this base, or at all bases. |
| `/hangar store` | Leaves your ship at this base, with its equipment and cargo. You get a simple one until you have another. |
| `/hangar take <number>` | Gets a ship back, and leaves the one that you have here. The number is the one that /hangar shows. |
<!-- end -->

## Settings

<!-- settings of hangar -->
These are in the file `config/hangar.json`, and in the window under *Settings* > *Hangar*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Owner**<br>`owner` | Whether all characters of an account share their ships, or only the character who has stored a ship can take it. Ships are not lost if you change this. It can be Account, Character. | `Account` |
| **Maximum ships**<br>`maximumShips` | How many ships a player can have in the hangars of all bases together. At least 1. | `5` |
| **Cost**<br>`cost` | What it costs to store a ship, in credits. This should not be less than the ship below is worth, because players can sell that one. | `10000` |
| **Blocked bases**<br>`blockedBases` | There is no hangar at these bases. | `intro1_base` |
| **Replacement ship**<br>`replacementShip` | Nobody can be without a ship, so players get this one when they store theirs. They lose it when they take a ship from the hangar. | `ge_fighter` |
| **Replacement loadout**<br>`replacementLoadout` | The equipment of that ship. | `MP_ge_fighter` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "blockedBases": [
        "intro1_base"
    ],
    "cost": 10000,
    "maximumShips": 5,
    "owner": "Account",
    "replacementLoadout": "MP_ge_fighter",
    "replacementShip": "ge_fighter"
}
```

</details>
<!-- end -->
