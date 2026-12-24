# Character Restarts

<!-- description of character_restarts -->
Players can start again with another ship, place and reputation. Each restart is a character file that you put into the folder config/restarts.
<!-- end -->

Players type `/restart` to see the list, and for example `/restart pirate` at a base to choose something from it. They are kicked for a moment while FLHook changes their character. They keep their name, and their credits minus the cost.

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
| **Restarts**<br>`restarts` | The restarts that players can choose with /restart, and what each costs. Each needs a character file with its name in the folder config\\restarts, for example example.fl. It has a list with these two columns: Restart, Cost. | `example`: `100000` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "maximumCash": 1000000,
    "maximumRank": 5,
    "restarts": {
        "example": 100000
    }
}
```

</details>
<!-- end -->
