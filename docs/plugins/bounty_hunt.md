# Bounty Hunt

<!-- description of bounty_hunt -->
Players can offer credits for killing another player. Whoever does it in time gets them.
<!-- end -->

For example, `/bounty place Bob 50000 60` offers 50,000 credits for killing Bob in the next 60 minutes. The credits are taken from the player right away, and everyone on the server is told about it.

| What happens | Who gets the credits |
| --- | --- |
| A player kills the target in time. | The killer |
| The time is over. | The target |
| The target leaves the server or changes the character. | The player who placed the bounty |

If an NPC kills the target, the hunt goes on. Use **Minimum level** to protect new players.

If somebody already has nearly as many credits as the game allows, the hunt is over all the same, and the plugin pays them as soon as they have spent enough.

The plugin can only be loaded when the server starts. Bounties are lost if the server stops, also those that are not paid yet, so announce restarts early.

## Commands

<!-- commands of bounty_hunt -->
### For players

| Command | What it does |
| --- | --- |
| `/bounty` | Lists the bounties that you can earn. |
| `/bounty place <player> <credits> [minutes]` | Places a bounty on a player. Whoever kills them in this time gets the credits. |
<!-- end -->

## Settings

<!-- settings of bounty_hunt -->
These are in the file `config/bounty_hunt.json`, and in the window under *Settings* > *Bounty Hunt*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Minimum level**<br>`minimumLevel` | Players below this level can't be hunted. 0 switches it off. | `0` |
| **Hunt time**<br>`huntTime` | The shortest and the longest time that players can choose for a hunt, in minutes. | Minimum: `1`<br>Maximum: `240` |
| **Default hunt time**<br>`defaultHuntTime` | How long a hunt takes if the player doesn't choose it, in minutes. | `30` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "defaultHuntTime": 30,
    "huntTime": {
        "maximum": 240,
        "minimum": 1
    },
    "minimumLevel": 0
}
```

</details>
<!-- end -->
