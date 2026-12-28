# Game Fixes

<!-- description of game_fixes -->
Fixes small mistakes of the game: how shields and engines of others look, cruise after a jump, missions that go on without the player, and too many nanobots in a new ship.
<!-- end -->

These mistakes don't crash the server, but players notice them. Each fix can be switched off.

- **Shields:** when a ship or station comes into view, the game doesn't say that its shield is down or damaged. Players see a full shield, and if it doesn't recharge, that never changes.
- **Engines:** the server ignores how fast a player wants to fly and that they have switched off the engine, so it calculates the power of the ship with wrong values. It also doesn't say that a ship is in cruise when somebody enters the system.
- **Jump gates:** ships that fly into a gate in cruise are still in cruise behind it, and fly on with the same speed.
- **Missions:** a mission went on after the player had selected another character.
- **Nanobots and shield batteries:** players who buy a ship that can't have any keep all they had. They now get the price back for those that are too many.

These fixes come from [Freelancer: Sirius Revival](https://github.com/Freelancer-Sirius-Revival/FLSR).

## Settings

<!-- settings of game_fixes -->
These are in the file `config/game_fixes.json`, and in the window under *Settings* > *Game Fixes*.

| Setting | What it does | Default |
| --- | --- | --- |
| **Sync shields**<br>`syncShields` | Players see at once if the shield of a ship or station that comes into view is down or damaged. Otherwise it looks full. | `true` |
| **Sync engines**<br>`syncEngines` | The server knows how fast the engine of each player runs and whether it is off, which it needs for the power of the ship. Players also see that a ship which comes into view is in cruise. | `true` |
| **End cruise at gates**<br>`endCruiseAtGates` | Ships leave cruise when they fly into a jump gate or jump hole, and stand still when they arrive. | `true` |
| **Abort missions**<br>`abortMissions` | The mission of a player ends when they select another character or leave the server. | `true` |
| **Limit nanobots**<br>`limitNanobots` | If a new ship has room for fewer nanobots or shield batteries, the player gets back the price of those that are too many. Otherwise a ship that can't have any keeps all of them. | `true` |

<details>
<summary>The whole file with the defaults</summary>

```json
{
    "abortMissions": true,
    "endCruiseAtGates": true,
    "limitNanobots": true,
    "syncEngines": true,
    "syncShields": true
}
```

</details>
<!-- end -->
