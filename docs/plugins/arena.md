# Arena

<!-- description of arena -->
Players on a base can go to an arena system to fight each other, and come back to the base afterwards.
<!-- end -->

1. A player who is docked types `/arena`.
2. When they undock, they are at the arena instead.
3. To go back, they dock at the base of the arena, type `/return` and undock. This brings them to the base they came from.

Players can't bring goods, so that the arena is no shortcut for traders. FLHook remembers the base they came from, even if they log out in the meantime.

## Setting It Up

Choose a base in a system that nobody needs otherwise as the **Base**. By default this is a base in California, so change it before you use the plugin. If you change the **Command** to `conn`, for example, players type `/conn`. The way back is always `/return`.

To keep players from fighting anywhere else, use **Peaceful systems** in the [settings of FLHook](../reference/settings.md#general).

## Commands

<!-- commands of arena -->
### For players

| Command | What it does |
| --- | --- |
| `/arena` | Takes you to the arena when you undock. |
| `/return` | Takes you back to the base you came from when you undock. Only works in the arena. |
<!-- end -->

## Settings

<!-- settings of arena -->
These are in the file `config/arena.json`, and in the window under *Settings* > *Arena*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Command**<br>`command` | The command that brings players to the arena, without the slash. | `arena` |
| **Base**<br>`base` | Where the command brings players to: a base in the system for the fights. | `li02_01_base` |
| **Blocked systems**<br>`blockedSystems` | The command can't be used in these systems. | `fp7_system` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "base": "li02_01_base",
    "blockedSystems": [
        "fp7_system"
    ],
    "command": "arena"
}
```

</details>
<!-- end -->
