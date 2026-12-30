# Character Restarts

<!-- description of character_restarts -->
Players can start again with another ship, place and reputation. Each restart is a character file that you put into the folder config/restarts.
<!-- end -->

Players type `/restart` to see the list, and for example `/restart rogue` at a base to choose something from it. They are kicked for a moment while FLHook changes their character. They keep their name, and their credits minus the cost.

## The Restarts That Are Already There

There is one for nearly every faction, such as `li_navy`, `zoner` or `corsair`. Players start at a base of this faction, with a ship and a reputation that fit. They are for the universe of the original game, which Freelancer: HD Edition has too. If your mod has changed its ships or bases, try them first.

To remove one, delete it from the setting **Restarts**.

## Adding a Restart

1. Create a character in the game that has the ship, the equipment, the reputation and the place that you want.
2. Find its file with `.getaccountdirname <name>` and `.getcharfilename <name>`.
3. Copy the file to `config\restarts` in the `EXE` folder, and give it the name of the restart, for example `pirate.fl`. It doesn't matter whether it is encrypted.
4. Add `pirate` and its cost to the setting **Restarts**.

A restart without a file is not in the list that players see.

**Maximum rank** and **Maximum cash** keep players from restarting a character that they have worked on for long.

## Commands

<!-- commands of character_restarts -->
### For players

| Command | What it does |
| --- | --- |
| `/restart [name]` | Lets this character start over, for example with another ship. You lose everything that it has! Without a name, it lists what you can choose. |
<!-- end -->

## Settings

<!-- settings of character_restarts -->
These are in the file `config/character_restarts.json`, and in the window under *Settings* > *Character Restarts*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Maximum cash**<br>`maximumCash` | Characters with more credits than this can't be restarted. 0 switches it off. | `1000000` |
| **Maximum rank**<br>`maximumRank` | Characters with a higher rank than this can't be restarted. 0 switches it off. | `5` |
| **Restarts**<br>`restarts` | The restarts that players can choose with /restart, and what each costs. Each needs a character file with its name in the folder config\\restarts, for example zoner.fl. It has a list with these two columns: Restart, Cost. | `ageira`: `100000`<br>`alg`: `174000`<br>`armed_forces`: `100000`<br>`blood_dragon`: `167000`<br>`bmm`: `100000`<br>`bounty_hunter`: `100000` and 41 more |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "maximumCash": 1000000,
    "maximumRank": 5,
    "restarts": {
        "ageira": 100000,
        "alg": 174000,
        "armed_forces": 100000,
        "blood_dragon": 167000,
        "bmm": 100000,
        "bounty_hunter": 100000,
        "bowex": 100000,
        "br_police": 100000,
        "bundschuh": 233000,
        "corsair": 100000,
        "cryer": 100000,
        "daumann": 174000,
        "dse": 100000,
        "farmer": 122000,
        "gaian": 100000,
        "gas_miner": 153000,
        "gateway": 200000,
        "golden_chrysanthemum": 140000,
        "hacker": 100000,
        "hessian": 332000,
        "hogosha": 181000,
        "interspace": 100000,
        "junker": 100000,
        "kishiro": 100000,
        "kruger": 174000,
        "ku_navy": 164000,
        "ku_police": 110000,
        "li_navy": 100000,
        "li_police": 100000,
        "lsf": 100000,
        "lwb": 148000,
        "miner": 100000,
        "molly": 119000,
        "neutral": 500000,
        "orbital": 100000,
        "order": 201000,
        "outcast": 100000,
        "planetform": 100000,
        "republican": 174000,
        "rh_military": 309000,
        "rh_police": 229000,
        "rogue": 100000,
        "samura": 100000,
        "unioner": 140000,
        "universal": 100000,
        "xeno": 100000,
        "zoner": 100000
    }
}
```

</details>
<!-- end -->
