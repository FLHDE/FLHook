# Hull Regeneration

<!-- description of hull_regeneration -->
Slowly repairs the hull of ships that have some equipment, and of the NPCs and stations that you choose.
<!-- end -->

Give an item to **Equipment** to make it a repair module. For example, with 1 for light fighters, their hull is repaired completely in 100 seconds, also in the middle of a fight. The values depend on the class of the ship, because 1 percent is a lot more for a large ship.

**NPC ships** and **Stations** can repair themselves too, so that players have to attack them with enough damage at once.

The hull is repaired, but not equipment and parts that were shot off.

## Settings

<!-- settings of hull_regeneration -->
These are in the file `config/hull_regeneration.json`, and in the window under *Settings* > *Hull Regeneration*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Equipment**<br>`equipment` | Ships of players repair themselves if this is mounted. If there are several, the fastest one counts. | see below |
| **NPC ships**<br>`npcShips` | NPCs with these ships repair themselves. The number is how much of the hull is repaired each second, in percent. It has a list with these two columns: Ship, Repair. | `li_dreadnought`: `0.1` |
| **Stations**<br>`stations` | The same for stations and other objects in space that can be damaged, for example weapon platforms. It has a list with these two columns: Station, Repair. | `wplatform`: `0.5` |

### Equipment

`equipment`: Ships of players repair themselves if this is mounted. If there are several, the fastest one counts. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Equipment** | The name of the entry in the file. | `armor_scale_10` |
| **Light fighters**<br>`lightFighters` | How much of the hull is repaired each second, in percent. 0 switches it off. | `1` |
| **Heavy fighters**<br>`heavyFighters` | The same for heavy fighters. | `1` |
| **Very heavy fighters**<br>`veryHeavyFighters` | The same for very heavy fighters. | `1` |
| **Freighters**<br>`freighters` | The same for freighters. | `0.5` |
| **Other ships**<br>`otherShips` | The same for ships of all other classes, for example from mods. | `0.1` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "equipment": {
        "armor_scale_10": {
            "freighters": 0.5,
            "heavyFighters": 1.0,
            "lightFighters": 1.0,
            "otherShips": 0.10000000149011612,
            "veryHeavyFighters": 1.0
        }
    },
    "npcShips": {
        "li_dreadnought": 0.10000000149011612
    },
    "stations": {
        "wplatform": 0.5
    }
}
```

</details>
<!-- end -->
