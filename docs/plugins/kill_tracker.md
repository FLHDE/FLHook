# Kill Tracker

<!-- description of kill_tracker -->
Counts how many players each character has killed, gives them titles for it, and tells who did the most damage to a destroyed player.
<!-- end -->

Players type `/kills` to see their kills of other players, their title and their level, or `/kills Bob` for somebody else who is online.

- **Titles** are for all kills of a character. With titles for 1, 10 and 100 kills, a player with 50 kills has the one for 10.
- **Kill streak messages** are for kills without dying in between. A player who dies, leaves the server or selects a character starts again at 0.
- **Milestone messages** are for all kills of a character, for example the 100th.

The messages are shown to everyone in the system. Destroying the own ship doesn't count.

With **Show damage**, everyone in the system also sees who did the most damage, which isn't always the one with the last shot.

## Commands

<!-- commands of kill_tracker -->
### For players

| Command | What it does |
| --- | --- |
| `/kills [player]` | Shows how many pvp kills you (or the player you named) have, and the title for them. |
<!-- end -->

## Settings

<!-- settings of kill_tracker -->
These are in the file `config/kill_tracker.json`, and in the window under *Settings* > *Kill Tracker*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Show NPC kills**<br>`showNpcKills` | With /kills, players also see how many NPCs of each ship they have killed. | `false` |
| **Show damage**<br>`showDamage` | Tells everyone in the system who did the most damage when a player is killed. | `false` |
| **Damage message**<br>`damageMessage` | What they are told. %victim, %player, who did the most damage, and %percent are replaced. | `%victim took most hull damage from %player, %percent%` |
| **Kill streak messages**<br>`killStreakMessages` | Messages for kills without dying. | see below |
| **Milestone messages**<br>`milestoneMessages` | Messages for all kills of a player. | see below |
| **Titles**<br>`titles` | Titles for all kills of a player. /kills shows the highest one that the player has reached. | see below |
| **Message style**<br>`messageStyle` | What all these messages look like. | Color: `#FFA500`<br>Format: `Normal` |

### Kill streak messages

`killStreakMessages`: Messages for kills without dying. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Kills**<br>`kills` | The message is shown when the player has reached this number of kills. | `5` |
| **Message**<br>`message` | %killer, %victim and %kills are replaced. | `%killer is on a killing spree!` |

### Milestone messages

`milestoneMessages`: Messages for all kills of a player. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Kills**<br>`kills` | The message is shown when the player has reached this number of kills. | `100` |
| **Message**<br>`message` | %killer, %victim and %kills are replaced. | `%killer has killed their 100th enemy!` |

### Titles

`titles`: Titles for all kills of a player. /kills shows the highest one that the player has reached. Each entry has these settings:

| Setting | What it does | Example |
| --- | --- | --- |
| **Kills**<br>`kills` | Players get the title when they have reached this number of kills. | `1` |
| **Title**<br>`title` | What /kills shows. | `Rookie` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "damageMessage": "%victim took most hull damage from %player, %percent%",
    "killStreakMessages": [
        {
            "kills": 5,
            "message": "%killer is on a killing spree!"
        },
        {
            "kills": 10,
            "message": "%killer has claimed %kills kills!"
        },
        {
            "kills": 15,
            "message": "%killer has slain %victim for kill %kills"
        }
    ],
    "messageStyle": {
        "color": "#FFA500",
        "format": "Normal"
    },
    "milestoneMessages": [
        {
            "kills": 100,
            "message": "%killer has killed their 100th enemy!"
        },
        {
            "kills": 1000,
            "message": "%killer has killed their 1,000th enemy!"
        },
        {
            "kills": 10000,
            "message": "%killer has killed their 10,000th enemy!"
        }
    ],
    "showDamage": false,
    "showNpcKills": false,
    "titles": [
        {
            "kills": 1,
            "title": "Rookie"
        },
        {
            "kills": 25,
            "title": "Fighter"
        },
        {
            "kills": 100,
            "title": "Veteran"
        },
        {
            "kills": 500,
            "title": "Ace"
        },
        {
            "kills": 1000,
            "title": "Legend"
        }
    ]
}
```

</details>
<!-- end -->
