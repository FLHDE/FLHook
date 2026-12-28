# Crash Catcher

<!-- description of crash_catcher -->
Prevents known crashes of FLServer. Every server should have it.
<!-- end -->

FLServer has some mistakes that make it crash. This plugin catches those that are known, and writes them to `logs\crashes.log`. Players don't notice anything.

One of these mistakes locks players out: with several characters and a lot of different cargo, the server can crash each time they log in. With this plugin they can play again, and nothing has to be deleted from their characters.

It also saves characters a minute after they have picked up or dropped cargo, so that less is lost if the server crashes after all.

The three distances decide from how far away players see NPCs. Larger distances look better, but the server has more to do.

## Settings

<!-- settings of crash_catcher -->
These are in the file `config/crash_catcher.json`, and in the window under *Settings* > *Crash Catcher*.

| Setting | What it does | Default |
| --- | --- | --- |
| **NPC visibility distance**<br>`npcVisibilityDistance` | From how far away NPCs can be seen, in metres. 0 leaves it as it is in the game. | `6500` |
| **NPC persist distance**<br>`npcPersistDistance` | How far away NPCs disappear, in metres. 0 leaves it as it is in the game. | `6500` |
| **NPC spawn distance**<br>`npcSpawnDistance` | How far away NPCs appear, in metres. 0 leaves it as it is in the game. | `6500` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "npcPersistDistance": 6500.0,
    "npcSpawnDistance": 6500.0,
    "npcVisibilityDistance": 6500.0
}
```

</details>
<!-- end -->
